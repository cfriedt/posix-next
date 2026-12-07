/*
 * Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/llext/dlfcn.h>
#include <zephyr/sys/util.h>

BUILD_ASSERT(RTLD_LAZY == LLEXT_RTLD_LAZY);
BUILD_ASSERT(RTLD_NOW == LLEXT_RTLD_NOW);
BUILD_ASSERT(RTLD_GLOBAL == LLEXT_RTLD_GLOBAL);
BUILD_ASSERT(RTLD_LOCAL == LLEXT_RTLD_LOCAL);
BUILD_ASSERT(RTLD_DEFAULT == LLEXT_RTLD_DEFAULT);
BUILD_ASSERT(RTLD_NEXT == LLEXT_RTLD_NEXT);

int dlclose(void *handle)
{
	return llext_dlclose(handle);
}

char *dlerror(void)
{
	return llext_dlerror();
}

/* a bare name: the directories of LD_LIBRARY_PATH first, in order */
static void *dlopen_on_path(const char *file, int mode)
{
	const char *dirs = getenv("LD_LIBRARY_PATH");
	char path[CONFIG_LLEXT_DL_PATH_MAX];

	if ((dirs == NULL) || (strchr(file, '/') != NULL)) {
		return NULL;
	}
	while (*dirs != '\0') {
		const char *end = strchr(dirs, ':');
		size_t dirlen = (end == NULL) ? strlen(dirs) : (size_t)(end - dirs);

		if ((dirlen != 0) && (snprintf(path, sizeof(path), "%.*s/%s", (int)dirlen, dirs,
					       file) < (int)sizeof(path))) {
			void *handle = llext_dlopen(path, mode);

			if (handle != NULL) {
				return handle;
			}
		}
		dirs += dirlen + ((end != NULL) ? 1 : 0);
	}

	return NULL;
}

void *dlopen(const char *file, int mode)
{
	void *handle = NULL;

	if (IS_ENABLED(CONFIG_POSIX_DYNAMIC_LINKING_LD_LIBRARY_PATH) && (file != NULL)) {
		handle = dlopen_on_path(file, mode);
	}
	if (handle == NULL) {
		handle = llext_dlopen(file, mode);
	}

	return handle;
}

void *dlsym(void *__restrict handle, const char *__restrict name)
{
	return llext_dlsym_at(handle, name, __builtin_return_address(0));
}
