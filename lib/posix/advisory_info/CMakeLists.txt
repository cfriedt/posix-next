# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_library_property(ALLOW_EMPTY TRUE)

zephyr_library_compile_options(-U_POSIX_C_SOURCE -D_POSIX_C_SOURCE=200809L)
zephyr_library_compile_options_ifdef(CONFIG_XSI -U_XOPEN_SOURCE -D_XOPEN_SOURCE=700)

if(NOT CONFIG_TC_PROVIDES_POSIX_ADVISORY_INFO)
  zephyr_library_sources(advisory_info.c posix_memalign.c)
  # an allocator is assumed to write no memory the caller sees, errno included, and clang
  # drops posix_memalign()'s restore of errno around the call on that assumption
  set_source_files_properties(posix_memalign.c PROPERTIES COMPILE_OPTIONS -fno-builtin-aligned_alloc)
endif()
