/*
 * Copyright (c) 2023, Meta
 *
 * SPDX-License-Identifier: Apache-2.0
 */

extern char *z_getenv(const char *name);

char *getenv(const char *name)
{
	return z_getenv(name);
}
