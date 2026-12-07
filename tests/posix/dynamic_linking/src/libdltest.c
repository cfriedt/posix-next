/*
 * Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The object under test: data, code, a constructor, and a destructor that
 * reports through a hook the test installs, since the object is gone when
 * the test runs again.
 */

#include <stddef.h>

int dl_counter;
static int init_marker;
void (*dl_fini_hook)(int);

int dl_add(int a, int b)
{
	dl_counter++;

	return a + b;
}

const char *dl_who(void)
{
	return "libdltest";
}

int dl_init_marker(void)
{
	return init_marker;
}

static void dl_init(void)
{
	init_marker = 1;
}

static void dl_fini(void)
{
	if (dl_fini_hook != NULL) {
		dl_fini_hook(init_marker);
	}
}

void (*const init_array[])(void) __attribute__((section(".init_array"), used)) = {dl_init};
void (*const fini_array[])(void) __attribute__((section(".fini_array"), used)) = {dl_fini};
