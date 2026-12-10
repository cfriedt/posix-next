/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* a thread-local variable with an image: a copy per thread */
__thread int dl_tls = 7;

int *dl_tls_addr(void)
{
	return &dl_tls;
}

int dl_tls_bump(void)
{
	return ++dl_tls;
}
