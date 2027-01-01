/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <zephyr/llext/elf.h>
#include <zephyr/llext/symbol.h>

#define LDD_MAX_OBJECTS 32
#define LDD_MAX_DEPTH   4

static char *seen[LDD_MAX_OBJECTS];
static size_t nseen;

static bool read_at(int fd, void *buf, size_t len, off_t off)
{
	return pread(fd, buf, len, off) == (ssize_t)len;
}

static bool phdr_get(int fd, const elf_ehdr_t *eh, size_t i, elf_phdr_t *ph)
{
	return read_at(fd, ph, sizeof(*ph), eh->e_phoff + i * sizeof(*ph));
}

/* the file offset of a virtual address, by the loadable segment that holds it */
static bool vaddr_to_off(int fd, const elf_ehdr_t *eh, elf_addr va, off_t *off)
{
	elf_phdr_t ph;

	for (size_t i = 0; i < eh->e_phnum; i++) {
		if (!phdr_get(fd, eh, i, &ph)) {
			return false;
		}
		if ((ph.p_type == PT_LOAD) && (va >= ph.p_vaddr) &&
		    (va - ph.p_vaddr < ph.p_filesz)) {
			*off = ph.p_offset + (va - ph.p_vaddr);
			return true;
		}
	}

	return false;
}

static bool seen_add(const char *name)
{
	for (size_t i = 0; i < nseen; i++) {
		if (strcmp(seen[i], name) == 0) {
			return false;
		}
	}
	if (nseen < LDD_MAX_OBJECTS) {
		seen[nseen] = strdup(name);
		if (seen[nseen] != NULL) {
			nseen++;
		}
	}

	return true;
}

/* where the loader finds a needed object: a path as it is, a name on the library path */
static bool resolve(const char *name, char *path, size_t size)
{
	const char *dirs = CONFIG_LLEXT_DL_LIBRARY_PATH;

	if (strchr(name, '/') != NULL) {
		return (snprintf(path, size, "%s", name) < (int)size) && (access(path, F_OK) == 0);
	}
	while (*dirs != '\0') {
		const char *end = strchr(dirs, ':');
		size_t dirlen = (end == NULL) ? strlen(dirs) : (size_t)(end - dirs);

		if ((dirlen != 0) &&
		    (snprintf(path, size, "%.*s/%s", (int)dirlen, dirs, name) < (int)size) &&
		    (access(path, F_OK) == 0)) {
			return true;
		}
		dirs += dirlen + ((end != NULL) ? 1 : 0);
	}

	return false;
}

static int walk(const char *file, int depth)
{
	bool dynamic = false;
	bool needed = false;
	char name[PATH_MAX];
	char path[PATH_MAX];
	off_t dyn_off = 0;
	off_t str_off = 0;
	size_t ndyn = 0;
	elf_ehdr_t eh;
	elf_phdr_t ph;
	elf_dyn_t d;
	int ret = 0;
	int fd;

	fd = open(file, O_RDONLY);
	if (fd < 0) {
		perror(file);
		return 1;
	}
	if (!read_at(fd, &eh, sizeof(eh), 0) || (memcmp(eh.e_ident, "\177ELF", 4) != 0) ||
	    (eh.e_phentsize != sizeof(ph))) {
		fprintf(stderr, "ldd: %s: not an ELF object of this machine\n", file);
		close(fd);
		return 1;
	}

	for (size_t i = 0; i < eh.e_phnum; i++) {
		if (!phdr_get(fd, &eh, i, &ph)) {
			break;
		}
		if (ph.p_type == PT_DYNAMIC) {
			dynamic = true;
			dyn_off = ph.p_offset;
			ndyn = ph.p_filesz / sizeof(d);
		} else if ((ph.p_type == PT_INTERP) && (depth == 0) &&
			   (ph.p_filesz <= sizeof(path)) &&
			   read_at(fd, path, ph.p_filesz, ph.p_offset)) {
			printf("\t%.*s\n", (int)ph.p_filesz, path);
		}
	}

	for (size_t i = 0; i < ndyn; i++) {
		if (!read_at(fd, &d, sizeof(d), dyn_off + i * sizeof(d)) || (d.d_tag == DT_NULL)) {
			break;
		}
		if (d.d_tag == DT_STRTAB) {
			dynamic = vaddr_to_off(fd, &eh, d.d_un.d_ptr, &str_off);
		}
	}

	for (size_t i = 0; dynamic && (i < ndyn); i++) {
		ssize_t len;

		if (!read_at(fd, &d, sizeof(d), dyn_off + i * sizeof(d)) || (d.d_tag == DT_NULL)) {
			break;
		}
		if (d.d_tag != DT_NEEDED) {
			continue;
		}
		needed = true;
		len = pread(fd, name, sizeof(name) - 1, str_off + d.d_un.d_val);
		if (len <= 0) {
			ret = 1;
			continue;
		}
		name[len] = '\0';
		if (!seen_add(name)) {
			continue;
		}
		if (!resolve(name, path, sizeof(path))) {
			printf("\t%s => not found\n", name);
			ret = 1;
			continue;
		}
		printf("\t%s => %s\n", name, path);
		if (depth < LDD_MAX_DEPTH) {
			ret |= walk(path, depth + 1);
		}
	}
	close(fd);

	if ((depth == 0) && !needed) {
		printf("\t%s\n", dynamic ? "statically linked" : "not a dynamic executable");
	}

	return ret;
}

/* the shared objects a program needs, and where the loader finds each */
int main(int argc, char **argv, char **envp)
{
	int ret = 0;

	(void)envp;
	if (argc < 2) {
		fprintf(stderr, "usage: %s FILE...\n", argv[0]);
		return 1;
	}
	for (int i = 1; i < argc; i++) {
		if (argc > 2) {
			printf("%s:\n", argv[i]);
		}
		ret |= walk(argv[i], 0);
		while (nseen > 0) {
			free(seen[--nseen]);
		}
	}

	return ret;
}
LL_EXTENSION_SYMBOL(main);
