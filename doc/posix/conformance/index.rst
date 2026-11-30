.. _posix_conformance:

POSIX Conformance
#################

As per `IEEE 1003.1-2017`_, this section details Zephyr's POSIX conformance.
See :ref:`POSIX Options <posix_options>` for per-option pages and
:ref:`POSIX Option Groups <posix_option_groups>` for bundled API groups.

.. _IEEE 1003.1-2017: https://standards.ieee.org/ieee/1003.1/7101/

.. _posix_system_interfaces:

POSIX System Interfaces
=======================

.. The following have values greater than -1 in Zephyr, conformant with the POSIX specification.

.. csv-table:: POSIX System Interfaces
   :header: Symbol, Support, Remarks
   :widths: 50, 10, 50

    _POSIX_CHOWN_RESTRICTED, 0,
    _POSIX_NO_TRUNC, 0,
    _POSIX_VDISABLE, ``'\0'``,

.. _posix_system_interfaces_required:

.. csv-table:: POSIX System Interfaces
   :header: Symbol, Support, Remarks
   :widths: 50, 10, 50

    _POSIX_VERSION, 200809L,
    :ref:`_POSIX_ASYNCHRONOUS_IO<posix_option_asynchronous_io>`, 200809L, :kconfig:option:`CONFIG_POSIX_ASYNCHRONOUS_IO`
    :ref:`_POSIX_BARRIERS<posix_option_barriers>`, 200809L, :kconfig:option:`CONFIG_POSIX_BARRIERS`
    :ref:`_POSIX_CLOCK_SELECTION<posix_option_clock_selection>`, 200809L, :kconfig:option:`CONFIG_POSIX_CLOCK_SELECTION`
    :ref:`_POSIX_MAPPED_FILES<posix_option_mapped_files>`, 200809L, :kconfig:option:`CONFIG_POSIX_MAPPED_FILES`
    :ref:`_POSIX_MEMORY_PROTECTION<posix_option_memory_protection>`, 200809L, :kconfig:option:`CONFIG_POSIX_MEMORY_PROTECTION`
    :ref:`_POSIX_READER_WRITER_LOCKS<posix_option_reader_writer_locks>`, 200809L, :kconfig:option:`CONFIG_POSIX_RW_LOCKS`
    :ref:`_POSIX_REALTIME_SIGNALS<posix_option_realtime_signals>`, 200809L, :kconfig:option:`CONFIG_POSIX_REALTIME_SIGNALS`
    :ref:`_POSIX_REGEXP<posix_option_group_regexp>`, 200809L, :kconfig:option:`CONFIG_POSIX_REGEXP`
    :ref:`_POSIX_SEMAPHORES<posix_option_semaphores>`, 200809L, :kconfig:option:`CONFIG_POSIX_SEMAPHORES`
    :ref:`_POSIX_SPIN_LOCKS<posix_option_spin_locks>`, 200809L, :kconfig:option:`CONFIG_POSIX_SPIN_LOCKS`
    :ref:`_POSIX_THREAD_SAFE_FUNCTIONS<posix_option_thread_safe_functions>`, 200809L, :kconfig:option:`CONFIG_POSIX_C_LANG_SUPPORT_R` or :kconfig:option:`CONFIG_POSIX_FILE_SYSTEM_R` or :kconfig:option:`CONFIG_POSIX_FILE_LOCKING` or :kconfig:option:`CONFIG_POSIX_SYSTEM_DATABASE_R`
    :ref:`_POSIX_THREADS<posix_option_threads>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREADS`
    :ref:`_POSIX_TIMEOUTS<posix_option_timeouts>`, 200809L, :kconfig:option:`CONFIG_POSIX_TIMERS`
    :ref:`_POSIX_TIMERS<posix_option_timers>`, 200809L, :kconfig:option:`CONFIG_POSIX_TIMERS`
    _POSIX2_C_BIND, 200809L,

.. The following should be valued greater than zero in Zephyr, in order to be strictly conformant
    with the POSIX specification.

.. csv-table:: POSIX System Interfaces (Unsupported)
   :header: Symbol, Support, Remarks
   :widths: 50, 10, 50

    _POSIX_JOB_CONTROL, -1, :ref:`†<posix_undefined_behaviour>`
    _POSIX_SAVED_IDS, -1, :ref:`†<posix_undefined_behaviour>`
    :ref:`_POSIX_SHELL<posix_option_shell>`, 200809L, :kconfig:option:`CONFIG_POSIX_SHELL_FUNC`

.. csv-table:: POSIX System Interfaces (Optional)
   :header: Symbol, Support, Remarks
   :widths: 50, 10, 50

    :ref:`_POSIX_ADVISORY_INFO<posix_option_advisory_info>`, 200809L, :kconfig:option:`CONFIG_POSIX_ADVISORY_INFO`
    :ref:`_POSIX_CPUTIME<posix_option_cputime>`, 200809L, :kconfig:option:`CONFIG_POSIX_CPUTIME`
    _POSIX_DEVICE_CONTROL, -1,
    :ref:`_POSIX_FSYNC<posix_option_fsync>`, 200809L, :kconfig:option:`CONFIG_POSIX_FSYNC`
    :ref:`_POSIX_IPV6<posix_option_ipv6>`, 200809L, :kconfig:option:`CONFIG_POSIX_IPV6`
    :ref:`_POSIX_MEMLOCK <posix_option_memlock>`, 200809L, :kconfig:option:`CONFIG_POSIX_MEMLOCK`
    :ref:`_POSIX_MEMLOCK_RANGE <posix_option_memlock_range>`, 200809L, :kconfig:option:`CONFIG_POSIX_MEMLOCK_RANGE`
    :ref:`_POSIX_MESSAGE_PASSING<posix_option_message_passing>`, 200809L, :kconfig:option:`CONFIG_POSIX_MESSAGE_PASSING`
    :ref:`_POSIX_MONOTONIC_CLOCK<posix_option_monotonic_clock>`, 200809L, :kconfig:option:`CONFIG_POSIX_MONOTONIC_CLOCK`
    :ref:`_POSIX_PRIORITIZED_IO <posix_option_prioritized_io>`, 200809L, :kconfig:option:`CONFIG_POSIX_PRIORITIZED_IO`
    :ref:`_POSIX_PRIORITY_SCHEDULING<posix_option_priority_scheduling>`, 200809L, :kconfig:option:`CONFIG_POSIX_PRIORITY_SCHEDULING`
    :ref:`_POSIX_RAW_SOCKETS<posix_option_raw_sockets>`, 200809L, :kconfig:option:`CONFIG_POSIX_RAW_SOCKETS`
    :ref:`_POSIX_SHARED_MEMORY_OBJECTS <posix_option_shared_memory_objects>`, 200809L, :kconfig:option:`CONFIG_POSIX_SHARED_MEMORY_OBJECTS`
    :ref:`_POSIX_SPAWN <posix_option_spawn>`, 200809L, :kconfig:option:`CONFIG_POSIX_SPAWN`
    :ref:`_POSIX_SPORADIC_SERVER <posix_option_sporadic_server>`, 200809L, :kconfig:option:`CONFIG_POSIX_SPORADIC_SERVER` :ref:`†<posix_undefined_behaviour>`
    :ref:`_POSIX_SYNCHRONIZED_IO <posix_option_synchronized_io>`, 200809L, :kconfig:option:`CONFIG_POSIX_SYNCHRONIZED_IO`
    :ref:`_POSIX_THREAD_ATTR_STACKADDR<posix_option_thread_attr_stackaddr>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_ATTR_STACKADDR`
    :ref:`_POSIX_THREAD_ATTR_STACKSIZE<posix_option_thread_attr_stacksize>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_ATTR_STACKSIZE`
    :ref:`_POSIX_THREAD_CPUTIME <posix_option_thread_cputime>`, 200809L, :kconfig:option:`CONFIG_POSIX_CPUTIME`
    :ref:`_POSIX_THREAD_PRIO_INHERIT <posix_option_thread_prio_inherit>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_PRIO_INHERIT`
    :ref:`_POSIX_THREAD_PRIO_PROTECT <posix_option_thread_prio_protect>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_PRIO_PROTECT`
    :ref:`_POSIX_THREAD_PRIORITY_SCHEDULING <posix_option_thread_priority_scheduling>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_PRIORITY_SCHEDULING`
    :ref:`_POSIX_THREAD_PROCESS_SHARED <posix_option_thread_process_shared>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_PROCESS_SHARED`
    _POSIX_THREAD_ROBUST_PRIO_INHERIT, -1,
    _POSIX_THREAD_ROBUST_PRIO_PROTECT, -1,
    :ref:`_POSIX_THREAD_SPORADIC_SERVER <posix_option_thread_sporadic_server>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_SPORADIC_SERVER` :ref:`†<posix_undefined_behaviour>`
    _POSIX_TYPED_MEMORY_OBJECTS, -1,
    _XOPEN_CRYPT, -1,
    :ref:`_XOPEN_REALTIME <posix_option_xopen_realtime>`, 700, :kconfig:option:`CONFIG_XSI_REALTIME`
    :ref:`_XOPEN_REALTIME_THREADS <posix_option_xopen_realtime_threads>`, 700, :kconfig:option:`CONFIG_XSI_REALTIME_THREADS`
    :ref:`_XOPEN_STREAMS<posix_option_xopen_streams>`, 700, :kconfig:option:`CONFIG_XSI_STREAMS`
    _XOPEN_UNIX, -1, :ref:`XSI Conformance <posix_xsi_conformance>`

.. note::
   In Issue 7, ``_POSIX_MONOTONIC_CLOCK`` was an optional option. Issue 8 promoted it to a
   mandatory option alongside the other 200809L baseline interfaces.

.. _posix_programming_environments:

Programming Environments
========================

A build is exactly one of the programming environments of ``<unistd.h>``, the one its data model
is. ``int`` is 32 bits on every Zephyr target; ``long``, pointers and ``off_t`` are 32 bits on
the 32-bit architectures and 64 bits on the 64-bit ones, since every supported C library types
``off_t`` as wide as ``long``. The large-offset environments are therefore never provided, and
``sysconf()`` reports the same values as the constants. ``confstr()`` names the environment in
``_CS_POSIX_V7_WIDTH_RESTRICTED_ENVS`` and reports the flag that selects it on x86 (``-m32``
or ``-m64``) in its ``_CFLAGS`` and ``_LDFLAGS`` strings; the other architectures need none.
The ``_POSIX_V6_*`` names of POSIX.1-2001 are obsolescent synonyms of the ``_POSIX_V7_*`` ones.

.. csv-table:: Programming Environments
   :header: Symbol, 32-bit targets, 64-bit targets
   :widths: 50, 25, 25

    _POSIX_V7_ILP32_OFF32, 1, -1
    _POSIX_V7_ILP32_OFFBIG, -1, -1
    _POSIX_V7_LP64_OFF64, -1, 1
    _POSIX_V7_LPBIG_OFFBIG, -1, -1


POSIX Shell and Utilities
=========================

The utilities are not part of Zephyr's POSIX support. A provider module with a complete,
conforming utility set selects the :ref:`Shell and Utilities option symbols <posix_options_posix2>`
and the option is then reported; none is claimed today.

.. csv-table:: POSIX Shell and Utilities
   :header: Symbol, Support, Remarks
   :widths: 50, 10, 50

    _POSIX2_VERSION, -1, :kconfig:option:`CONFIG_POSIX2_SHELL_UTILITIES` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_C_DEV, -1, :kconfig:option:`CONFIG_POSIX2_C_DEV` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_CHAR_TERM, -1, :kconfig:option:`CONFIG_POSIX2_CHAR_TERM` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_FORT_DEV, -1, :kconfig:option:`CONFIG_POSIX2_FORT_DEV` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_FORT_RUN, -1, :kconfig:option:`CONFIG_POSIX2_FORT_RUN` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_LOCALEDEF, -1, :kconfig:option:`CONFIG_POSIX2_LOCALEDEF` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_PBS, -1, :ref:`†<posix_undefined_behaviour>`
    _POSIX2_PBS_ACCOUNTING, -1, :ref:`†<posix_undefined_behaviour>`
    _POSIX2_PBS_LOCATE, -1, :ref:`†<posix_undefined_behaviour>`
    _POSIX2_PBS_MESSAGE, -1, :ref:`†<posix_undefined_behaviour>`
    _POSIX2_PBS_TRACK, -1, :ref:`†<posix_undefined_behaviour>`
    _POSIX2_SW_DEV, -1, :kconfig:option:`CONFIG_POSIX2_SW_DEV` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_UPE, -1, :kconfig:option:`CONFIG_POSIX2_UPE` :ref:`†<posix_undefined_behaviour>`
    _POSIX2_UNIX, -1, :ref:`†<posix_undefined_behaviour>`
    _POSIX2_UUCP, -1, :ref:`†<posix_undefined_behaviour>`

.. _posix_xsi_conformance:

XSI Conformance
###############

An XSI-conforming implementation provides every function the standard marks XSI and defines
``_XOPEN_UNIX`` and ``_XOPEN_VERSION``. Zephyr provides the X/Open units as individual
:ref:`option groups <posix_option_groups>` (``XSI_FILE_SYSTEM``, ``XSI_MULTI_PROCESS``,
``XSI_SIGNALS``, ``XSI_SINGLE_PROCESS``, ``XSI_STREAMS``, ``XSI_SYSTEM_LOGGING`` and the Issue 7
``XSI_THREADS_EXT``), each enabled on its own, and :kconfig:option:`CONFIG_XSI` builds the
X/Open extensions of the base option groups together with the four options below. The units
``XSI_C_LANG_SUPPORT``, ``XSI_DBM``, ``XSI_DEVICE_IO``, ``XSI_DEVICE_SPECIFIC``, ``XSI_FD_MGMT``,
``XSI_I18N``, ``XSI_IPC``, ``XSI_JOB_CONTROL``, ``XSI_JUMP``, ``XSI_MATH``,
``XSI_SYSTEM_DATABASE``, ``XSI_TIMERS``, ``XSI_USER_GROUPS`` and ``XSI_WIDE_CHAR`` are not
implemented, so ``_XOPEN_UNIX`` and ``_XOPEN_VERSION`` are not defined and ``sysconf()``
reports -1 for both. The X/Open option groups ``_XOPEN_REALTIME``, ``_XOPEN_REALTIME_THREADS``
and ``_XOPEN_STREAMS`` are claimed on their own, as the standard allows for any POSIX system,
when their Kconfig symbol and constituents are enabled.

X/Open System Interfaces
========================

.. csv-table:: X/Open System Interfaces
   :header: Symbol, Support, Remarks
   :widths: 50, 10, 50

    :ref:`_POSIX_FSYNC<posix_option_fsync>`, 200809L, :kconfig:option:`CONFIG_POSIX_FSYNC`
    :ref:`_POSIX_THREAD_ATTR_STACKADDR<posix_option_thread_attr_stackaddr>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_ATTR_STACKADDR`
    :ref:`_POSIX_THREAD_ATTR_STACKSIZE<posix_option_thread_attr_stacksize>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_ATTR_STACKSIZE`
    :ref:`_POSIX_THREAD_PROCESS_SHARED <posix_option_thread_process_shared>`, 200809L, :kconfig:option:`CONFIG_POSIX_THREAD_PROCESS_SHARED`

.. _posix_undefined_behaviour:

.. note::
   Some features may exhibit undefined behaviour as they fall beyond the scope of Zephyr's current
   design and capabilities. For example, multiple users, regular expressions, and a conformant
   shell are features that are uncommon in low-footprint embedded systems.
   Other symbols are marked with the † (obelus) if they appeared in an earlier POSIX edition
   (for example IEEE 1003.13) but were later removed from the specification.
   Such undefined behaviour is denoted with the † (obelus) symbol. For implementation details and
   known deviations, please see :ref:`Implementation Details <posix_details>`.

.. _posix_libc_provided:

.. note::
    Features listed in various POSIX Options or Option Groups may be provided in whole or in part
    by a conformant C library implementation. This includes (but is not limited to) POSIX
    Extensions to the ISO C Standard (`CX`_).

.. _CX: https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap01.html
