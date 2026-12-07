/*
 * Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief POSIX dynamic linking (<dlfcn.h>)
 *
 * @see <a href="https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/dlfcn.h.html">
 *      POSIX.1-2017 &lt;dlfcn.h&gt;</a>
 */

#ifndef ZEPHYR_INCLUDE_POSIX_DLFCN_H_
#define ZEPHYR_INCLUDE_POSIX_DLFCN_H_

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Relocations are performed at an implementation-defined time.
 * @ingroup posix_option_group_dynamic_linking
 */
#define RTLD_LAZY   1
/**
 * @brief Relocations are performed when the object is loaded.
 * @ingroup posix_option_group_dynamic_linking
 */
#define RTLD_NOW    2
/**
 * @brief All symbols are available for relocation processing of other modules.
 * @ingroup posix_option_group_dynamic_linking
 */
#define RTLD_GLOBAL 0x100
/**
 * @brief All symbols are not made available for relocation processing by other modules.
 * @ingroup posix_option_group_dynamic_linking
 */
#define RTLD_LOCAL  0

#if defined(_XOPEN_SOURCE) || defined(__DOXYGEN__)
/**
 * @brief The default symbol search order of the process, as a handle.
 * @ingroup posix_option_group_dynamic_linking
 */
#define RTLD_DEFAULT ((void *)0)
/**
 * @brief The symbol search order after the calling object, as a handle.
 * @ingroup posix_option_group_dynamic_linking
 */
#define RTLD_NEXT    ((void *)-1)
#endif

/**
 * @brief Close a symbol table handle.
 * @see https://pubs.opengroup.org/onlinepubs/9699919799/functions/dlclose.html
 */
int dlclose(void *handle);

/**
 * @brief Get diagnostic information.
 * @see https://pubs.opengroup.org/onlinepubs/9699919799/functions/dlerror.html
 */
char *dlerror(void);

/**
 * @brief Open a symbol table handle.
 * @see https://pubs.opengroup.org/onlinepubs/9699919799/functions/dlopen.html
 */
void *dlopen(const char *file, int mode);

/**
 * @brief Get the address of a symbol from a symbol table handle.
 * @see https://pubs.opengroup.org/onlinepubs/9699919799/functions/dlsym.html
 */
void *dlsym(void *__restrict handle, const char *__restrict name);

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_INCLUDE_POSIX_DLFCN_H_ */
