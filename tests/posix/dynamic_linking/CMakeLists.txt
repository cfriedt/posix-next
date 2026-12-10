# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(posix_dynamic_linking)

target_sources(app PRIVATE src/main.c)

target_compile_options(app PRIVATE -U_POSIX_C_SOURCE -D_POSIX_C_SOURCE=200809L)
# RTLD_DEFAULT and RTLD_NEXT are XSI; the host's <dlfcn.h> has them under _GNU_SOURCE
target_compile_options(app PRIVATE -U_XOPEN_SOURCE -D_XOPEN_SOURCE=700 -D_GNU_SOURCE)

# The corpus: an object with data, code, a constructor and a destructor; one that
# needs it; one that defines a name of its for RTLD_NEXT to look past.
set(corpus ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(objects libdltest libdluser libdlnext libdltls)
if(CONFIG_NATIVE_LIBC)
  # the host's dlopen() loads host shared objects: built with the host compiler, for
  # the word size of the simulator
  set(libdir ${PROJECT_BINARY_DIR}/lib)
  file(MAKE_DIRECTORY ${libdir})
  file(WRITE ${libdir}/text.txt "not an object\n")
  set(word_size)
  if(NOT CONFIG_64BIT)
    set(word_size -m32)
  endif()
  foreach(obj ${objects})
    set(needed)
    if(obj STREQUAL libdluser)
      set(needed -L${libdir} -l:libdltest.so -Wl,-rpath,${libdir})
      set(needed_file ${libdir}/libdltest.so)
    else()
      set(needed_file)
    endif()
    add_custom_command(OUTPUT ${libdir}/${obj}.so
      COMMAND ${CMAKE_C_COMPILER} ${word_size} -shared -fPIC -o ${libdir}/${obj}.so
              ${corpus}/${obj}.c ${needed}
      DEPENDS ${corpus}/${obj}.c ${needed_file}
    )
    list(APPEND corpus_files ${libdir}/${obj}.so)
  endforeach()
  add_custom_target(dl_corpus DEPENDS ${corpus_files})
  add_dependencies(app dl_corpus)
  target_compile_definitions(app PRIVATE DL_LIB_DIR="${libdir}")
else()
  add_llext_target(libdltest
    OUTPUT  ${PROJECT_BINARY_DIR}/llext/libdltest.so
    SOURCES ${corpus}/libdltest.c
    TYPE    SHARED
  )
  add_llext_target(libdluser
    OUTPUT  ${PROJECT_BINARY_DIR}/llext/libdluser.so
    SOURCES ${corpus}/libdluser.c
    TYPE    SHARED
    NEEDED  libdltest
  )
  add_llext_target(libdlnext
    OUTPUT  ${PROJECT_BINARY_DIR}/llext/libdlnext.so
    SOURCES ${corpus}/libdlnext.c
    TYPE    SHARED
  )
  add_llext_target(libdltls
    OUTPUT  ${PROJECT_BINARY_DIR}/llext/libdltls.so
    SOURCES ${corpus}/libdltls.c
    TYPE    SHARED
  )
  foreach(obj ${objects})
    generate_inc_file_for_target(app ${PROJECT_BINARY_DIR}/llext/${obj}.so
      ${ZEPHYR_BINARY_DIR}/include/generated/${obj}.inc)
  endforeach()
endif()
