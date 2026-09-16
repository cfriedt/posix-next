/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zephyr/llext/symbol.h>

/* a descriptor number from its decimal argument */
static int fd_arg(const char *s)
{
	int fd = 0;

	while ((*s >= '0') && (*s <= '9')) {
		fd = (fd * 10) + (*s++ - '0');
	}

	return fd;
}

/* a file system image: exports main(), whose return value is the exit status */
int main(int argc, char **argv, char **envp)
{
	if ((argc == 2) && (strcmp(argv[1], "x") == 0) && (envp[0] != NULL) &&
	    (strcmp(envp[0], "SPAWN=1") == 0) &&
	    ((envp[1] == NULL) || ((strcmp(envp[1], "ATFORK=1") == 0) && (envp[2] == NULL)))) {
		/* the process's own arena: allocate, use, and give back */
		char *blocks[8];

		/* a fork handler table of its own, empty on entry: a user image's, with a libc
		 * state of its own; a kernel-mode image shares the boot process's table
		 */
		if ((envp[1] != NULL) && (pthread_atfork(NULL, NULL, NULL) != 0)) {
			return 5;
		}
		for (size_t i = 0; i < 8; i++) {
			blocks[i] = malloc(64 + 16 * i);
			if (blocks[i] == NULL) {
				return 2;
			}
			memset(blocks[i], (int)i, 64 + 16 * i);
		}
		for (size_t i = 0; i < 8; i++) {
			if ((unsigned char)blocks[i][63] != i) {
				return 3;
			}
			free(blocks[i]);
		}
		return 42;
	}

	if ((argc == 4) && (strcmp(argv[1], "s") == 0)) {
		/* the interpreter of a #! script: its line's argument, the script's path, its arguments */
		if ((strcmp(argv[0], "/RAM:/hello.llext") != 0) ||
		    (strcmp(argv[2], "/RAM:/script.sh") != 0) || (strcmp(argv[3], "y") != 0)) {
			return 48;
		}
		return 47;
	}

	if ((argc == 2) && (strcmp(argv[1], "cwd") == 0)) {
		/* the parent's directory at spawn; changing it here leaves the parent's alone */
		char buf[16];

		if ((getcwd(buf, sizeof(buf)) == NULL) || (strcmp(buf, "/RAM:/wd") != 0)) {
			return 4;
		}
		if ((chdir("/") != 0) || (getcwd(buf, sizeof(buf)) == NULL) ||
		    (strcmp(buf, "/") != 0)) {
			return 5;
		}
		return 44;
	}

	if ((argc == 4) && (strcmp(argv[1], "fds") == 0)) {
		/* the descriptor marked close-on-exec is gone, the unmarked one inherited */
		if (fcntl(fd_arg(argv[2]), F_GETFD) != -1) {
			return 8;
		}
		if (fcntl(fd_arg(argv[3]), F_GETFD) == -1) {
			return 9;
		}
		return 45;
	}

	return 1;
}
LL_EXTENSION_SYMBOL(main);
