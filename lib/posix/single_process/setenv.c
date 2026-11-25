/*
 * Copyright (c) 2023, Meta
 *
 * SPDX-License-Identifier: Apache-2.0
 */

extern int z_setenv(const char *name, const char *val, int overwrite);

int setenv(const char *name, const char *val, int overwrite)
{
	return z_setenv(name, val, overwrite);
}
