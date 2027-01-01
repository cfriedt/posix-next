# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(posix_toybox)

# the clock starts at the time the image was built, as the files of its root file system
# then do; SOURCE_DATE_EPOCH, when set, makes that time reproducible
string(TIMESTAMP build_time "%s" UTC)
target_compile_definitions(app PRIVATE SAMPLE_BUILD_TIME=${build_time})

target_sources(app PRIVATE src/main.c)

target_compile_options(app PRIVATE
  -U_POSIX_C_SOURCE -D_POSIX_C_SOURCE=200809L
  -U_XOPEN_SOURCE -D_XOPEN_SOURCE=700
)

# the toybox module builds toybox.llext; embed it for installation into ext2,
# with the list of its commands for the /bin links
add_dependencies(app toybox_llext)
if(CONFIG_LLEXT_LIBC_SHARED)
  # the build's libc and libposix targets make them, in other directories
  add_dependencies(app libc libposix)
  set_source_files_properties(${LIBC_SHARED_FILE} ${LIBPOSIX_SHARED_FILE}
    PROPERTIES GENERATED TRUE)
  generate_inc_file_for_target(app ${LIBC_SHARED_FILE}
    ${ZEPHYR_BINARY_DIR}/include/generated/libc_so.inc
  )
  generate_inc_file_for_target(app ${LIBPOSIX_SHARED_FILE}
    ${ZEPHYR_BINARY_DIR}/include/generated/libposix_so.inc
  )
endif()
generate_inc_file_for_target(app ${TOYBOX_LLEXT_FILE}
  ${ZEPHYR_BINARY_DIR}/include/generated/toybox.inc
)
set(commands_inc ${ZEPHYR_BINARY_DIR}/include/generated/toybox_commands.inc)
add_custom_command(
  OUTPUT ${commands_inc}
  COMMAND sed -e "s/.*/\"&\",/" ${TOYBOX_COMMANDS_FILE} > ${commands_inc}
  DEPENDS ${TOYBOX_COMMANDS_FILE}
  VERBATIM
)
set_property(SOURCE src/main.c APPEND PROPERTY OBJECT_DEPENDS ${commands_inc})

# the build's configuration, gzip-compressed as Linux keeps it in /proc/config.gz
if(CONFIG_SAMPLE_TOYBOX_PROC_CONFIG)
  generate_inc_file_for_target(app ${DOTCONFIG}
    ${ZEPHYR_BINARY_DIR}/include/generated/config_gz.inc --gzip
  )
endif()

# the dynamic linker the executables name as their program interpreter, for /lib/ld.so
if(CONFIG_SAMPLE_TOYBOX_DYNAMIC)
  add_ldso_target(ldso OUTPUT ${PROJECT_BINARY_DIR}/llext/ld.so)
  generate_inc_file_for_target(app ${PROJECT_BINARY_DIR}/llext/ld.so
    ${ZEPHYR_BINARY_DIR}/include/generated/ld_so.inc
  )
  set(interp INTERP ${CONFIG_TOYBOX_IMAGE_INTERP} ENTRY main)
endif()

# a command of our own beside toybox: an image that faults
if(CONFIG_LLEXT_LIBC_SHARED)
  set(fault_needed NEEDED libposix libc)
endif()
add_llext_target(fault_ext
  OUTPUT  ${PROJECT_BINARY_DIR}/llext/fault.llext
  SOURCES ${PROJECT_SOURCE_DIR}/src/fault_ext.c
  TYPE    SHARED
  ${interp}
  ${fault_needed}
)
generate_inc_file_for_target(app ${PROJECT_BINARY_DIR}/llext/fault.llext
  ${ZEPHYR_BINARY_DIR}/include/generated/fault_ext.inc
)

# and one that lists the shared objects a program needs, and where the loader finds them
add_llext_target(ldd_ext
  OUTPUT  ${PROJECT_BINARY_DIR}/llext/ldd.llext
  SOURCES ${PROJECT_SOURCE_DIR}/src/ldd_ext.c
  TYPE    SHARED
  ${interp}
  ${fault_needed}
)
llext_compile_options(ldd_ext
  -U_POSIX_C_SOURCE -D_POSIX_C_SOURCE=200809L
  -U_XOPEN_SOURCE -D_XOPEN_SOURCE=700
)
generate_inc_file_for_target(app ${PROJECT_BINARY_DIR}/llext/ldd.llext
  ${ZEPHYR_BINARY_DIR}/include/generated/ldd_ext.inc
)

# the shared libraries stripped to what this root file system calls, on demand (west build -t
# prune): the programs first, then libposix.so by what they import, then libc.so by what they and
# the pruned libposix.so import; and a check that no unused export grew, for CI
if(CONFIG_LLEXT_LIBC_SHARED)
  llext_prune_exports(APP toybox_llext fault_ext ldd_ext LIBS libposix libc)
endif()
if(CONFIG_SAMPLE_TOYBOX_UNUSED_CHECK)
  llext_unused_check(COUNTS ${CMAKE_CURRENT_SOURCE_DIR}/unused-exports.json)
endif()
