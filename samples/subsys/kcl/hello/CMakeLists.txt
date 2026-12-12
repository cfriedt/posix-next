# SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(kcl_linux_hello)

# The guest is an ordinary Linux program, built for the host with the host's
# compiler: static and position independent, so the sample only runs on the
# qemu target of the host's own architecture.
set(GUEST "" CACHE FILEPATH "A prebuilt static-pie Linux executable to run instead")
if(GUEST)
  set(guest ${GUEST})
else()
  # the guest is a Linux program for the target: the host's own compiler when
  # the architectures agree, a Linux cross compiler otherwise
  if(CONFIG_X86_64)
    set(guest_cc_names x86_64-linux-gnu-gcc cc gcc)
  elseif(CONFIG_ARM64)
    set(guest_cc_names aarch64-linux-gnu-gcc)
  elseif(CONFIG_RISCV AND CONFIG_64BIT)
    set(guest_cc_names riscv64-linux-gnu-gcc)
  else()
    message(FATAL_ERROR "no Linux guest build for this architecture")
  endif()
  find_program(HOST_CC NAMES ${guest_cc_names})
  if(NOT HOST_CC)
    message(FATAL_ERROR "Linux compiler for the target not found (one of: ${guest_cc_names}); "
                        "install the distribution's cross toolchain, or pass -DGUEST=<prebuilt>")
  endif()
  set(guest ${CMAKE_CURRENT_BINARY_DIR}/hello)
  add_custom_command(
    OUTPUT ${guest}
    COMMAND ${HOST_CC} -static-pie -O2 -Wall -o ${guest} ${CMAKE_CURRENT_SOURCE_DIR}/guest/hello.c
    DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/guest/hello.c
    COMMENT "Building the Linux guest with ${HOST_CC}"
  )
  if(CONFIG_KCL_LINUX_EXEC_DYNAMIC)
    # the same program dynamically linked, with the host's loader and C library beside it
    set(guest_dyn ${CMAKE_CURRENT_BINARY_DIR}/hello-dyn)
    add_custom_command(
      OUTPUT ${guest_dyn}
      COMMAND ${HOST_CC} -O2 -Wall -o ${guest_dyn} ${CMAKE_CURRENT_SOURCE_DIR}/guest/hello.c
      DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/guest/hello.c
      COMMENT "Building the dynamically linked Linux guest with ${HOST_CC}"
    )
    execute_process(COMMAND ${HOST_CC} -print-file-name=libc.so.6
                    OUTPUT_VARIABLE host_libc OUTPUT_STRIP_TRAILING_WHITESPACE)
    execute_process(COMMAND ${HOST_CC} -print-file-name=ld-linux-x86-64.so.2
                    OUTPUT_VARIABLE host_ldso OUTPUT_STRIP_TRAILING_WHITESPACE)
    foreach(lib host_libc host_ldso)
      if(NOT EXISTS "${${lib}}")
        message(FATAL_ERROR "the host's ${lib} was not found by ${HOST_CC}")
      endif()
    endforeach()
  endif()
  if(CONFIG_KCL_LINUX_EXEC_FIXED)
    # the same program linked at the toolchain's fixed default address (ET_EXEC)
    set(guest_fixed ${CMAKE_CURRENT_BINARY_DIR}/hello-fixed)
    add_custom_command(
      OUTPUT ${guest_fixed}
      COMMAND ${HOST_CC} -static -no-pie -O2 -Wall -o ${guest_fixed}
              ${CMAKE_CURRENT_SOURCE_DIR}/guest/hello.c
      DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/guest/hello.c
      COMMENT "Building the fixed-address Linux guest with ${HOST_CC}"
    )
  endif()
endif()
# stripped and compressed: inflated into the root file system at boot
find_program(XZ xz REQUIRED)
set(guest_xz ${CMAKE_CURRENT_BINARY_DIR}/hello.xz)
add_custom_command(
  OUTPUT ${guest_xz}
  COMMAND ${CMAKE_STRIP} -o ${guest_xz}.elf ${guest}
  COMMAND sh -c "${XZ} --format=xz --check=crc32 --lzma2=preset=9e,dict=2MiB -c ${guest_xz}.elf > ${guest_xz}"
  DEPENDS ${guest}
  COMMENT "Stripping and compressing the Linux guest"
  VERBATIM
)
add_custom_target(guest DEPENDS ${guest} ${guest_xz})
add_dependencies(app guest)

target_sources(app PRIVATE src/main.c)
target_sources_ifdef(CONFIG_TRACING_USER app PRIVATE src/trace.c)
generate_inc_file_for_target(app ${guest_xz} ${ZEPHYR_BINARY_DIR}/include/generated/hello.inc)

if(CONFIG_KCL_LINUX_EXEC_DYNAMIC AND guest_dyn)
  # the guest, the loader and the C library, each compressed on its own
  set(dyn_files "${guest_dyn}" "${host_ldso}" "${host_libc}")
  set(dyn_names hello-dyn ld-linux-x86-64.so.2 libc.so.6)
  foreach(src name IN ZIP_LISTS dyn_files dyn_names)
    set(xz_out ${CMAKE_CURRENT_BINARY_DIR}/${name}.xz)
    add_custom_command(
      OUTPUT ${xz_out}
      COMMAND sh -c "${XZ} --format=xz --check=crc32 --lzma2=preset=9e,dict=2MiB -c ${src} > ${xz_out}"
      DEPENDS ${src}
      COMMENT "Compressing ${name}"
      VERBATIM
    )
    add_custom_target(guest_${name} DEPENDS ${xz_out})
    add_dependencies(app guest_${name})
    generate_inc_file_for_target(app ${xz_out} ${ZEPHYR_BINARY_DIR}/include/generated/${name}.inc)
  endforeach()
endif()

if(CONFIG_KCL_LINUX_EXEC_FIXED AND guest_fixed)
  set(guest_fixed_xz ${CMAKE_CURRENT_BINARY_DIR}/hello-fixed.xz)
  add_custom_command(
    OUTPUT ${guest_fixed_xz}
    COMMAND ${CMAKE_STRIP} -o ${guest_fixed_xz}.elf ${guest_fixed}
    COMMAND sh -c "${XZ} --format=xz --check=crc32 --lzma2=preset=9e,dict=2MiB -c ${guest_fixed_xz}.elf > ${guest_fixed_xz}"
    DEPENDS ${guest_fixed}
    COMMENT "Stripping and compressing the fixed-address Linux guest"
    VERBATIM
  )
  add_custom_target(guest_fixed DEPENDS ${guest_fixed} ${guest_fixed_xz})
  add_dependencies(app guest_fixed)
  generate_inc_file_for_target(app ${guest_fixed_xz}
                               ${ZEPHYR_BINARY_DIR}/include/generated/hello-fixed.inc)
endif()
