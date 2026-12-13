# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(getopt)

zephyr_library()

if(NOT CONFIG_TC_PROVIDES_POSIX_C_LIB_EXT)

zephyr_library_sources(strfmon.c)

# with the shared C library these are libc.so's (picolibc's, and its glue's getentropy())
zephyr_library_sources_ifndef(CONFIG_LLEXT_LIBC_SHARED
  fnmatch.c
  getentropy.c
  getopt.c
  getsubopt.c
  stpcpy.c
  strcasecmp.c
  strncasecmp.c
  strdup.c
  strnlen.c
)

# technically not part of POSIX_C_LIB_EXT, but closely related
zephyr_library_sources_ifndef(CONFIG_LLEXT_LIBC_SHARED getopt_long.c)
zephyr_library_sources(zephyr_getopt.c)

endif()

# in case CONFIG_TC_PROVIDES_POSIX_C_LIB_EXT is set, and users still want zephyr_getopt()
zephyr_library_sources_ifdef(CONFIG_ZEPHYR_GETOPT zephyr_getopt.c)

zephyr_library_property(ALLOW_EMPTY TRUE)
zephyr_library_compile_options(-U_POSIX_C_SOURCE -D_POSIX_C_SOURCE=200809L)
