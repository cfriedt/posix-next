/*
 * Copyright (c) 2023, Meta
 *
 * SPDX-License-Identifier: Apache-2.0
 */

extern int z_unsetenv(const char *name);

int unsetenv(const char *name)
{
	return z_unsetenv(name);
}
