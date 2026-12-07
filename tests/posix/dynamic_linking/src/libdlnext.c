/*
 * Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Defines libdltest's dl_who() too and looks past its own definition: the
 * next one belongs to an object loaded after this one.
 */

#define _GNU_SOURCE
#define _XOPEN_SOURCE 700

#include <dlfcn.h>

const char *dl_who(void)
{
	return "libdlnext";
}

void *dl_who_next(void)
{
	return dlsym(RTLD_NEXT, "dl_who");
}
