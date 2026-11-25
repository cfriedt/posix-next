/*
 * Copyright (c) 2023, Meta
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stddef.h>

extern int z_getenv_r(const char *name, char *buf, size_t len);

int getenv_r(const char *name, char *buf, size_t len)
{
	return z_getenv_r(name, buf, len);
}
