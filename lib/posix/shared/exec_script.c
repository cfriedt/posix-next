/*
 * Copyright (c) 2026, Friedt Professional Engineering Services, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include <zephyr/sys/fdtable.h>
#include <zephyr/sys/zvfs.h>
#include <zephyr/sys/zvfs_fs.h>

#include "posix_internal.h"

static bool blank(char c)
{
	return (c == ' ') || (c == '\t');
}

int z_posix_exec_script(const char *path, char *const argv[], char *line, size_t line_size,
			char *vec[], size_t vec_len)
{
	char *p;
	char *arg = NULL;
	size_t n = 0;
	ssize_t len;
	int fd;

	fd = zvfs_open(path, ZVFS_O_RDONLY, 0);
	if (fd < 0) {
		/* whatever is at the path, the loader reports it */
		return 0;
	}
	len = zvfs_read(fd, line, line_size - 1);
	(void)zvfs_close(fd);
	if ((len < 3) || (line[0] != '#') || (line[1] != '!')) {
		return 0;
	}
	line[len] = '\0';

	/* the interpreter line ends at the first newline; a longer one is cut, as Linux cuts it */
	p = strchr(line, '\n');
	if (p != NULL) {
		*p = '\0';
	}
	p = line + 2;
	while (blank(*p)) {
		p++;
	}
	if (*p == '\0') {
		return -ENOEXEC;
	}
	vec[n++] = p;
	while ((*p != '\0') && !blank(*p)) {
		p++;
	}
	if (*p != '\0') {
		*p++ = '\0';
		while (blank(*p)) {
			p++;
		}
		/* everything after the interpreter is one argument, trailing blanks dropped */
		if (*p != '\0') {
			char *end = p + strlen(p);

			while ((end > p) && (blank(end[-1]) || (end[-1] == '\r'))) {
				end--;
			}
			*end = '\0';
			arg = p;
		}
	}
	if (arg != NULL) {
		vec[n++] = arg;
	}

	/* the script's path takes argv[0]'s place; the script's own arguments follow */
	vec[n++] = (char *)path;
	for (size_t i = 1; (argv != NULL) && (argv[0] != NULL) && (argv[i] != NULL); i++) {
		if (n >= (vec_len - 1)) {
			return -E2BIG;
		}
		vec[n++] = argv[i];
	}
	vec[n] = NULL;

	return 1;
}
