# SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
# the services toybox runs on: those of the toybox built for Zephyr
list(APPEND EXTRA_CONF_FILE ${CMAKE_CURRENT_LIST_DIR}/../../../posix/toybox/common.conf)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(kcl_linux_toybox)

# the clock starts at the time the image was built, as the files of its root file system
# then do; SOURCE_DATE_EPOCH, when set, makes that time reproducible
string(TIMESTAMP build_time "%s" UTC)
target_compile_definitions(app PRIVATE SAMPLE_BUILD_TIME=${build_time})

# toybox as a Linux program: built for the target from the toybox module's
# checkout (its Zephyr patches are conditional and build for Linux too), with
# the host's compiler and C library, static and position independent, so the
# sample only runs on the qemu target of the host's own architecture.
set(GUEST "" CACHE FILEPATH "A prebuilt static-pie toybox to run instead")
set(GUEST_APPLETS "" CACHE FILEPATH "The applets of a prebuilt toybox, one per line (default: ask it)")
if(GUEST)
  set(guest ${GUEST})
else()
  # toybox is a Linux program for the target: the host's own compiler when the
  # architectures agree, a Linux cross compiler with a static-PIE C library
  # otherwise
  if(CONFIG_X86_64)
    set(guest_cc_names x86_64-linux-gnu-gcc cc gcc)
  elseif(CONFIG_ARM64)
    set(guest_cc_names aarch64-linux-gnu-gcc)
  elseif(CONFIG_RISCV AND CONFIG_64BIT)
    set(guest_cc_names riscv64-linux-gnu-gcc)
  else()
    message(FATAL_ERROR "no Linux toybox build for this architecture")
  endif()
  find_program(HOST_CC NAMES ${guest_cc_names})
  if(NOT HOST_CC)
    message(FATAL_ERROR "Linux compiler for the target not found (one of: ${guest_cc_names}); "
                        "install the distribution's cross toolchain, or pass -DGUEST=<prebuilt>")
  endif()
  # static PIE needs the C library's rcrt1.o, which not every cross libc ships
  execute_process(COMMAND ${HOST_CC} -print-file-name=rcrt1.o
                  OUTPUT_VARIABLE rcrt1 OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT IS_ABSOLUTE "${rcrt1}" OR NOT EXISTS "${rcrt1}")
    message(FATAL_ERROR "${HOST_CC}: its C library has no static-PIE start file (rcrt1.o); "
                        "install one that does (Debian trixie's libc6-dev-*-cross), run the "
                        "compiler in a container, or pass -DGUEST=<prebuilt static-pie toybox>")
  endif()
  find_program(BUILD_CC NAMES cc gcc REQUIRED)
  execute_process(COMMAND uname -srm OUTPUT_VARIABLE host_uname OUTPUT_STRIP_TRAILING_WHITESPACE)
  message(STATUS "toybox: compiled for the target with ${HOST_CC} on the build machine, ${host_uname}")
  if(NOT ZEPHYR_TOYBOX_MODULE_DIR)
    message(FATAL_ERROR "the toybox module is not in the workspace")
  endif()
  # toybox's scripts generate into ./generated of the tree they run in, so they
  # run in a mirror of the checkout made of symlinks: the checkout, west patches
  # and all, stays as it is and the build lands here
  set(tb_src ${ZEPHYR_TOYBOX_MODULE_DIR})
  set(tb_build ${CMAKE_CURRENT_BINARY_DIR}/toybox)
  set(guest ${tb_build}/toybox)
  # the command set is the one the posix toybox sample builds: the toybox
  # module's miniconfig over defconfig
  set(tb_frag ${tb_src}/zephyr/toybox.frag)
  set(tb_mirror)
  foreach(f Config.in configure kconfig lib main.c Makefile scripts toys toys.h)
    list(APPEND tb_mirror COMMAND ${CMAKE_COMMAND} -E create_symlink ${tb_src}/${f} ${tb_build}/${f})
  endforeach()
  file(GLOB_RECURSE tb_sources ${tb_src}/toys/*.c ${tb_src}/lib/*.c ${tb_src}/lib/*.h)
  add_custom_command(
    OUTPUT ${guest}
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${tb_build}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${tb_build}
    ${tb_mirror}
    COMMAND ${CMAKE_COMMAND} -E env --unset=CROSS_COMPILE CC=${HOST_CC} HOSTCC=${BUILD_CC}
            KCONFIG_ALLCONFIG=${tb_frag} make -C ${tb_build} -s defconfig
    COMMAND ${CMAKE_COMMAND} -E env --unset=CROSS_COMPILE CC=${HOST_CC} HOSTCC=${BUILD_CC}
            CFLAGS=-fPIE LDFLAGS=-static-pie make -C ${tb_build} -s
    # the applets it was built with, from the build's own host-side lister
    COMMAND sh -c "cd ${tb_build} && ${BUILD_CC} -I . scripts/install.c -o instlist && ./instlist | tr ' ' '\\n' | grep . > applets.txt"
    DEPENDS ${tb_src}/toys.h ${tb_src}/main.c ${tb_frag} ${tb_sources}
    COMMENT "Building toybox for the target with ${HOST_CC}"
    VERBATIM
  )
  set(GUEST_APPLETS ${tb_build}/applets.txt)
endif()
# the applets: a list file, else what toybox prints when run without arguments
set(commands_inc ${ZEPHYR_BINARY_DIR}/include/generated/toybox_commands.inc)
if(GUEST_APPLETS)
  set(list_applets "cat ${GUEST_APPLETS}")
else()
  set(list_applets ${guest})
endif()
add_custom_command(
  OUTPUT ${commands_inc}
  COMMAND sh -c "${list_applets} | tr ' ' '\\n' | grep . | sed 's/.*/\"&\",/' > ${commands_inc}"
  DEPENDS ${guest}
  COMMENT "Listing the toybox applets"
  VERBATIM
)
# stripped and compressed: the image carries the .xz stream and inflates it
# into the root file system at boot (a dictionary the size of the data loses
# nothing against a larger one and is what the decoder allocates)
find_program(XZ xz REQUIRED)
set(guest_xz ${CMAKE_CURRENT_BINARY_DIR}/toybox.xz)
add_custom_command(
  OUTPUT ${guest_xz}
  COMMAND ${CMAKE_STRIP} -o ${guest_xz}.elf ${guest}
  COMMAND sh -c "${XZ} --format=xz --check=crc32 --lzma2=preset=9e,dict=2MiB -c ${guest_xz}.elf > ${guest_xz}"
  DEPENDS ${guest}
  COMMENT "Stripping and compressing toybox"
  VERBATIM
)
add_custom_target(guest DEPENDS ${guest} ${guest_xz} ${commands_inc})
add_dependencies(app guest)

target_sources(app PRIVATE src/main.c src/fatal.c)
target_sources_ifdef(CONFIG_TRACING_USER app PRIVATE ../hello/src/trace.c)
generate_inc_file_for_target(app ${guest_xz} ${ZEPHYR_BINARY_DIR}/include/generated/toybox.inc)
generate_inc_file_for_target(app ${CMAKE_CURRENT_SOURCE_DIR}/guest/demo.sh
                             ${ZEPHYR_BINARY_DIR}/include/generated/demo_sh.inc)

# the build's configuration, gzip-compressed as Linux keeps it in /proc/config.gz
if(CONFIG_KCL_LINUX_TOYBOX_PROC_CONFIG)
  generate_inc_file_for_target(app ${DOTCONFIG}
    ${ZEPHYR_BINARY_DIR}/include/generated/config_gz.inc --gzip
  )
endif()
