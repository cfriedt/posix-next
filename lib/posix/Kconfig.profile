# Copyright (c) 2024 Tenstorrent
#
# SPDX-License-Identifier: Apache-2.0

config POSIX_API
	bool "POSIX APIs"
	imply POSIX_SYSTEM_INTERFACES
	imply POSIX_BASE_DEFINITIONS # clock_gettime(), pthread_create(), sem_get(), etc
	imply POSIX_AEP_REALTIME_MINIMAL # CLOCK_MONOTONIC, pthread_attr_setstack(), etc
	imply POSIX_NETWORKING if NETWORKING # inet_ntoa(), socket(), etc
	imply EVENTFD # eventfd(), eventfd_read(), eventfd_write()
	imply POSIX_FD_MGMT # open(), close(), read(), write()
	imply POSIX_MULTI_PROCESS # sleep(), getpid(), etc
	imply XSI_SINGLE_PROCESS # gettimeofday()
	select DEPRECATED
	help
	  This option is deprecated. Applications should select CONFIG_POSIX_AEP_CHOICE_BASE,
	  CONFIG_POSIX_AEP_CHOICE_PSE51, CONFIG_POSIX_AEP_CHOICE_PSE52, CONFIG_POSIX_AEP_CHOICE_PSE53,
	  or CONFIG_POSIX_AEP_CHOICE_PSE54. Libraries should depend on
	  CONFIG_POSIX_SYSTEM_INTERFACES and other POSIX Option Groups.

choice POSIX_AEP_CHOICE
	prompt "POSIX Subprofile"
	default POSIX_AEP_CHOICE_ZEPHYR
	help
	  This choice is intended to help users select the correct POSIX profile for their
	  application. Choices are based on IEEE 1003.13-2003 (now inactive / reserved) and
	  extrapolated to the more recent Subprofiling Option Groups in IEEE 1003.3-2017.

	  A subprofile enables its Option Groups and Options by default; each of them may
	  still be disabled individually, and further Option Groups may be enabled on top.
	  The conformance macros (_POSIX_AEP_REALTIME_MINIMAL and so on) are defined only
	  when every constituent of the subprofile is actually enabled.

config POSIX_AEP_CHOICE_NONE
	bool "No POSIX subprofile"
	help
	  No POSIX subprofile is selected.

config POSIX_AEP_CHOICE_ZEPHYR
	bool "Minimal Zephyr System Profile"
	imply POSIX_C_LIB_EXT
	imply POSIX_C_LANG_SUPPORT_R
	help
	  Zephyr expects certain POSIX functions to be available throughout the build environment,
	  such as gmtime_r(), strnlen(), strtok_r(), and possibly others.

	  These functions are divided into two standalone Option Groups that may be enabled
	  independently of the remainder of the POSIX API implementation; namely POSIX_C_LIB_EXT and
	  POSIX_C_LANG_SUPPORT_R. If not referenced by the Zephyr kernel or application, there are no
	  resource implications for enabling these option groups.

	  Unlike pre-defined, standard POSIX subprofiles, this subprofile is custom to Zephyr and
	  therefore does not need to include the base definitions or system interfaces that would
	  otherwise be required for a conformant POSIX system or subprofile. This system profile
	  does not itself meet the requirements for POSIX implementation conformance.

config POSIX_AEP_CHOICE_BASE
	bool "Minimal POSIX System Profile"
	imply POSIX_SYSTEM_INTERFACES
	help
	  Only enable the base definitions required for all POSIX systems.

config POSIX_AEP_CHOICE_PSE51
	bool "Minimal Realtime System Profile (PSE51)"
	imply POSIX_SYSTEM_INTERFACES
	imply POSIX_AEP_REALTIME_MINIMAL
	help
	  PSE51 includes POSIX Base Definitions (System Interfaces) plus PSE51 delta:
	  option groups POSIX_DEVICE_IO, POSIX_FILE_LOCKING, POSIX_SIGNALS,
	  POSIX_SINGLE_PROCESS, POSIX_THREADS_EXT; and options
	  _POSIX_FSYNC, _POSIX_MEMLOCK, _POSIX_MEMLOCK_RANGE, _POSIX_MONOTONIC_CLOCK,
	  _POSIX_SHARED_MEMORY_OBJECTS, _POSIX_SYNCHRONIZED_IO,
	  _POSIX_THREAD_ATTR_STACKADDR, _POSIX_THREAD_ATTR_STACKSIZE,
	  _POSIX_THREAD_CPUTIME, _POSIX_THREAD_PRIO_INHERIT,
	  _POSIX_THREAD_PRIO_PROTECT, _POSIX_THREAD_PRIORITY_SCHEDULING.

config POSIX_AEP_CHOICE_PSE52
	bool "Realtime Controller System Profile (PSE52)"
	imply POSIX_SYSTEM_INTERFACES
	imply POSIX_AEP_REALTIME_MINIMAL
	imply POSIX_AEP_REALTIME_CONTROLLER
	imply POSIX_NON_PORTABLE
	help
	  PSE52 includes POSIX Base Definitions (System Interfaces) and all of PSE51.
	  Additionally enables POSIX_FD_MGMT, POSIX_FILE_SYSTEM, and
	  _POSIX_MESSAGE_PASSING.

config POSIX_AEP_CHOICE_PSE53
	bool "Dedicated Realtime System Profile (PSE53)"
	imply POSIX_SYSTEM_INTERFACES
	imply POSIX_AEP_REALTIME_MINIMAL
	imply POSIX_AEP_REALTIME_CONTROLLER
	imply POSIX_AEP_REALTIME_DEDICATED
	help
	  PSE53 includes POSIX Base Definitions, PSE51, and PSE52, plus PSE53 delta:
	  option groups POSIX_MULTI_PROCESS, POSIX_NETWORKING, POSIX_PIPE, and
	  POSIX_SIGNAL_JUMP (where the configured C library supports it; see
	  CONFIG_POSIX_SIGNAL_JUMP); and options _POSIX_CPUTIME,
	  _POSIX_PRIORITY_SCHEDULING, _POSIX_RAW_SOCKETS, _POSIX_SPAWN, and
	  _POSIX_SPORADIC_SERVER.

config POSIX_AEP_CHOICE_NETAPP
	bool "Network Appliance Profile"
	imply POSIX_SYSTEM_INTERFACES
	imply POSIX_AEP_REALTIME_MINIMAL
	imply POSIX_AEP_REALTIME_CONTROLLER
	imply POSIX_NETWORKING if NETWORKING
	imply POSIX_RAW_SOCKETS if NETWORKING
	imply POSIX_CPUTIME
	imply POSIX_PRIORITY_SCHEDULING
	help
	  This profile is custom to Zephyr and does not correspond to a standard POSIX subprofile.
	  It includes all features of PSE52 as well as the networking interfaces of PSE53, but not
	  its multi-process, pipe, spawn or sporadic server interfaces. It is intended for
	  networked applications that do not need process management. The networking interfaces
	  are only enabled when CONFIG_NETWORKING is enabled.

config POSIX_AEP_CHOICE_PSE54
	bool "Multi-Purpose Realtime System Profile (PSE54)"
	imply POSIX_SYSTEM_INTERFACES
	imply POSIX_AEP_REALTIME_MINIMAL
	imply POSIX_AEP_REALTIME_CONTROLLER
	imply POSIX_AEP_REALTIME_DEDICATED
	imply POSIX_AEP_REALTIME_MULTI
	help
	  PSE54 includes POSIX Base Definitions, PSE51, PSE52, and PSE53, plus PSE54 delta:
	  option groups POSIX_C_LANG_WIDE_CHAR, POSIX_DEVICE_SPECIFIC, POSIX_DEVICE_SPECIFIC_R,
	  POSIX_DYNAMIC_LINKING (where the MMU, llext and file system support allow it),
	  POSIX_FIFO, POSIX_FILE_ATTRIBUTES, POSIX_FILE_SYSTEM_EXT, POSIX_FILE_SYSTEM_GLOB,
	  POSIX_JOB_CONTROL, POSIX_REGEXP, POSIX_SHELL_FUNC (where the configured file system
	  and llext support allow it), POSIX_SYMBOLIC_LINKS, POSIX_SYSTEM_DATABASE,
	  POSIX_SYSTEM_DATABASE_R, POSIX_USER_GROUPS, POSIX_USER_GROUPS_R,
	  XSI_SYSTEM_LOGGING; and options
	  _POSIX_ADVISORY_INFO and _POSIX_THREAD_PROCESS_SHARED.

	  PSE54 also requires _POSIX_SAVED_IDS and the Shell and Utilities volume
	  (_POSIX2_*), neither of which Zephyr provides, so the profile enables every
	  constituent it can but _POSIX_AEP_REALTIME_MULTI is not advertised.

endchoice # POSIX_AEP_CHOICE

config POSIX_TEST_LINUX_COMPAT
	bool "Test POSIX suites are compatible with Linux"
	depends on TEST
	help
	  Used by Twister linux_compat variants on native_sim. When set,
	  NATIVE_LIBC_INCOMPATIBLE is not selected, allowing host libc
	  (CONFIG_NATIVE_LIBC). Per-suite test Kconfig sets
	  CONFIG_TC_PROVIDES_<OPTION_GROUP>=y for the option group under test.

	  The "DUT" in this case becomes the testsuite itself. By transitive
	  property, if Linux passes against the testsuite and Zephyr passes
	  the testsuite, Linux and Zephyr are approximately compatible to the
	  extent of coverage provided by the testsuite.

if POSIX_SYSTEM_INTERFACES

# Note: mandatory options have changed significantly between Issues 6, 7, and 8
# https://pubs.opengroup.org/onlinepubs/009695399/basedefs/xbd_chap02.html#tag_02_01_03_01
# https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap02.html#tag_02_01_03_01
# https://pubs.opengroup.org/onlinepubs/9799919799/basedefs/V1_chap02.html#tag_02_01_03_01

# Mandatory POSIX System Interfaces (base profile)
config POSIX_BASE_DEFINITIONS
	bool
	default y
	imply POSIX_ASYNCHRONOUS_IO
	imply POSIX_BARRIERS
	imply POSIX_CLOCK_SELECTION
	imply POSIX_MAPPED_FILES
	imply POSIX_MEMORY_PROTECTION
	imply POSIX_MONOTONIC_CLOCK
	imply POSIX_RW_LOCKS
	imply POSIX_REALTIME_SIGNALS
	imply POSIX_SEMAPHORES
	imply POSIX_SPIN_LOCKS
	# see below to satisfy _POSIX_THREAD_SAFE_FUNCTIONS
	imply POSIX_THREADS
	imply POSIX_TIMEOUTS
	imply POSIX_TIMERS
	# to satisfy _POSIX_THREAD_SAFE_FUNCTIONS	
	imply POSIX_FILE_SYSTEM_R
	imply POSIX_C_LANG_SUPPORT_R
	imply ZVFS_RESERVE_STDIO_FDS
	help
	  This option is not user configurable. It may be configured indirectly by selecting
	  CONFIG_POSIX_AEP_CHOICE_BASE=y.

# This profile builds on top of POSIX_BASE_DEFINITIONS
config POSIX_AEP_REALTIME_MINIMAL
	bool
	# Option Groups
	imply POSIX_DEVICE_IO
	imply POSIX_FILE_LOCKING
	imply POSIX_SIGNALS
	imply POSIX_SINGLE_PROCESS
	imply POSIX_THREADS_EXT
	# Options
	imply POSIX_FSYNC
	imply POSIX_MEMLOCK
	imply POSIX_MEMLOCK_RANGE
	imply POSIX_SHARED_MEMORY_OBJECTS
	imply POSIX_SYNCHRONIZED_IO
	imply POSIX_THREAD_ATTR_STACKADDR
	imply POSIX_THREAD_ATTR_STACKSIZE
	imply POSIX_THREAD_CPUTIME
	imply POSIX_THREAD_PRIO_INHERIT
	imply POSIX_THREAD_PRIO_PROTECT
	imply POSIX_THREAD_PRIORITY_SCHEDULING
	imply POSIX_THREAD_SPORADIC_SERVER
	help
	  Internal PSE51 profile (POSIX_AEP_CHOICE_PSE51). Inherits
	  POSIX_BASE_DEFINITIONS and enables the PSE51 option groups and individual
	  options listed in the choice help for POSIX_AEP_CHOICE_PSE51.

# This profile builds on top of POSIX_AEP_REALTIME_MINIMAL
config POSIX_AEP_REALTIME_CONTROLLER
	bool
	# Option Groups
	imply POSIX_FD_MGMT
	imply POSIX_FILE_SYSTEM
	# Options
	imply POSIX_MESSAGE_PASSING
	help
	  Internal PSE52 profile (POSIX_AEP_CHOICE_PSE52). Inherits PSE51 and adds
	  POSIX_FD_MGMT, POSIX_FILE_SYSTEM, and _POSIX_MESSAGE_PASSING.

# This profile builds on top of POSIX_AEP_REALTIME_CONTROLLER
config POSIX_AEP_REALTIME_DEDICATED
	bool
	# Option Groups
	# POSIX_EVENT_MGMT (select, FD_SET, etc, moved to POSIX_DEVICE_IO)
	imply POSIX_MULTI_PROCESS
	imply POSIX_NETWORKING
	imply POSIX_PIPE
	# POSIX_SIGNAL_JUMP builds on the configured libc's setjmp(); see its Kconfig
	imply POSIX_SIGNAL_JUMP if !NATIVE_BUILD || NATIVE_LIBC
	# Options
	imply POSIX_CPUTIME
	# POSIX_PRIORITIZED_IO defaults to enabled with POSIX_ASYNCHRONOUS_IO
	imply POSIX_PRIORITY_SCHEDULING
	imply POSIX_RAW_SOCKETS
	imply POSIX_SPAWN
	imply POSIX_SPORADIC_SERVER
	help
	  Internal PSE53 profile (POSIX_AEP_CHOICE_PSE53). Inherits PSE52 and adds
	  POSIX_MULTI_PROCESS, POSIX_NETWORKING, POSIX_PIPE, POSIX_SIGNAL_JUMP
	  (where the configured C library supports it), _POSIX_CPUTIME,
	  _POSIX_PRIORITY_SCHEDULING, _POSIX_RAW_SOCKETS, _POSIX_SPAWN, and
	  _POSIX_SPORADIC_SERVER.

# This profile builds on top of POSIX_AEP_REALTIME_DEDICATED
config POSIX_AEP_REALTIME_MULTI
	bool
	# Option Groups
	imply POSIX_C_LANG_WIDE_CHAR
	imply POSIX_DEVICE_SPECIFIC
	imply POSIX_DEVICE_SPECIFIC_R
	imply POSIX_DYNAMIC_LINKING
	imply POSIX_FIFO
	imply POSIX_FILE_ATTRIBUTES
	imply POSIX_FILE_SYSTEM_EXT
	imply POSIX_FILE_SYSTEM_GLOB
	imply POSIX_JOB_CONTROL
	imply POSIX_REGEXP
	imply POSIX_SHELL_FUNC
	imply POSIX_SYMBOLIC_LINKS
	imply POSIX_SYSTEM_DATABASE
	imply POSIX_SYSTEM_DATABASE_R
	imply POSIX_USER_GROUPS
	imply POSIX_USER_GROUPS_R
	# POSIX_WIDE_CHAR_DEVICE_IO is provided by the configured C library
	imply XSI_SYSTEM_LOGGING
	# Options
	imply POSIX_ADVISORY_INFO
	imply POSIX_THREAD_PROCESS_SHARED
	# _POSIX_CHOWN_RESTRICTED and _POSIX_VDISABLE are always defined
	# _POSIX_JOB_CONTROL and _POSIX_SHELL follow from the option groups above
	# _POSIX_SAVED_IDS and the Shell and Utilities volume are not supported
	help
	  Internal PSE54 profile (POSIX_AEP_CHOICE_PSE54). Inherits PSE53 and adds the
	  interactive, multi-user and full file system option groups listed in the choice
	  help for POSIX_AEP_CHOICE_PSE54.

endif # POSIX_SYSTEM_INTERFACES
