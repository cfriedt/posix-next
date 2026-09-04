/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <fcntl.h>
#include <string.h>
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
	    (strcmp(envp[0], "SPAWN=1") == 0) && (envp[1] == NULL)) {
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
