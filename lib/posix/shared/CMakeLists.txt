# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_library_include_directories(
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_CURRENT_SOURCE_DIR}/../timers
  ${ZEPHYR_BASE}/kernel/include
  ${ARCH_DIR}/${ARCH}/include
)

zephyr_library_property(ALLOW_EMPTY TRUE)
zephyr_library_compile_options(-U_POSIX_C_SOURCE -D_POSIX_C_SOURCE=200809L)
zephyr_library_compile_options_ifdef(CONFIG_XSI -U_XOPEN_SOURCE -D_XOPEN_SOURCE=700)

if(CONFIG_POSIX_LLEXT_SYMBOLS)
  zephyr_library_sources(llext.c)
endif()

set(NEED_POSIX_TTY FALSE)
if(CONFIG_POSIX_DEVICE_SPECIFIC AND NOT CONFIG_TC_PROVIDES_POSIX_DEVICE_SPECIFIC)
  set(NEED_POSIX_TTY TRUE)
endif()
if(CONFIG_POSIX_DEVICE_SPECIFIC_R AND NOT CONFIG_TC_PROVIDES_POSIX_DEVICE_SPECIFIC_R)
  set(NEED_POSIX_TTY TRUE)
endif()
if(CONFIG_POSIX_JOB_CONTROL AND NOT CONFIG_TC_PROVIDES_POSIX_JOB_CONTROL)
  set(NEED_POSIX_TTY TRUE)
endif()
if(NEED_POSIX_TTY)
  zephyr_library_sources(posix_tty.c)
endif()

set(NEED_POSIX_POOL FALSE)
if(CONFIG_POSIX_BARRIERS AND NOT CONFIG_TC_PROVIDES_POSIX_BARRIERS)
  set(NEED_POSIX_POOL TRUE)
endif()
if(CONFIG_POSIX_SPIN_LOCKS AND NOT CONFIG_TC_PROVIDES_POSIX_SPIN_LOCKS)
  set(NEED_POSIX_POOL TRUE)
endif()
if(CONFIG_POSIX_RW_LOCKS AND NOT CONFIG_TC_PROVIDES_POSIX_RW_LOCKS)
  set(NEED_POSIX_POOL TRUE)
endif()
if(CONFIG_POSIX_SEMAPHORES AND NOT CONFIG_TC_PROVIDES_POSIX_SEMAPHORES)
  set(NEED_POSIX_POOL TRUE)
endif()
if(NEED_POSIX_POOL)
  zephyr_library_sources(posix_pool.c)
endif()

set(NEED_ENV_COMMON FALSE)
if(CONFIG_POSIX_SINGLE_PROCESS AND NOT CONFIG_TC_PROVIDES_POSIX_SINGLE_PROCESS)
  set(NEED_ENV_COMMON TRUE)
endif()
if(CONFIG_XSI_SINGLE_PROCESS AND NOT CONFIG_TC_PROVIDES_XSI_SINGLE_PROCESS)
  set(NEED_ENV_COMMON TRUE)
endif()
if(NEED_ENV_COMMON AND NOT CONFIG_LLEXT_LIBC_SHARED)
  zephyr_library_sources(env_common.c)
endif()

if(CONFIG_SIGNAL AND NOT CONFIG_NATIVE_LIBC)
  zephyr_library_sources(z_sig_mask.c)
endif()

set(NEED_SIG_POSIX FALSE)
if(CONFIG_POSIX_SIGNALS AND NOT CONFIG_TC_PROVIDES_POSIX_SIGNALS)
  set(NEED_SIG_POSIX TRUE)
endif()
if(CONFIG_XSI_SIGNALS AND NOT CONFIG_TC_PROVIDES_XSI_SIGNALS)
  set(NEED_SIG_POSIX TRUE)
endif()
if(NEED_SIG_POSIX AND NOT CONFIG_NATIVE_LIBC)
  zephyr_library_sources(z_sig_posix.c)
endif()

set(NEED_POSIX_SIGEV FALSE)
if(CONFIG_POSIX_TIMERS AND NOT CONFIG_TC_PROVIDES_POSIX_TIMERS)
  set(NEED_POSIX_SIGEV TRUE)
endif()
if(CONFIG_POSIX_MESSAGE_PASSING AND NOT CONFIG_TC_PROVIDES_POSIX_MESSAGE_PASSING)
  set(NEED_POSIX_SIGEV TRUE)
endif()
if(NEED_POSIX_SIGEV AND NOT CONFIG_NATIVE_LIBC)
  zephyr_library_sources(sigev.c)
endif()

if((CONFIG_POSIX_THREADS AND NOT CONFIG_TC_PROVIDES_POSIX_THREADS) OR
   (CONFIG_POSIX_THREAD_PRIORITY_SCHEDULING AND NOT CONFIG_TC_PROVIDES_POSIX_THREAD_PRIORITY_SCHEDULING))
  zephyr_library_sources(pthread_priority.c)
endif()

if(CONFIG_POSIX_DEVICE_IO AND NOT CONFIG_TC_PROVIDES_POSIX_DEVICE_IO)
  zephyr_library_sources(timeval_to_timespec.c)
endif()


set(NEED_EXE_RESOLVE FALSE)
if(CONFIG_POSIX_MULTI_PROCESS AND NOT CONFIG_TC_PROVIDES_POSIX_MULTI_PROCESS)
  set(NEED_EXE_RESOLVE TRUE)
endif()
if(CONFIG_POSIX_SPAWN AND NOT CONFIG_TC_PROVIDES_POSIX_SPAWN)
  set(NEED_EXE_RESOLVE TRUE)
endif()
if(NEED_EXE_RESOLVE)
  zephyr_library_sources(exe_path.c)
  zephyr_library_sources_ifdef(CONFIG_POSIX_EXEC_LLEXT exec_script.c)
endif()

set(NEED_POSIX_ATFORK FALSE)
if(CONFIG_POSIX_THREADS AND NOT CONFIG_TC_PROVIDES_POSIX_THREADS)
  set(NEED_POSIX_ATFORK TRUE)
endif()
if(CONFIG_POSIX_MULTI_PROCESS AND NOT CONFIG_TC_PROVIDES_POSIX_MULTI_PROCESS)
  set(NEED_POSIX_ATFORK TRUE)
endif()
if(NEED_POSIX_ATFORK OR (CONFIG_POSIX_FILE_ATTRIBUTES AND NOT CONFIG_TC_PROVIDES_POSIX_FILE_ATTRIBUTES))
  zephyr_library_sources(process_attr.c)
endif()
if(NEED_POSIX_ATFORK)
  zephyr_library_sources(atfork_common.c)

  # Import all custom POSIX_THREAD_ATFORK_MIN_ requirements
  import_kconfig(CONFIG_POSIX_THREAD_ATFORK_MIN_ ${DOTCONFIG} atfork_min_keys)

  set(atfork_max 0)
  foreach(min_size ${atfork_min_keys})
    if(${min_size} GREATER ${atfork_max})
      set(atfork_max ${${min_size}})
    endif()
  endforeach()

  if(CONFIG_POSIX_THREAD_ATFORK_MAX LESS "${atfork_max}")
    # Only warn if default value 0 has been modified
    if(NOT CONFIG_POSIX_THREAD_ATFORK_MAX EQUAL 0)
      message(WARNING "
        CONFIG_POSIX_THREAD_ATFORK_MAX is less than requested minimum:
          ${CONFIG_POSIX_THREAD_ATFORK_MAX} < ${atfork_max}
        Setting the pthread_atfork() table size to ${atfork_max}")
    endif()
  else()
    set(atfork_max ${CONFIG_POSIX_THREAD_ATFORK_MAX})
  endif()

  zephyr_compile_definitions(POSIX_THREAD_ATFORK_MAX=${atfork_max})
endif()
