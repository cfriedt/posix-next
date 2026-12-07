/*
 * Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* Needs libdltest: a call through its PLT, for the closure of a handle. */

extern int dl_add(int a, int b);

int dl_twice(int a)
{
	return dl_add(a, a);
}
