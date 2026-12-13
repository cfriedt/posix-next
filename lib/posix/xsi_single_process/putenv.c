/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdlib.h>

#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(xsi_single_process, CONFIG_XSI_SINGLE_PROCESS_LOG_LEVEL);

extern int z_setenv(const char *name, const char *val, int overwrite);

int putenv(char *string)
{
	if (string == NULL) {
		errno = EINVAL;
		return -1;
	}

	char *const name = string;

	for (char *val = name; *val != '\0'; ++val) {
		if (*val == '=') {
			int rc;

			*val = '\0';
			++val;
			rc = z_setenv(name, val, 1);
			--val;
			*val = '=';

			if (rc < 0) {
				LOG_DBG("%s() failed: %d", "setenv", rc);
				return rc;
			}

			return 0;
		}
	}

	/* was unable to find '=' in string */
	errno = EINVAL;
	return -1;
}
