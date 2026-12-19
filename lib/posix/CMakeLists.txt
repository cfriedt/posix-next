# SPDX-License-Identifier: Apache-2.0

if(CONFIG_NETWORKING OR CONFIG_POSIX_NETWORKING)
  # Expose private header directory for <zephyr/posix/net/conversion.h>
  zephyr_include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)
endif()

# zephyr-keep-sorted-start
add_subdirectory_ifdef(CONFIG_EVENTFD eventfd)
add_subdirectory_ifdef(CONFIG_POSIX_C_LANG_SUPPORT_R c_lang_support_r)
add_subdirectory_ifdef(CONFIG_POSIX_C_LANG_WIDE_CHAR c_lang_wide_char)
add_subdirectory_ifdef(CONFIG_POSIX_C_LIB_EXT c_lib_ext)
add_subdirectory_ifdef(CONFIG_POSIX_SHELL shell)
# zephyr-keep-sorted-stop

if(CONFIG_POSIX_SYSTEM_INTERFACES)

zephyr_compile_options("SHELL: $<$<COMPILE_LANGUAGE:C>:$<TARGET_PROPERTY:compiler,imacros> ${ZEPHYR_POSIX_NEXT_MODULE_DIR}/include/zephyr/posix/posix_features.h>")
zephyr_compile_options("SHELL: $<$<COMPILE_LANGUAGE:CXX>:$<TARGET_PROPERTY:compiler,imacros> ${ZEPHYR_POSIX_NEXT_MODULE_DIR}/include/zephyr/posix/posix_features.h>")

add_subdirectory(shared)

# zephyr-keep-sorted-start
add_subdirectory_ifdef(CONFIG_POSIX_ADVISORY_INFO advisory_info)
add_subdirectory_ifdef(CONFIG_POSIX_ASYNCHRONOUS_IO asynchronous_io)
add_subdirectory_ifdef(CONFIG_POSIX_BARRIERS barriers)
add_subdirectory_ifdef(CONFIG_POSIX_CLOCK_SELECTION clock_selection)
add_subdirectory_ifdef(CONFIG_POSIX_CPUTIME cputime)
add_subdirectory_ifdef(CONFIG_POSIX_DEVICE_IO device_io)
add_subdirectory_ifdef(CONFIG_POSIX_DEVICE_SPECIFIC device_specific)
add_subdirectory_ifdef(CONFIG_POSIX_DEVICE_SPECIFIC_R device_specific_r)
add_subdirectory_ifdef(CONFIG_POSIX_DYNAMIC_LINKING dynamic_linking)
add_subdirectory_ifdef(CONFIG_POSIX_FD_MGMT fd_mgmt)
add_subdirectory_ifdef(CONFIG_POSIX_FIFO fifo)
add_subdirectory_ifdef(CONFIG_POSIX_FIFO_FD fifo_fd)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_ATTRIBUTES file_attributes)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_ATTRIBUTES_FD file_attributes_fd)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_LOCKING file_locking)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_SYSTEM file_system)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_SYSTEM_EXT file_system_ext)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_SYSTEM_FD file_system_fd)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_SYSTEM_GLOB file_system_glob)
add_subdirectory_ifdef(CONFIG_POSIX_FILE_SYSTEM_R file_system_r)
add_subdirectory_ifdef(CONFIG_POSIX_FSYNC fsync)
add_subdirectory_ifdef(CONFIG_POSIX_JOB_CONTROL job_control)
add_subdirectory_ifdef(CONFIG_POSIX_MAPPED_FILES mapped_files)
add_subdirectory_ifdef(CONFIG_POSIX_MEMLOCK memlock)
add_subdirectory_ifdef(CONFIG_POSIX_MEMLOCK_RANGE memlock_range)
add_subdirectory_ifdef(CONFIG_POSIX_MEMORY_PROTECTION memory_protection)
add_subdirectory_ifdef(CONFIG_POSIX_MESSAGE_PASSING message_passing)
add_subdirectory_ifdef(CONFIG_POSIX_MULTI_PROCESS multi_process)
add_subdirectory_ifdef(CONFIG_POSIX_SPAWN spawn)
add_subdirectory_ifdef(CONFIG_POSIX_NETWORKING networking)
add_subdirectory_ifdef(CONFIG_POSIX_NON_PORTABLE non_portable)
add_subdirectory_ifdef(CONFIG_POSIX_PIPE pipe)
add_subdirectory_ifdef(CONFIG_POSIX_SIGNALS_EXT signals_ext)
add_subdirectory_ifdef(CONFIG_POSIX_PRIORITY_SCHEDULING priority_scheduling)
add_subdirectory_ifdef(CONFIG_POSIX_REALTIME_SIGNALS realtime_signals)
add_subdirectory_ifdef(CONFIG_POSIX_REGEXP regexp)
add_subdirectory_ifdef(CONFIG_POSIX_THREAD_PRIORITY_SCHEDULING thread_priority_scheduling)
add_subdirectory_ifdef(CONFIG_POSIX_RW_LOCKS rw_locks)
add_subdirectory_ifdef(CONFIG_POSIX_SEMAPHORES semaphores)
add_subdirectory_ifdef(CONFIG_POSIX_SHARED_MEMORY_OBJECTS shared_memory_objects)
add_subdirectory_ifdef(CONFIG_POSIX_SHELL_FUNC shell_func)
add_subdirectory_ifdef(CONFIG_POSIX_SIGNAL_JUMP signal_jump)
add_subdirectory_ifdef(CONFIG_POSIX_SIGNALS signals)
add_subdirectory_ifdef(CONFIG_POSIX_SINGLE_PROCESS single_process)
add_subdirectory_ifdef(CONFIG_POSIX_SPIN_LOCKS spin_locks)
add_subdirectory_ifdef(CONFIG_POSIX_SYMBOLIC_LINKS symbolic_links)
add_subdirectory_ifdef(CONFIG_POSIX_SYMBOLIC_LINKS_FD symbolic_links_fd)
add_subdirectory_ifdef(CONFIG_POSIX_SYNCHRONIZED_IO synchronized_io)
add_subdirectory_ifdef(CONFIG_POSIX_SYSTEM_DATABASE system_database)
add_subdirectory_ifdef(CONFIG_POSIX_SYSTEM_DATABASE_R system_database_r)
add_subdirectory_ifdef(CONFIG_POSIX_THREAD_CPUTIME thread_cputime)
add_subdirectory_ifdef(CONFIG_POSIX_THREADS threads_base)
add_subdirectory_ifdef(CONFIG_POSIX_THREADS_EXT threads_ext)
add_subdirectory_ifdef(CONFIG_POSIX_TIMERS timers)
add_subdirectory_ifdef(CONFIG_POSIX_USER_GROUPS user_groups)
add_subdirectory_ifdef(CONFIG_POSIX_USER_GROUPS_R user_groups_r)
add_subdirectory_ifdef(CONFIG_XSI_DEVICE_IO xsi_device_io)
add_subdirectory_ifdef(CONFIG_XSI_FILE_SYSTEM xsi_file_system)
add_subdirectory_ifdef(CONFIG_XSI_MULTI_PROCESS xsi_multi_process)
add_subdirectory_ifdef(CONFIG_XSI_REALTIME xsi_realtime)
add_subdirectory_ifdef(CONFIG_XSI_SINGLE_PROCESS xsi_single_process)
add_subdirectory_ifdef(CONFIG_XSI_SIGNALS xsi_signals)
add_subdirectory_ifdef(CONFIG_XSI_STREAMS xsi_streams)
add_subdirectory_ifdef(CONFIG_XSI_SYSTEM_LOGGING xsi_system_logging)
add_subdirectory_ifdef(CONFIG_XSI_THREADS_EXT xsi_threads_ext)
# zephyr-keep-sorted-stop

if(CONFIG_LLEXT_LIBC_SHARED)
  # the libraries /lib/libposix.so is built from: the same source selection as the image's POSIX
  # layer, compiled a second time as an extension (position-independent, no partitions)
  get_property(zephyr_libs GLOBAL PROPERTY ZEPHYR_LIBS)
  set(posix_libs)
  foreach(lib ${zephyr_libs})
    get_target_property(dir ${lib} SOURCE_DIR)
    if(dir MATCHES "^${CMAKE_CURRENT_LIST_DIR}")
      list(APPEND posix_libs ${lib})
    endif()
  endforeach()
  set(POSIX_SHARED_LIBS ${posix_libs} CACHE INTERNAL "the libraries /lib/libposix.so is built from")
endif()

# the compile options a Zephyr library carries through the interface libraries
# zephyr_library_compile_options() links it with
function(posix_shared_library_options lib out)
  get_target_property(opts ${lib} COMPILE_OPTIONS)
  if(NOT opts)
    set(opts)
  endif()
  get_target_property(links ${lib} LINK_LIBRARIES)
  foreach(l ${links})
    if(l MATCHES "^options_interface_lib_")
      get_target_property(iopts ${l} INTERFACE_COMPILE_OPTIONS)
      if(iopts)
        list(APPEND opts ${iopts})
      endif()
    endif()
  endforeach()
  set(${out} ${opts} PARENT_SCOPE)
endfunction()

# add_posix_shared_target(<name> OUTPUT <file> LIBC <libc target>): /lib/libposix.so, SONAME
# libposix.so, needing the libc.so of add_libc_shared_target(); every source of the image's POSIX
# libraries, compiled with the library's own include directories, definitions and options; the
# two objects must define disjoint symbols, which the check proves
function(add_posix_shared_target target_name)
  set(single_args OUTPUT LIBC)
  cmake_parse_arguments(PARSE_ARGV 1 PX "" "${single_args}" "")
  zephyr_check_arguments_required_all("add_posix_shared_target" PX OUTPUT LIBC)

  set(sources)
  foreach(lib ${POSIX_SHARED_LIBS})
    get_target_property(dir ${lib} SOURCE_DIR)
    get_target_property(srcs ${lib} SOURCES)
    if(NOT srcs)
      continue()
    endif()
    foreach(src ${srcs})
      if(NOT IS_ABSOLUTE ${src})
        set(src ${dir}/${src})
      endif()
      list(APPEND sources ${src})
    endforeach()
  endforeach()
  add_llext_target(${target_name}
    OUTPUT  ${PX_OUTPUT}
    SOURCES ${sources}
    TYPE    SHARED
    SONAME  libposix.so
    NEEDED  ${PX_LIBC}
  )
  set(lib ${target_name}_llext_lib)
  # the target libgcc: a soft-float board calls it for the layer's double arithmetic
  if(NOT CONFIG_LLEXT_EXPORT_SYMBOL_GROUP_COMPILER_RT)
    target_link_options(${lib} PRIVATE $<TARGET_PROPERTY:linker,lib_include_dir>)
    target_link_libraries(${lib} PRIVATE $<TARGET_PROPERTY:linker,rt_library>)
  endif()
  foreach(plib ${POSIX_SHARED_LIBS})
    get_target_property(dir ${plib} SOURCE_DIR)
    get_target_property(srcs ${plib} SOURCES)
    if(NOT srcs)
      continue()
    endif()
    set(abs)
    foreach(src ${srcs})
      if(NOT IS_ABSOLUTE ${src})
        set(src ${dir}/${src})
      endif()
      list(APPEND abs ${src})
    endforeach()
    get_target_property(incs ${plib} INCLUDE_DIRECTORIES)
    get_target_property(defs ${plib} COMPILE_DEFINITIONS)
    posix_shared_library_options(${plib} opts)
    if(incs)
      set_source_files_properties(${abs} TARGET_DIRECTORY ${lib} PROPERTIES INCLUDE_DIRECTORIES "${incs}")
    endif()
    if(defs)
      set_source_files_properties(${abs} TARGET_DIRECTORY ${lib} PROPERTIES COMPILE_DEFINITIONS "${defs}")
    endif()
    if(opts)
      set_source_files_properties(${abs} TARGET_DIRECTORY ${lib} PROPERTIES COMPILE_OPTIONS "${opts}")
    endif()
  endforeach()
  get_target_property(libc_lib ${PX_LIBC} lib_target)
  add_custom_command(TARGET ${lib} POST_BUILD
    COMMAND ${PYTHON_EXECUTABLE} ${ZEPHYR_BASE}/scripts/build/llext_check_shared.py
            --soname libposix.so --needed libc.so --disjoint $<TARGET_FILE:${libc_lib}>
            $<TARGET_FILE:${lib}>
    COMMENT "Checking that ${target_name} and ${PX_LIBC} define disjoint symbols"
    VERBATIM
  )
endfunction()

if(CONFIG_LLEXT_LIBC_SHARED)
  add_posix_shared_target(libposix OUTPUT ${PROJECT_BINARY_DIR}/llext/libposix.so LIBC libc)
  set(LIBPOSIX_SHARED_FILE ${PROJECT_BINARY_DIR}/llext/libposix.so CACHE INTERNAL
      "the libposix.so the build makes")
endif()

endif() # CONFIG_POSIX_SYSTEM_INTERFACES
