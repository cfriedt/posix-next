.. _posix_details:

Implementation Details
######################

In many ways, Zephyr provides support like any POSIX OS; API bindings are provided in the C
programming language, POSIX headers are available in the standard include path, when configured.

Unlike other multi-purpose POSIX operating systems

- Zephyr is not "a POSIX OS". The Zephyr kernel was not designed around the POSIX standard, and
  POSIX support is an opt-in feature
- Zephyr, libraries, and application code are compiled and linked together into one artifact,
  running by default like a single-process application, in a single (possibly virtual) address
  space
- Processes are opt-in: with :ref:`POSIX_MULTI_PROCESS <posix_option_group_multi_process>`, a
  process is a kernel thread group, additional process images are prelinked into the same
  artifact or loaded from the file system as ELF extensions, and :c:func:`fork` duplicates an
  address space where the hardware supports it (see :ref:`posix_multi_process_design`)
- Zephyr does not provide a POSIX shell, compiler, utilities, and is not self-hosting.

.. note::
   Unlike the Linux kernel or FreeBSD, Zephyr does not maintain a static table of system call
   numbers for each supported architecture, but instead generates system calls dynamically at
   build time. See :ref:`System Calls <syscalls>` for more information.

Design
======

As a library, Zephyr's POSIX API implementation makes an effort to be a thin abstraction layer
between the application, middleware, and the Zephyr kernel.

Some general design considerations:

- The POSIX interface and implementations should be part of Zephyr's POSIX library, and not
  elsewhere, unless required both by the POSIX API implementation and some other feature. An
  example where the implementation should remain part of the POSIX implementation is
  ``getopt()``. Examples where the implementation should be part of separate libraries are
  multithreading and networking.

- When the POSIX API and another Zephyr subsystem both rely on a feature, the implementation of
  that feature should be as a separate Zephyr library that can be used by both the POSIX API and
  the other library or subsystem. This reduces the likelihood of dependency cycles in code. When
  practical, that rule should expand to include macros. In the example below, ``libposix``
  depends on ``libzfoo`` for the implementation of some functionality "foo" in Zephyr. If
  ``libzfoo`` also depends on ``libposix``, then there is a dependency cycle. The cycle can be
  removed via mutual dependency, ``libcommon``.

.. graphviz::
   :caption: Dependency cycle between POSIX and another Zephyr library

   digraph {
       node [shape=rect, style=rounded];
       rankdir=LR;

       libposix [fillcolor="#d5e8d4"];
       libzfoo [fillcolor="#dae8fc"];

       libposix -> libzfoo;
       libzfoo -> libposix;
   }

.. graphviz::
   :caption: Mutual dependencies between POSIX and other Zephyr libraries

   digraph {
       node [shape=rect, style=rounded];
       rankdir=LR;

       libposix [fillcolor="#d5e8d4"];
       libzfoo [fillcolor="#dae8fc"];
       libcommon [fillcolor="#f8cecc"];

       libposix -> libzfoo;
       libposix -> libcommon;
       libzfoo -> libcommon;
   }

- POSIX API calls should be provided as regular callable C functions; if a Zephyr
  :ref:`System Call <syscalls>` is needed as part of the implementation, the declaration and the
  implementation of that system call should be hidden behind the POSIX API.

Organization and Source Layout of POSIX Options and Option Groups
=================================================================

IEEE Std 1003.1 defines POSIX
`Options <https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap02.html#tag_02_01_03>`_
and
`Subprofiling Option Groups <https://pubs.opengroup.org/onlinepubs/9699919799/xrat/V4_subprofiles.html>`_
separately. Zephyr maps each standard Option Group to a directory under ``lib/posix/``.

When an implementation supports an Option Group (or an Option), it is required to define a constant
to indicate support for that Option Group (or Option) for C source files. For example, if the
implementation supports the ``POSIX_TIMERS`` Option Group, it is required to define the macro
``_POSIX_TIMERS`` to a specific value. In most cases, the Option Group names and the associated Option
(and macro) names differ by only one character (the prefixing underscore).

However, some Options and Option Groups are intentionally not published as Subprofiling Option
Groups because they do not meet the criteria established by
`IEEE Std 1003.13 <https://standards.ieee.org/ieee/1003.13/3322/>`_. Namely, that Subprofiling Option
Groups must

- have a minimal footprint
  - to facilitate specialized, embedded, resource-constrained target devices, and
- independence
  - to decouple functionality from other Options and Subprofiling Option Groups.

See also :ref:`posix_aep` for how Zephyr maps PSE51/52/53 choices onto individual Kconfig options.

For example, the :ref:`XSI_REALTIME <posix_option_group_xsi_realtime>` Option Group and
the :ref:`_POSIX_MESSAGE_PASSING <posix_option_message_passing>` depend on other Options or Option
Groups (:ref:`POSIX_DEVICE_IO <posix_option_group_device_io>`,
:ref:`POSIX_REALTIME_SIGNALS <posix_option_group_realtime_signals>`, etc) and therefore are not
qualified to be standard Subprofiling Option Groups.

For simplicity and maintainability, Zephyr organizes such Options and Option Groups the same as
standard Subprofiling Option Groups (at the discretion of the maintainer), under
``lib/posix/``.

The general rule is that Option Groups will *always* have an associated Kconfig option and *some*
Options (but not all) have an associated Kconfig option in Zephyr. The latter is mostly for
maintainability.

.. _posix_xsi_units:

X/Open System Interfaces
========================

The X/Open System Interfaces are the functions the standard marks XSI. IEEE 1003.13 splits them
into units of functionality (``XSI_SIGNALS``, ``XSI_SYSTEM_LOGGING`` and so on) and names units,
never the whole, when a profile needs them: PSE54 requires ``XSI_SYSTEM_LOGGING`` and nothing
else from XSI, and no profile requires ``_XOPEN_UNIX``. Zephyr follows that split. Each unit is
an :ref:`option group <posix_option_groups>` under ``lib/posix/xsi_<unit>/`` with its own
Kconfig symbol, depending on what it uses and on no umbrella, and built with
``_XOPEN_SOURCE=700`` since what it implements is XSI by definition.

:kconfig:option:`CONFIG_XSI` is not a gate for the units. It builds the X/Open extensions inside
the base option groups, the behaviour the standard marks XSI within otherwise mandatory
interfaces, by compiling those libraries with ``_XOPEN_SOURCE=700``, and it implies the options
an XSI system must provide: ``_POSIX_FSYNC``, ``_POSIX_THREAD_ATTR_STACKADDR``,
``_POSIX_THREAD_ATTR_STACKSIZE`` and ``_POSIX_THREAD_PROCESS_SHARED``. It claims no
conformance: ``_XOPEN_UNIX`` and ``_XOPEN_VERSION`` belong to an implementation that provides
every unit, which Zephyr does not (see :ref:`XSI Conformance <posix_xsi_conformance>`), and
``sysconf()`` reports -1 for both. The X/Open option groups ``_XOPEN_REALTIME``,
``_XOPEN_REALTIME_THREADS`` and ``_XOPEN_STREAMS`` are bundles of POSIX options rather than
functions; they are reported from their own Kconfig symbols and constituents, independently of
``_XOPEN_UNIX``.

``XSI_THREADS_EXT`` is an Issue 7 legacy group: Issue 8 has no such unit, its guard size
attributes are part of :ref:`POSIX_THREADS_EXT <posix_option_group_posix_threads_ext>` and the
concurrency level functions were removed. The group is kept for applications written to Issue 7
and no profile lists it.

.. _posix_os_dependent_functions:

OS-dependent and OS-independent functions
=========================================

Not every POSIX function needs an operating system. The C library implements the
*OS-independent* ones: string and memory functions, character classification, ``qsort()``,
``strtol()``, the ``printf()`` family's formatting, ``getopt()``, ``regcomp()``, and so on.
They are pure library code, the same on every system, and each of Zephyr's C libraries (the
minimal libc, newlib, picolibc, or the host libc on ``native_sim``) ships its own.

The *OS-dependent* functions are the ones that touch kernel state: threads and scheduling,
mutexes and condition variables, clocks, timers and sleeps, signals, file descriptors, files and
directories, sockets, memory mappings, processes. On a self-hosted system the C library
implements these over the kernel's system calls. On Zephyr, posix-next implements them in
``lib/posix/<option_group>/`` over Zephyr system calls, one directory per
:ref:`Option Group <posix_option_groups>`, and the C library's headers declare them.

Which side provides a function is not fixed by the standard but by the toolchain. A C library
that ships its own implementation of an Option Group, a libc with its own pthreads for example,
declares it with :kconfig:option:`CONFIG_TC_PROVIDES_POSIX_THREADS` and the other
``CONFIG_TC_PROVIDES_<OPTION_GROUP>`` symbols, and posix-next then omits its own; the
remaining groups come from the module. This is also how the host libc is used unmodified by the
``linux_compat`` test configurations on ``native_sim``.

Overriding C library functions
------------------------------

A C library is a static archive, and the linker extracts an archive member only to satisfy a
symbol that is still undefined. A function defined in an object file of the application, or in
any library linked before ``libc.a``, is therefore already defined when the archive is searched,
and the library's own copy is never pulled in. No flag is needed: with gcc on Linux,

.. code-block:: c
   :caption: `mypthread.c`: a replacement for the libc's ``pthread_create()``

    #include <pthread.h>
    #include <stdio.h>

    int pthread_create(pthread_t *thread, const pthread_attr_t *attr,
                       void *(*start)(void *), void *arg)
    {
        /* create the thread with the clone() system call ... */
        printf("pthread_create() succeeded\n");
        return 0;
    }

.. code-block:: console

    $ gcc -o foo main.c mypthread.c -lc
    $ ./foo
    pthread_create() succeeded

The same rule applies in Zephyr: application and module objects are linked before the C
library, so a definition in them overrides the library's. posix-next relies on it for the
OS-dependent functions that a prebuilt libc also contains, ``sysconf()`` in full newlib for
instance. Three things to keep in mind:

#. The replacement is called by code *inside* the library too, with the library's own ABI. A
   prebuilt newlib calls ``sysconf(_SC_PAGESIZE)`` from ``malloc()`` with *its* value of the
   constant, so the replacement must agree with the headers the library was built against, not
   with a private numbering.
#. Only calls through the public symbol are redirected. Internal entry points keep their own
   names (newlib's reentrant ``_write_r()`` is not ``write()``), and a library built with
   internal aliases or link-time optimisation may bypass the public name entirely.
#. When the original must stay reachable, link with ``-Wl,--wrap=name`` instead: calls to
   ``name`` go to ``__wrap_name`` and the original is available as ``__real_name``. In Zephyr,
   ``zephyr_link_libraries(-Wl,--wrap=name)`` adds the flag.

.. _posix_non_portable_extensions:

Non-Portable Extensions
=======================

Beyond IEEE Std 1003.1, Zephyr provides a small set of extensions that programs written for
other Operating Systems, such as Linux or BSD, commonly rely on. Each follows the existing
convention, so that compatible programs build and behave as expected, and the ``linux_compat``
twister variants run the corresponding testsuites against the host libc to keep the two in
step. Extensions that share a header with standard interfaces are only visible when the
program asks for them, by defining ``_GNU_SOURCE`` (or ``_BSD_SOURCE``) before the first
include.

POSIX_NON_PORTABLE
------------------

:ref:`posix_option_group_non_portable` (:kconfig:option:`CONFIG_POSIX_NON_PORTABLE`) collects
the ``_np`` pthread functions that ``<pthread.h>`` declares under ``_GNU_SOURCE``. Like every
other pthread function they operate on the ``k_thread`` behind the ``pthread_t`` (see *Native
POSIX Thread Library* below), so they are available to unprivileged threads that hold
permission on the thread object.

- :c:func:`pthread_setname_np` and :c:func:`pthread_getname_np` read and write the kernel thread
  name (:kconfig:option:`CONFIG_THREAD_NAME`, selected by the option group).
- :c:func:`wait4` and :c:func:`wait3`, with :kconfig:option:`CONFIG_POSIX_MULTI_PROCESS`, are
  :c:func:`waitpid` with the child's resource usage. The kernel keeps one CPU time per thread,
  so ``ru_utime`` carries all of the child's (and its reaped children's) time and ``ru_stime``
  is zero; the other ``rusage`` fields are zero.
- :c:func:`pthread_tryjoin_np` and :c:func:`pthread_timedjoin_np` are the conventional
  non-blocking and absolute-deadline (``CLOCK_REALTIME``) forms of :c:func:`pthread_join`; a
  NULL deadline blocks indefinitely.
- :c:func:`pthread_setaffinity_np` and :c:func:`pthread_getaffinity_np` are thin wrappers over
  the kernel's per-thread CPU mask, ``k_thread_cpu_mask_set()`` and ``k_thread_cpu_mask_get()``,
  which exist with :kconfig:option:`CONFIG_SCHED_CPU_MASK`; the option group implies it wherever
  the scheduler backend supports it. ``cpu_set_t`` and the ``CPU_*`` macros come from
  ``<sched.h>`` or ``<pthread.h>`` under ``_GNU_SOURCE``, name CPUs by index up to
  ``CPU_SETSIZE``, and are mapped onto the kernel mask by index. The whole mask is replaced in
  one step, so a thread is never momentarily left without a CPU, and a runnable thread whose new
  mask excludes the CPU it is on is handed back to the scheduler and picked up by a permitted
  CPU; that includes the calling thread, which returns on a CPU named by the new set. CPUs that
  do not exist are ignored, but at least one existing CPU must remain (``EINVAL``). Without
  :kconfig:option:`CONFIG_SCHED_CPU_MASK` every thread runs on every CPU, so the getter reports
  the full set and the setter accepts only that set, returning ``ENOTSUP`` for anything
  narrower; with :kconfig:option:`CONFIG_SCHED_CPU_MASK_PIN_ONLY` a set may name only one CPU
  and a runnable thread cannot be moved, matching the kernel's rules for that variant.
- :c:func:`setmntent`, :c:func:`getmntent`, :c:func:`endmntent` and :c:func:`hasmntopt`
  (``<mntent.h>``, with :kconfig:option:`CONFIG_POSIX_FILE_SYSTEM`) enumerate the mounted file
  systems. There is no mount table file to parse: the path given to :c:func:`setmntent` is
  ignored and the stream it returns is a cursor on the kernel's list of mounts, read one entry
  per call through the ``zvfs_readmount()`` system call, which reports each mount point, the
  file system type by its conventional name (``vfat``, ``littlefs``, ``ext2``, ``tmpfs``) and
  whether it is read-only (``mnt_opts`` of ``ro`` or ``rw``). ``mnt_fsname`` repeats the type,
  as Linux reports for file systems without a backing device.
- :c:func:`sched_setaffinity` and :c:func:`sched_getaffinity` take the same sets and follow the
  same rules on the same kernel calls, for a thread named by ID: 0 is the calling thread, and a
  process ID names the process's initial thread, as a thread ID does on Linux. Without
  :kconfig:option:`CONFIG_SYS_PROCESS` only 0 names a thread (``ESRCH`` otherwise). Errors are
  reported through ``errno``.

Event file descriptors
----------------------

``<sys/eventfd.h>`` (:kconfig:option:`CONFIG_EVENTFD`) provides :c:func:`eventfd`,
:c:func:`eventfd_read`, :c:func:`eventfd_write`, ``eventfd_t``, ``EFD_NONBLOCK`` and
``EFD_SEMAPHORE`` with the conventional semantics: a 64-bit counter that :c:func:`write` adds
to and :c:func:`read` returns and resets, or decrements by one in semaphore mode, with
``EAGAIN`` in place of blocking when non-blocking. The descriptor is an ordinary ZVFS file
descriptor (:kconfig:option:`CONFIG_ZVFS_EVENTFD_MAX` bounds their number), so it also works with
:c:func:`poll`, :c:func:`select`, :c:func:`close`, and as a target of asynchronous I/O, where
it counts as a descriptor with a waitable readiness condition (see
:ref:`posix_option_asynchronous_io`).

Other compatible extensions
---------------------------

- ``SIGEV_THREAD_ID`` with the conventional ``sigev_notify_thread_id`` field in
  ``struct sigevent`` lets :c:func:`timer_create`, :c:func:`mq_notify` and the asynchronous I/O
  functions direct their notification signal at a specific thread. Zephyr's own headers declare
  it, and the patched picolibc and newlib ``struct sigevent`` carry the field as well.
- :c:func:`fnmatch` accepts the GNU flags ``FNM_LEADING_DIR``, ``FNM_CASEFOLD`` (alias
  ``FNM_IGNORECASE``) and ``FNM_EXTMATCH`` under ``_GNU_SOURCE``.
- ``MSG_NOSIGNAL`` is accepted by :c:func:`send` and friends with its conventional meaning.
- :c:func:`getenv_r` (``_BSD_SOURCE``) is the conventional reentrant form of :c:func:`getenv`,
  reading an environment variable into a caller-supplied buffer.
- ``struct dirent`` carries the ``d_type`` member and ``<dirent.h>`` the ``DT_*`` values every
  system that has them uses, so :c:func:`readdir` reports an entry's type (regular file,
  directory, symbolic link, FIFO) without a :c:func:`stat` per entry; a file system that does not
  record types reports ``DT_UNKNOWN``.

The ``posix`` Zephyr shell command (:kconfig:option:`CONFIG_POSIX_SHELL`) is tooling rather than
API: its ``env`` and ``uname`` subcommands expose the environment and :c:func:`uname` output
from the shell.

Native POSIX Thread Library (NPTL)
==================================

Zephyr's POSIX threading implementation follows the same threading model as the
`Native POSIX Thread Library (NPTL) <https://www.akkadia.org/drepper/nptl-design.pdf>`_
found in glibc on Linux: threading is strictly 1:1, with no user-space scheduler or M:N
multiplexing layer — each ``pthread_t`` *is* a ``k_thread``. The synchronization primitives
follow NPTL too: each ``pthread_mutex_t`` *is* a :c:struct:`sys_mutex` and each
``pthread_cond_t`` *is* a :c:struct:`sys_condvar`, futex-based objects in user memory shared
with the C11 ``mtx_t`` and ``cnd_t`` and with the C library's own locks, entering the kernel
only on contention (see below).

.. graphviz::
   :caption: 1:1 mapping between POSIX and Zephyr kernel objects

   digraph {
       rankdir=LR;
       node [shape=record, style=filled];

       subgraph cluster_posix {
           label="POSIX API";
           style=filled;
           color="#e8f5e9";
           fillcolor="#e8f5e9";
           pt  [label="pthread_t"        fillcolor="#c8e6c9"];
       }

       subgraph cluster_kernel {
           label="Zephyr Kernel";
           style=filled;
           color="#e3f2fd";
           fillcolor="#e3f2fd";
           kt  [label="k_thread"   fillcolor="#bbdefb"];
       }

       pt -> kt [label="1:1" style=bold];
   }

``pthread_t`` is an opaque integer handle whose value is derived from the address of the
underlying kernel object in a system-wide pool. The conversion is performed by ``to_k_thread()``
(and its inverse) defined in the internal header ``posix_internal.h``.

This 1:1 design means:

- No extra scheduling layer — every POSIX thread is a kernel thread (and vice versa)
- Kernel-level visibility — debuggers and trace tools see the same objects as the application.
- **Full userspace support** — thread operations bottom out in a Zephyr system call operating
  on a kernel object, and mutexes and condition variables live in user memory, so the POSIX
  threading API is available to both privileged and unprivileged (userspace) threads. As with
  everything userspace, it is important to keep in mind that user threads do not have
  permission on any kernel objects by default.
- **POSIX is optional** - POSIX is entirely optional in Zephyr. However, in order to use POSIX
  features, it is highly recommended to enable one of the
  :ref:`POSIX subprofiles <posix_aep>` such as ``CONFIG_POSIX_AEP_CHOICE_PSE51``.

Mutexes and condition variables
-------------------------------

``pthread_mutex_t`` is Zephyr's :c:struct:`sys_mutex` and ``pthread_cond_t`` is Zephyr's
:c:struct:`sys_condvar`: futex-based objects in user memory (backed by ``k_futex``), so that the
uncontended lock and unlock fast paths complete with a single atomic operation and no system
call, entering the kernel only to block (``k_futex_wait()``) or to wake a waiter
(``k_futex_wake()``). The same objects implement the C11 ``mtx_t`` and ``cnd_t`` and the C
library's own locks, so the mutex attribute layer of POSIX is the only thing the POSIX module
adds: the type and protocol of a ``pthread_mutexattr_t`` become the options the object is
initialized with, and ``PTHREAD_MUTEX_INITIALIZER`` is a ``sys_mutex`` of type ``K_MUTEX_NORMAL``.

The mutex word follows the classic three-state scheme (unlocked, locked, locked with possible
waiters); the condition variable pairs a sequence word with the count of blocked waiters that
the kernel maintains in every ``k_futex``, so that a signal or broadcast with no waiter costs
no system call at all, a signal wakes exactly one blocked waiter, and a woken waiter never
touches the object again, which makes destroying a condition variable right after a broadcast
safe. ``PTHREAD_MUTEX_ERRORCHECK`` and ``PTHREAD_MUTEX_RECURSIVE`` mutexes record their owner
in user memory. A ``PTHREAD_PRIO_INHERIT`` mutex is backed by a kernel mutex that the kernel
associates with the address of the user object, never with its contents: every operation on it
is a system call, ownership is enforced by the kernel, and the owner inherits the priority of
the highest-priority waiter (:kconfig:option:`CONFIG_SYS_MUTEX_PRIO_INHERIT`, selected by
:kconfig:option:`CONFIG_POSIX_THREAD_PRIO_INHERIT`). Because the futex system calls are
building blocks rather than POSIX interfaces, they are not cancellation points:
``pthread_cond_wait()`` tests for a pending cancellation while the mutex is still held, as
POSIX requires, and ``pthread_mutex_lock()`` never acts on one. With
:kconfig:option:`CONFIG_THREAD_CANCEL_TLS` that test reads a copy of the pending flag in
thread-local storage and only enters the kernel when a cancellation is actually pending.
A thread created with :c:func:`pthread_create` starts with cancellation enabled whatever its
creator's signal mask: a kernel thread masks every signal, the cancellation signal included,
and a thread it creates would otherwise never act on :c:func:`pthread_cancel`.

A futex word is usable by every thread that can write its memory, so the trust boundary of a
mutex or condition variable is the memory domain (a process, or explicitly shared memory for
``PTHREAD_PROCESS_SHARED`` objects) rather than per-thread kernel object permissions. The kernel
itself remains protected in either case, since the futex system calls validate the caller's
access to the futex word. The mechanism needs no MMU or MPU, only atomic operations; on
platforms that fall back to ``CONFIG_ATOMIC_OPERATIONS_C`` every user-mode atomic operation is
itself a system call, so the uncontended path is not free there.

.. _posix_process_shared_synchronization:

Process-shared synchronization
------------------------------

:ref:`_POSIX_THREAD_PROCESS_SHARED <posix_option_thread_process_shared>`
(:kconfig:option:`CONFIG_POSIX_THREAD_PROCESS_SHARED`, implied by :kconfig:option:`CONFIG_XSI`)
needs no mechanism of its own. Every synchronization object is a word, or a few, in the memory
of the caller: a mutex or condition variable is a futex the kernel identifies by its address, a
semaphore is a ``sys_sem`` of the same kind, and barriers, read-write locks and spin locks are
built from them. Two processes that map the same memory at the same address, as they do with a
shared memory object (``shm_open()`` maps the object's own pages in place), therefore share the
object by sharing its memory; the ``pshared`` attribute is recorded and reported, and
:c:func:`sem_init` accepts a non-zero ``pshared``, but neither changes what the object does. A
priority-inheritance mutex is backed by a kernel mutex that the kernel finds by the same address,
so it is shared in the same way.

The address is the identity: a mapping of the same object at another address is a different
object to the kernel, and two unrelated objects at the same address in two address spaces, as
after a copy of the address space (:kconfig:option:`CONFIG_PROCESS_VM`), are the same object to
it. Objects meant to be shared belong in memory both processes map at one address, and a
private object copied along with a forked address space keeps sharing its kernel mutex with the
parent's copy for as long as both use it :ref:`†<posix_undefined_behaviour>`.

.. _posix_thread_specific_data:

Thread-specific data
--------------------

A ``pthread_key_t`` is a kernel thread-specific storage key, and a value is a kernel association
between the key and the thread, kept on the key's list and on the thread's list under one lock.
:c:func:`pthread_key_delete` drops every value still associated with the key, in any thread,
without calling the destructor, and the key is free for reuse at once. A thread that exits pops
its remaining values and calls the destructor of each non-``NULL`` one; a destructor may store a
value again, so the passes continue, each visiting the values stored when it started, for at
most :kconfig:option:`CONFIG_THREAD_SPECIFIC_STORAGE_DESTRUCTOR_ITERATIONS` passes, which
``PTHREAD_DESTRUCTOR_ITERATIONS`` reports; the values left after that are dropped. Cleanup handlers run before the destructors, and both run in the exiting thread's
own context and privilege level.

.. _posix_scheduling_priorities:

Scheduling Priorities
=====================

POSIX and Zephyr order their scheduling priorities in opposite directions. POSIX priorities
are non-negative and numerically *larger is more urgent*: each policy advertises its range
through :c:func:`sched_get_priority_min` and :c:func:`sched_get_priority_max`. Zephyr's
native priorities are numerically *smaller is more urgent*: cooperative threads occupy the
negative values and preemptible threads the non-negative ones.

.. graphviz::
   :caption: Zephyr's native priority axis. POSIX priorities map onto it reversed, so the
             POSIX maximum for a policy corresponds to the most negative (leftmost) Zephyr
             value in that policy's band.

   digraph zephyr_priority_axis {
       rankdir=LR;
       node [shape=box, style=rounded, fontname="sans-serif", fontsize=10];
       edge [fontname="sans-serif", fontsize=9, arrowsize=0.6];

       urgent [label="most urgent\n(POSIX max)", shape=plaintext];
       relaxed [label="least urgent\n(POSIX min)", shape=plaintext];

       subgraph cluster_coop {
           label="cooperative (SCHED_FIFO)";
           fontname="sans-serif";
           fontsize=10;
           style=dashed;
           cm [label="-CONFIG_NUM_COOP_PRIORITIES"];
           cd [label="…", shape=plaintext];
           c1 [label="-1"];
       }

       subgraph cluster_preempt {
           label="preemptible (SCHED_RR, SCHED_OTHER)";
           fontname="sans-serif";
           fontsize=10;
           style=dashed;
           p0 [label="0"];
           pd [label="…", shape=plaintext];
           pn [label="CONFIG_NUM_PREEMPT_PRIORITIES - 1"];
       }

       urgent -> cm [dir=none];
       cm -> cd -> c1 [dir=none];
       c1 -> p0 [dir=none];
       p0 -> pd -> pn [dir=none];
       pn -> relaxed [dir=none];
   }

The POSIX layer converts exactly once, at its boundary: :c:func:`pthread_setschedparam`,
:c:func:`sched_setscheduler`, and friends map a POSIX priority into the Zephyr band for the
requested policy, and everything below the boundary works exclusively in Zephyr's native
space.

This is why prioritized I/O orders its ready queue with a *min*-heap even though POSIX
phrases the ordering as a maximum. ``aio_reqprio`` is a non-negative delta that can only
*lower* a request below its submitting thread - by itself it orders nothing, being relative
to the submitter - so the effective POSIX priority is the thread's priority *minus* the
delta, and selecting the next request would take the numeric *maximum* of those values.
Expressed in Zephyr's native space the same subtraction becomes
``k_thread_priority_get() + aio_reqprio`` - one Zephyr level per unit, moving *right* along
the axis above - and the most urgent request is now the numeric *minimum*. ``sys_aio`` keys
its ready heap on that native value paired with a wraparound-safe submission sequence
number, so equal-priority requests complete first-in-first-out, as prioritized I/O
requires.

.. _posix_sporadic_server:

Sporadic Server Scheduling
==========================

The Sporadic Server options (``_POSIX_SPORADIC_SERVER`` and ``_POSIX_THREAD_SPORADIC_SERVER``)
describe the ``SCHED_SPORADIC`` scheduling policy, under which a thread runs at a foreground
priority while it has execution budget remaining, is demoted to a background priority
(``sched_ss_low_priority``) when the budget is exhausted, and has its budget restored through a
queue of pending replenishment operations scheduled one replenishment period after each
activation.

With the Thread Sporadic Server option
(:kconfig:option:`CONFIG_POSIX_THREAD_SPORADIC_SERVER`), Zephyr accepts ``SCHED_SPORADIC`` and
validates the sporadic server scheduling parameters, but does not enforce execution-time
budgets: a thread scheduled under ``SCHED_SPORADIC`` executes as if scheduled under
``SCHED_RR`` at ``sched_priority``. With the process-level Sporadic Server option
(:kconfig:option:`CONFIG_POSIX_SPORADIC_SERVER`), the same symbols become available to the
process scheduling interfaces of
:ref:`_POSIX_PRIORITY_SCHEDULING <posix_option_priority_scheduling>`:
``sched_get_priority_min()`` and ``sched_get_priority_max()`` accept ``SCHED_SPORADIC``, while
the process-addressed scheduling functions (``sched_setparam()`` and ``sched_setscheduler()``)
remain stubs that fail, setting ``errno`` to ``ENOSYS``. These deviations are denoted with the
:ref:`† (obelus) <posix_undefined_behaviour>` wherever the options are listed.

The decision not to implement the sporadic server algorithm itself is deliberate:

**Known specification defects.**
   The replenishment algorithm as specified in IEEE Std 1003.1 contains well-documented defects.
   Under certain preemption and blocking patterns, a literal implementation of the specified
   rules produces premature replenishments, allowing a thread scheduled under ``SCHED_SPORADIC``
   to consume substantially more processor time than its nominal budget — up to the entire
   processor in the worst case — thereby defeating the temporal isolation the policy is intended
   to provide. See M. Stanovich, T. P. Baker, A. Wang, and M. González Harbour, *Defects of the
   POSIX Sporadic Server and How to Correct Them*, in Proceedings of the 16th IEEE Real-Time and
   Embedded Technology and Applications Symposium (RTAS), 2010. Corrected variants exist in the
   literature, but they deviate from the standardized algorithm; an implementation must choose
   between fidelity to the specification and correct budget enforcement.

**Cost imposed on the scheduler hot path.**
   Budget enforcement requires the kernel to maintain per-thread execution-time accounting,
   per-thread queues of pending replenishment operations (bounded by ``sched_ss_max_repl``,
   with merging logic when replenishments coalesce), and automatic priority switching on budget
   exhaustion and replenishment. Every context switch, preemption, and blocking operation
   touches this state. That bookkeeping conflicts with Zephyr's goals of small, deterministic,
   low-overhead kernel primitives and would tax all users of the scheduler, including those who
   do not use the policy.

**Limited adoption.**
   The algorithm is rarely implemented. Linux, FreeBSD, and most embedded and general-purpose
   operating systems omit ``SCHED_SPORADIC`` entirely; conforming applications must already
   handle its absence or partial support via the standard feature-test mechanisms.

**Mature alternatives.**
   Applications requiring bounded execution or temporal isolation are better served by
   mechanisms that are already available and better understood:

   - :kconfig:option:`CONFIG_SCHED_DEADLINE` provides earliest-deadline-first scheduling,
     the same family of algorithms adopted by Linux in preference to the sporadic server model.
   - :ref:`_POSIX_THREAD_CPUTIME <posix_option_thread_cputime>` (``CLOCK_THREAD_CPUTIME_ID``)
     permits per-thread execution-time measurement, and together with
     :ref:`_POSIX_TIMERS <posix_option_timers>` allows an application to implement
     budget-monitoring policies in user space, with policy decisions (demotion, throttling,
     logging) tailored to the application rather than fixed by the kernel.

.. _posix_multi_process_design:

Multi-Process Design
====================

This section documents the kernel and system-layer substrate that backs the
:c:func:`fork`, :c:func:`execve`, and ``posix_spawn`` families in the
``POSIX_MULTI_PROCESS`` and ``POSIX_SPAWN`` Option Groups.

Process model
-------------

A process is a **thread group**: its identity is its thread-group leader, so a
process handle (``k_pid_t``) is a thread handle. ``struct k_process`` is the
kernel-owned record of one thread group and hangs off the leader; it is not a
handle and, except when a caller-provided record crosses the user/kernel
boundary, not a kernel object. Foreign handles are resolved by identity-value
scans under a lock and never dereferenced, so a handle stays meaningful from
creation to reap - including after the leader thread has exited. A process that
exits with children still alive hands them to init, which reaps them when they
exit; a child already dead at that point is reaped on the spot. Init's own
direct children (static processes, the main user thread) stay zombies until
reaped, like any other child.

Numeric process, group, and session IDs are a *system-layer* concept, not a
kernel one: the kernel speaks only in handles, and ``lib/os`` maintains the
numbering tables behind :c:func:`sys_process_id` and friends. All allocation is
likewise confined to ``lib/os``: the kernel never allocates and never calls an
allocator, only initializing caller-provided or statically defined records.

.. graphviz::

   digraph process_layers {
       rankdir=LR;
       node [shape=box, fontname="Helvetica"];
       app [label="POSIX layer\nfork / execve / posix_spawn\n(numeric pid_t)"];
       sys [label="system layer (lib/os)\nsys_clone / sys_setsid\nnumbering, pools"];
       kern [label="kernel\nk_process_init / k_kill / k_waitpid\n(handles only, no allocation)"];
       app -> sys -> kern;
       app -> kern [label="handle APIs", style=dotted];
   }

Creation: sys_clone
-------------------

``sys_clone()`` is the creation primitive; :c:func:`fork`, ``posix_spawn``,
:c:func:`pthread_create`, and ``sys_thread_create()`` are library constructs
over it. With no flags it produces a fresh process from a
pooled record and a pool-drawn leader thread. ``SYS_CLONE_THREAD`` selects
the thread tier: the new thread joins the caller's thread group instead -
and without :kconfig:option:`CONFIG_PROCESS` it is simply a new thread, so
thread creation behaves identically in process-less builds.
``SYS_CLONE_PAUSED`` leaves the created thread stopped so a caller can apply
attributes (process group, signal mask, scheduling) before starting it.
``SYS_CLONE_VM_COPY`` selects the fork model. Beneath the system layer,
``k_clone()`` is the kernel primitive with the same two tiers over entirely
caller-provided memory - record, thread, and stack - allocating nothing.

.. graphviz::

   digraph clone {
       node [shape=box, fontname="Helvetica"];
       args [label="sys_clone(args)"];
       vm   [label="SYS_CLONE_VM_COPY?"; shape=diamond];
       fork [label="z_sys_clone_vm_copy\n(duplicate address space,\nkernel-assisted resume)"];
       thr  [label="SYS_CLONE_THREAD?"; shape=diamond];
       member[label="thread in the\ncalling process"];
       fresh[label="fresh leader\n(pool thread + entry)"];
       init [label="k_process_init\n(adopt leader, register)"];
       start[label="SYS_CLONE_PAUSED?\nstart or hand back stopped"; shape=diamond];
       args -> vm;
       vm -> fork [label="yes"];
       vm -> thr [label="no"];
       thr -> member [label="yes"];
       thr -> fresh [label="no"];
       member -> start;
       fresh -> init -> start;
       fork -> init;
   }

The fork model and its substrate
--------------------------------

The fork model duplicates the caller's writable memory into the child at
identical virtual addresses and resumes the child at the call site. Copied
memory at identical addresses is what makes the model sound where ``vfork``
was not: the child cannot disturb the parent's stack, and a plain
``setjmp``/``longjmp`` resumes the child because every address it restores is
valid in its own copy - no architecture context-copy code is required.

The substrate is experimental (:kconfig:option:`CONFIG_PROCESS_VM`, x86, aarch64 and
riscv64).
``process_vm_clone()`` builds the child's memory domain by mirroring the
parent's partitions, then repoints the writable ranges at fresh frames through
the architecture hook ``z_mem_domain_clone_remap()`` (no TLB shootdown, since
the child is not yet live on any CPU). The caller's thread stack is copied only
when its user stack pointer is in it: the leader of a forked process runs on
its parent's copied stack, and its own thread stack is just the privilege
stack of its system calls.

The copies are page frames taken from the kernel's free frame list, not kernel
heap: a process address space is sized by the memory it duplicates, and the
kernel heap is a small fixed pool shared with everything else. With
:kconfig:option:`CONFIG_COMMON_LIBC_MALLOC_GROW` the malloc arena is only the
first heap of a process: when it is full, :c:func:`malloc` maps a further
anonymous private region and adds it to the heap, so a fork copies the regions a
process has actually grown rather than the largest arena any program needs. The frames carry no kernel mapping. The clone
fills them through a transient kernel window, mapped once per copied range in
contiguous physical runs, then maps the child's ranges at the frames run by
run; the frames return to the free list when the child's clone context is
released. Because a domain's private copies diverge from the kernel's own
mapping of the same addresses, the kernel resolves the frames behind a kernel
address through its own page tables, never through the current domain's.

The child's resume is **kernel-assisted** (``ARCH_HAS_FORK_RESUME``, selected
by architectures providing a resume path):
the syscall entry captures the caller's complete register state - the
callee-saved registers are saved alongside the frame precisely because the C
convention would otherwise leave a forked child with no history to restore
them from - and the child's first run enters the common syscall exit path
from a staged copy of that frame with the return-value register zeroed. The
child's TLS is the parent's address: the clone already copied that region,
so captured TLS-variable addresses and register-relative accesses agree,
as fork demands. This is possible because ``CONFIG_PROCESS_VM`` excludes
:kconfig:option:`CONFIG_CURRENT_THREAD_USE_TLS`, leaving kernel mode with
no reason to dereference user TLS. fork() is therefore a user-mode
operation: a kernel-mode caller has no syscall frame to resume and receives
``ENOTSUP``; kernel-mode callers create processes with :c:func:`posix_spawn`
or ``sys_clone()``, which require no duplication of the caller.

.. note::
   **Confirmed working (x86-64, x86, aarch64 and riscv64):** fork() returns twice through
   the kernel resume, the child diverges on its own stack and data copies,
   and the parent - whose view is asserted unchanged - reaps it. On aarch64
   no dedicated resume path was needed at all: every aarch64 thread is born
   through the exception return path popping a synthetic ESF, so the forked
   child's birth context simply *is* the parent's captured syscall frame
   with the return-value register zeroed. On riscv64 the kernel cannot run on
   the process's page tables (S-mode cannot fetch from a user page), so a
   domain whose memory has diverged gets a kernel view of its own and its
   threads switch onto it at every trap; the resume stages the parent's frame
   at the top of the child's privilege stack and leaves through the common
   exception exit path.

Per-process permissions
-----------------------

With :kconfig:option:`CONFIG_PROCESS` and userspace, the process - not the
thread - is the kernel-object permission principal: threads sharing an address
space can already reach each other's memory, so per-thread object permissions
within a process add no isolation. Each object's permission bitmap is sized by
:kconfig:option:`CONFIG_MAX_PROCESS_BYTES` rather than
``CONFIG_MAX_THREAD_BYTES``, the principal index lives once in
``struct k_process``, and one sweep at reap replaces the per-thread-death walk.
Granting to any member thread grants the whole process, and a forking child
inherits the parent's grants.

Signals
-------

Signals are delivered either to a specific thread (:c:func:`pthread_kill`) or to
a process (:c:func:`kill`, :c:func:`sigqueue`, and the ``k_kill_all()``
broadcast behind ``kill(-1, ...)``). A process-directed signal is delivered to
one member thread that has it unblocked, preferring the caller for a
self-signal. When every member has the signal masked it pends at **process
scope** and is claimed by whichever member first unblocks or waits for it -
strict POSIX semantics for fully-masked processes. Kernel-resolved process
delivery bypasses the per-thread-object permission check, since :c:func:`kill`
authorization is process-level.

A stop signal - ``SIGSTOP``, or ``SIGTSTP``, ``SIGTTIN`` and ``SIGTTOU`` at
their default action - stops the whole process from the sender: every member
halts where it is, whether it runs in user space or waits in a call, and the
parent sees the stop through :c:func:`waitpid` with ``WUNTRACED``. ``SIGCONT``
resumes the members, and a waiting call carries on without failing with
``EINTR``: a sleep or timeout that ended while the process was stopped
returns at once. A stop signal that every member blocks pends at process
scope and stops the process when a member unblocks it, unless ``SIGCONT`` was
generated meanwhile: that stop is void.

Signal dispositions are likewise a property of the process: installed by any
member thread, in force for every member, and purged when the process is
reaped. ``sys_clone()`` duplicates the parent's dispositions into a new
process - every disposition for the fork tier, only ignored dispositions for a
fresh image (fork+exec semantics) - and :c:func:`execve` reverts handled
dispositions to default in place.

Exec
----

An exec *path* resolves in two tiers. First, prelinked images: a lookup
through ``posix_spawn_image_lookup()`` (a weak function applications and test
suites override). Second, with :kconfig:option:`CONFIG_POSIX_EXEC_LLEXT`,
real executable loading: the path is loaded from the filesystem as a linkable
loadable extension (llext), and its exported ``main()`` runs as the new
process image - the image ABI is ``int main(int argc, char **argv, char
**envp)``, and the return value becomes the process's exit status.

A file whose first two bytes are ``#!`` is an interpreter script. The rest of its first
line names the interpreter, an absolute path resolved through the same two tiers, and after
it one optional argument; the interpreter runs with a vector of itself, that argument, the
script's path and the script's own arguments after ``argv[0]``, as Linux builds it, and the
line is read up to 128 bytes. An interpreter that is itself a script is not followed. A file
that is neither an image nor a script fails with ``ENOEXEC``, which a shell takes as its cue to
run the file as a script itself; a script whose interpreter is missing fails with ``ENOENT``.
A file some descriptor has open for writing is not run (``ETXTBSY``), and an image's file is
neither opened for writing nor truncated while a process runs it
(:kconfig:option:`CONFIG_ZVFS_TEXT_BUSY`), as on Linux; the shared objects a process has open
are not held.

An image process has C library state of its own in the process state area
(:kconfig:option:`CONFIG_SYS_PROCESS_STATE_AREA`): its heap, its environment
store, and the buffering of its standard streams. The ``FILE`` objects behind
``stdin``, ``stdout`` and ``stderr`` are the image's, shared by every process,
and operate unbuffered on the process's own descriptors 0 to 2; a process
that calls :c:func:`setvbuf` on one gets a buffered stream of its own over
the descriptor, which the shared stream forwards to, so a command's full or
line buffering is its own, :c:func:`fflush` of ``NULL`` and :c:func:`exit`
flush it, and ``_exit()`` discards it. The error and end-of-file indicators
and the :c:func:`ungetc` slot of the shared objects remain image-wide.

Either way :c:func:`execve` replaces the image in place: it aborts every
other member thread with ``k_process_prune()`` and continues on the calling
thread, preserving the process's identity, parent, and group membership;
handled signal dispositions revert to default and ``FD_CLOEXEC`` descriptors
are closed. An extension image cannot unload itself - its caller executes
from the extension - so a table sized by
:kconfig:option:`CONFIG_POSIX_EXEC_LLEXT_MAX` records which extension backs
which exec'd process: a ``main()`` that returns unloads in place, an image
terminated by ``_exit()`` or a signal is unloaded by the ``wait()`` family
when the process is reaped, and a chain-exec'ing image is unloaded by its
successor past exec's point of no return. The new image then runs on the
calling thread, restarted in place. The argument
and environment vectors are staged at the top of the thread's own stack
(``sys_thread_stack_stage()``, bounded by
:kconfig:option:`CONFIG_POSIX_EXEC_ARG_BYTES` else ``E2BIG`` - the
``setup_arg_pages()`` analog), and ``sys_thread_restart()`` resets the
stack pointer just below them and enters the image
(``arch_stack_jump()``, the ``start_thread()`` analog) - same thread,
same stack, pid, signal mask, and priority all trivially preserved.
Memory protection composes per class: MMU platforms map kernel RAM
executable and PMP does not constrain machine-mode execution, so both
run images as-is; XIP MPU platforms map RAM execute-never, so under
``CONFIG_USERSPACE`` the image's llext partitions enter a per-image
memory domain that the exec'ing thread joins before the jump.
Remaining deviations: architectures without stack-jump support
(native_sim, whose threads run on host stacks) run the image on the
calling thread's live frames instead, and a child that is never
collected by ``wait()`` holds its extension-table slot until the slot
is swept on a later exec.

Known deviations
----------------

The following deviations from strict POSIX are documented for
``POSIX_MULTI_PROCESS`` and ``POSIX_SPAWN`` in the current implementation.
Each is expected to be retired as the corresponding substrate lands.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Interface
     - Deviation
   * - :c:func:`fork`
     - Requires :kconfig:option:`CONFIG_PROCESS_VM` and a kernel-assisted
       resume architecture (x86-64, x86, aarch64, riscv64); returns ``ENOTSUP``
       otherwise. ``CONFIG_PROCESS_VM`` excludes
       :kconfig:option:`CONFIG_CURRENT_THREAD_USE_TLS` (the current thread
       resolves through the per-CPU arch path instead), since kernel-mode
       reads of user TLS would alias the parent's physical memory through
       the shared kernel page tables.
   * - :c:func:`execve` family
     - A path names a prelinked image or, with
       :kconfig:option:`CONFIG_POSIX_EXEC_LLEXT`, a filesystem ELF
       extension; the new image runs on the calling thread restarted at
       the base of its own stack (on its live frames only where the
       architecture lacks stack-jump support, e.g. native_sim).
       ``execvp``, ``execlp`` and ``posix_spawnp`` search a bare name along
       ``PATH`` (:kconfig:option:`CONFIG_POSIX_DEFAULT_PATH` when it is
       unset, which is also what ``confstr(_CS_PATH)`` reports): every
       candidate is opened, and the first that is an executable regular file
       is used, so a same-named directory or an unreadable entry yields
       ``EACCES`` and nothing found ``ENOENT``. The search reads the
       environment through ``getenv()``; an application that modifies the
       environment concurrently synchronizes the two. Prelinked registry
       images are named by their full path and are not searched.
   * - Kernel-staged user memory in a fork child
     - The kernel stages user memory through the shared kernel page tables,
       which map the child's user addresses to the parent's frames. A fork
       child must therefore use scalar-only system calls (no pointer
       copy-outs) and cannot take user-mode signal-handler delivery (the
       trampoline frame is kernel-staged); an inherited ignored disposition
       is honored, since discard happens kernel-side. Lifted when copy-outs
       learn to resolve through the child's mappings.

.. _posix_implementation_signals:

Signal Implementation Details
=============================

The :ref:`POSIX_SIGNALS <posix_option_group_signals>` option group is implemented on top of the
kernel signal API (``k_sig_*``). Signals are delivered to a thread on its return from a system
call, so a thread that never enters the kernel does not run a signal handler
:ref:`†<posix_undefined_behaviour>`. A thread blocked in one of the calls POSIX lists as
interruptible is woken by a signal queued to it, and the call fails with ``EINTR`` (or returns
the count already transferred) when a signal that will be delivered - unblocked and not ignored -
is pending, including a signal the kernel claimed for delivery while the thread was asleep. The
interruptible calls are :c:func:`sleep`, :c:func:`nanosleep` and :c:func:`clock_nanosleep`;
reads and writes on pipes and FIFOs; :c:func:`accept`, :c:func:`connect` and the socket
receive calls; :c:func:`poll`, :c:func:`select` and :c:func:`pselect`; :c:func:`mq_send` and
:c:func:`mq_receive` with their timed forms; :c:func:`fcntl` with ``F_SETLKW``; :c:func:`wait`
and :c:func:`waitpid`; and :c:func:`sem_wait` and :c:func:`sem_timedwait`. A handler installed
with ``SA_RESTART`` restarts the call it interrupted instead (see :ref:`posix_signal_restart`);
the mechanism is described under
:ref:`posix_signal_interruptible_wait` below.

``abort()``, ``raise()``, and ``signal()`` are the three functions of the option group that ISO C
also requires, so they must work in a freestanding-plus-ISO-C environment where
:kconfig:option:`CONFIG_POSIX_SIGNALS` is not selected. They are implemented once, in the common
C library behind :kconfig:option:`CONFIG_COMMON_LIBC_SIGNAL`, and behave identically whichever
standard they are reached through: the calling thread is the same thread in ISO C, POSIX, and the
kernel. When the option group is linked, a weak reference picks up its delivery shim, so
``signal()`` makes the same kernel registration :c:func:`sigaction` makes and a disposition
installed through either is visible to the other. Without it, handlers take delivery directly.

Every C library numbers signals as the kernel does. Picolibc and Newlib ship Cygwin's layout, in
which ``SIGUSR1`` is 30 or 25; the ``<signal.h>`` Zephyr puts in front of theirs renumbers every
signal beyond the six of ISO C to the kernel's, so a signal number means the same thing to the C
library, the POSIX layer and the kernel, and no table translates between them. ``SIGEMT`` and
``SIGLOST``, which those libraries name and the kernel does not, are not signals on Zephyr; the
kernel leaves 16 unassigned and reserves 32 and 33 for thread cancellation.

Process support (:ref:`POSIX_MULTI_PROCESS <posix_option_group_multi_process>`, over the
kernel's :kconfig:option:`CONFIG_PROCESS` thread-group substrate - see
:ref:`posix_multi_process_design`) is optional, which shapes the implementation in several ways:

Signals are process-directed or thread-directed
   :c:func:`kill` and :c:func:`sigqueue` are process-directed and ``pthread_kill()`` is
   thread-directed. With process support, a positive ``pid`` names a process, ``0`` the caller's
   process group, a negative ``pid`` another process group, and ``-1`` every other process
   (excluding the reserved system processes and the caller's own); a process-directed signal is
   delivered to one member thread that has it unblocked, or pends at process scope until a member
   unblocks or waits for it. In a single-process configuration the process's own pid, ``0``, and
   ``-1`` all name the single (figurative) process, with the same process-directed delivery: the
   caller takes the signal when it has it unblocked, and it otherwise pends at system scope for
   the first thread that unblocks or waits for it.

Dispositions are per-process with process support
   With :kconfig:option:`CONFIG_PROCESS`, a signal action is a property of the process, as POSIX
   specifies: installed by any member thread, in force for every member, and outliving its
   installer. The process record carries one action per signal number, so a lookup at
   generation or delivery is an index, a fork copies the array, and nothing is purged at reap. A
   forked child inherits every disposition, a freshly created process image inherits only
   ignored dispositions (fork+exec semantics), and ``exec`` reverts handled dispositions to
   default. Without process support the action database is keyed by (signal, thread) and sized
   by :kconfig:option:`CONFIG_SIGNAL_ACTION_DB_SIZE`, so an action installed by one thread is
   not in force for another and dies with its installer.

The interrupted context lives in the kernel, not on the user stack
   A handler runs on the interrupted thread's own stack, or on its alternate signal stack, but
   the state needed to resume that thread is kept once per thread in the kernel: the return
   address, stack pointer and return value of the interrupted system call and the callee-saved
   registers, which a trampoline captures at redirection and ``k_sig_return()`` restores.
   Nothing is pushed onto the user stack beyond a return address, so a delivery costs no thread
   stack and the kernel never allocates for it. The ``ucontext_t`` a three-argument handler
   receives is built by the trampoline on the handler's own stack: ``uc_sigmask`` is the mask
   the interrupted context resumes with, which the handler may change (``SIGKILL`` and
   ``SIGSTOP`` stay unblocked), ``uc_stack`` is the alternate stack when the handler runs on
   one, and ``uc_mcontext`` is opaque, since the registers live in the kernel: a handler cannot
   modify the interrupted program counter.
   ``uc_link`` is unused, and there is no ``getcontext()``, ``setcontext()`` or ``swapcontext()``: a
   ``ucontext_t`` exists only as a handler's third argument, for the mask and the stack.

Handlers run in series, never nested
   Because that context is kept once per thread, a signal that becomes deliverable while a
   handler is in progress - including at the return of a system call the handler itself makes -
   stays pending until the handler returns through ``k_sig_return()``, and is delivered at the
   thread's next return from a system call; it does not interrupt a call the handler makes. POSIX lets a second, unblocked signal interrupt a
   running handler; here it waits for it :ref:`†<posix_undefined_behaviour>`. A handler that
   leaves by ``siglongjmp()`` ends its delivery the same way a return would (``k_sig_abandon()``
   releases the kept context and installs the saved mask), so the jump does not hold up later
   signals.

Handlers must not use the shared floating-point or vector registers
   Nothing saves or restores floating-point or vector state around a signal handler, so a
   handler that uses those registers corrupts the floating-point state of the code it
   interrupted :ref:`†<posix_undefined_behaviour>`. A handler confines itself to integer code,
   and that includes code the compiler generates: a ``memcpy()``, ``memset()`` or large structure
   assignment inside a handler may be vectorised onto those registers. Handler sources can be
   compiled with ``-mgeneral-regs-only`` (or the architecture's equivalent) to rule that out.

Kernel threads block all signals by default
   A kernel thread must opt in to signal delivery, with :c:func:`sigprocmask` or
   ``pthread_sigmask()``, before any signal can be delivered to it. User-mode threads start with
   no signals blocked, in line with the POSIX specification, and so does a user-mode process a
   kernel thread spawns without giving :c:func:`posix_spawn` a mask: the kernel's mask is not
   one an image can start with.

Alternate signal stacks belong to user threads
   :c:func:`sigaltstack` names the stack on which a user thread runs the handlers it installed with
   ``SA_ONSTACK`` (:kconfig:option:`CONFIG_SIGNAL_ALTSTACK`, on arm64, Cortex-M, riscv and x86);
   with fault delivery it is what lets a thread handle the overflow of its own stack. The stack
   cannot change while a handler runs on it (``EPERM``), must hold ``MINSIGSTKSZ`` bytes
   (``ENOMEM``), is copied by :c:func:`fork` and is dropped with the thread. A kernel thread takes
   its signals where it runs, so the call fails for it with ``ENOTSUP``. A handler whose frame
   cannot be written on the stack it is to run on, or a fault taken while a fault's handler is
   entered or runs, ends the process with ``SIGSEGV``, as on Linux.

A fault taken in user mode is a signal
   With :kconfig:option:`CONFIG_SIGNAL_FAULT` (arm64, Cortex-M, riscv and x86), a memory,
   instruction or arithmetic fault a user thread takes generates ``SIGSEGV``, ``SIGBUS``,
   ``SIGILL``, ``SIGFPE`` or ``SIGTRAP`` for that thread, with ``si_code`` and ``si_addr`` as Linux
   reports them. The thread resumes in a stub that touches no stack and enters the kernel, so a
   stack overflow reaches it too, and a handler the thread can take runs through the normal
   trampoline. When the signal is blocked, ignored or at its default action, or the fault happened
   inside a handler, the process ends with the signal and its parent sees it killed
   (``WIFSIGNALED``). Nothing of the faulting context is saved: a handler that returns ends the
   process the same way, and one that means to continue leaves by ``siglongjmp()``. A fault taken in
   kernel mode keeps the fatal error path, as does a fault in one of the kernel's reserved processes
   when no handler is installed. RISC-V has no arithmetic traps and never generates ``SIGFPE``. A
   reference to a page of a file mapping that lies wholly past the end of the file is a ``SIGBUS``
   with ``BUS_ADRERR``; :c:func:`ftruncate` moves that boundary for every mapping.

SIGKILL reaches a thread wherever it runs
   A ``SIGKILL`` marks the threads it reaches: a thread blocked in an interruptible call wakes, a
   handler's own call included, and each ends at its next return to user mode - from a system
   call, or from the interrupt that preempts a thread spinning in user space, which the sender
   raises on a multiprocessor. Directed at one member of a process, it ends the whole process,
   which its parent sees killed by ``SIGKILL``. No user code runs on the way out, so a corrupt
   stack does not stop it. A kernel thread outside a process has no user context to leave by,
   and the sender aborts it; one in a process ends at its next system call. A thread blocked in
   a wait that signals do not interrupt, such as :c:func:`pthread_mutex_lock`, ends once that
   wait ends.

A signal queued to a thread dies with that thread
   A thread-directed signal that its target never claims - it was blocked, or the thread exited
   first - is dropped when the thread object is next set up, so a pooled thread object handed to a
   new thread (a forked child's leader, a pool thread) never starts with its predecessor's
   signals. Process-directed signals pending at process scope go with the process record at
   reap.

.. _posix_signal_interruptible_wait:

Interruptible waits
-------------------

A blocking wait that signals may interrupt opts in at its wait site, so that the kernel's own
waits - a driver taking a semaphore inside a system call, say - are never cut short. The waiter
marks its thread (``z_sig_pend_begin()``), checks once more that no deliverable signal is
pending, and pends as it always did: on a condition variable, a semaphore, a message queue, a
poll or a sleep. When ``z_sig_queue_common()`` queues a signal that the target thread does not
block, it looks at that thread under the scheduler lock: a marked thread pended on a wait queue
is unpended with a return value of ``-EINTR``, a sleeping thread is woken as :c:func:`k_wakeup`
would, and a marked thread that has not pended yet is flagged so that its pend returns
``-EINTR`` at once instead of sleeping - the window between the waiter's check and its pend is
closed inside the scheduler rather than with a persistent poll signal. Waking, the waiter clears
the mark (``z_sig_pend_end()``) and reports an interruption when a deliverable signal is pending
or when the count of claimed signals moved while it slept - on several architectures the return
path claims a pending signal for delivery before the waiter gets to look. The caller turns that
report into ``EINTR``; a wake by a signal that is blocked or ignored is treated as spurious and
the wait resumes.

:c:func:`pselect` waits under the mask it is given: the thread's own mask is set aside for the
wait and comes back when the call returns, or, when a signal the wait let through is delivered at
that return, when its handler returns - the handler runs under the wait's mask, and the caller
never sees that mask (``z_sig_mask_swap()``). A kernel thread, whose handler runs inside the
call, puts the wait's mask back before it waits on.

Pipes keep the earlier form of the same idea, a poll signal registered in the thread's signal
context that ``z_sig_queue_common()`` raises, because their data flow is built on poll signals.

Pipes use the same poll signals for their data flow. A side's signal is raised and reset under
the pipe lock together with the ring buffer, so a blocked reader or writer waits on a state that
cannot go stale: the earlier condition-variable wait could lose a wake-up, because the other
side's broadcast was not ordered against the waiter's descriptor lock, and a reader on a second
CPU could sleep forever with data in the pipe. The combination is what lets a process blocked in
a pipe read be killed: its ``SIGKILL`` wakes the wait, the read returns to the system call exit
where the kill is delivered, and the parent's :c:func:`waitpid` completes.

.. _posix_signal_restart:

Restarted calls
---------------

A call that a signal interrupts does not fail with ``EINTR`` when the signal's handler was
installed with ``SA_RESTART``: once the handler returns, the call goes on, and a call with a
timeout keeps the deadline it started with however often it is interrupted. :c:func:`signal`
installs its handlers with ``SA_RESTART``. A call interrupted by a signal that runs no handler -
one another thread took, or one that stopped the process - goes on as well, whatever the handler
flags.

.. csv-table:: Calls after a handler installed with SA_RESTART
   :header: Calls, After the handler, Kconfig option
   :widths: 50, 25, 25

   "reads and writes on pipes, FIFOs and eventfd; :c:func:`mq_send`, :c:func:`mq_receive` and their timed forms; :c:func:`wait`, :c:func:`waitpid`; :c:func:`sem_wait`; socket calls without a receive timeout", restart,
   ":c:func:`nanosleep`, :c:func:`clock_nanosleep`", restart, :kconfig:option:`CONFIG_SYS_CLOCK_NANOSLEEP_RESTART`
   ":c:func:`sigtimedwait`, :c:func:`sigwaitinfo`", restart, :kconfig:option:`CONFIG_SIGNAL_TIMEDWAIT_RESTART`
   ":c:func:`connect`", wait on for the connection, :kconfig:option:`CONFIG_NET_SOCKETS_CONNECT_RESTART`
   ":c:func:`fcntl` with ``F_SETLKW``", restart, :kconfig:option:`CONFIG_ZVFS_SETLKW_RESTART`
   ":c:func:`sem_timedwait`", restart, :kconfig:option:`CONFIG_SYS_SEM_TAKE_RESTART`
   ":c:func:`select`, :c:func:`pselect`", restart, :kconfig:option:`CONFIG_ZVFS_SELECT_RESTART`
   ":c:func:`poll`", restart, :kconfig:option:`CONFIG_ZVFS_POLL_RESTART`
   "socket calls with a receive timeout (``SO_RCVTIMEO``)", restart, :kconfig:option:`CONFIG_NET_SOCKETS_TIMEOUT_RESTART`
   ":c:func:`pause`, :c:func:`sigsuspend`", fail with ``EINTR``,
   ":c:func:`sleep`", return the seconds left,
   ":c:func:`sigwait`, :c:func:`pthread_mutex_lock`, :c:func:`pthread_cond_wait`", never fail with ``EINTR``,

Each option is enabled by default, as POSIX specifies. A configuration that wants the behaviour of
other systems may disable one, and the call then fails with ``EINTR`` after any handler:

- :c:func:`nanosleep`, :c:func:`clock_nanosleep`, :c:func:`sigtimedwait` and
  :c:func:`sigwaitinfo` follow common practice; the rationale (B.2.3.1) permits ``EINTR`` for the
  latter two;
- :c:func:`connect` behaves as its page describes: the connection is established asynchronously,
  and a later :c:func:`connect` reports its outcome;
- :c:func:`fcntl` with ``F_SETLKW`` behaves as its page describes;
- :c:func:`sem_timedwait` may fail with ``EINTR``, its page says, and does on Linux;
- whether :c:func:`select` and :c:func:`pselect` restart is implementation-defined;
- :c:func:`poll` and socket calls with a receive timeout must restart, so a configuration with
  :kconfig:option:`CONFIG_ZVFS_POLL_RESTART` or :kconfig:option:`CONFIG_NET_SOCKETS_TIMEOUT_RESTART`
  disabled deviates :ref:`†<posix_undefined_behaviour>`.

The Linux kernel compatibility layer disables every option but the ones of :c:func:`connect` and
``F_SETLKW``, the only two of these calls Linux restarts.

A user thread restarts the call by making it again: the handler returns to the instruction that
made the system call, with the arguments it was made with, and the kernel gives the call the
deadline it started with. A kernel thread runs the handler inside the call, which then waits again.

Elastipool: Elastic Object Pools
=================================

Every 1:1 mapping requires a pool of kernel objects from which to allocate. Zephyr uses
**elastipool** (``<zephyr/sys/elastipool.h>``) — an elastic object pool that bridges the gap
between guaranteed static allocation and on-demand dynamic growth.

An elastipool instance is parameterized by two values:

- **min** — the number of objects pre-allocated in a static array at compile time (guaranteed to
  be available, zero-latency allocation via bitmap).
- **max** — the upper bound on total objects. When ``max > min``, up to ``max − min`` additional
  objects may be allocated from the heap (or other desired memory pool) at runtime.

It is useful on larger systems (e.g., those with an MMU) where the exact number of required
objects is not known at compile time.

The relationship between ``min`` and ``max`` selects one of three operational modes:

Static-only pools (``min == max``)
----------------------------------

When ``min`` equals ``max``, the pool uses only statically allocated objects. No heap is required.
Allocation and deallocation are O(1) bitmap operations.

.. graphviz::
   :caption: Static-only pool (min == max)

   digraph {
       rankdir=LR;
       node [shape=record, style=filled];

       subgraph cluster_pool {
           label="Static Pool (min == max)";
           style=filled;
           color="#fff3e0";
           fillcolor="#fff3e0";
           bmp [label="Bitmap" fillcolor="#ffe0b2"];
           obj [label="{obj[0]|obj[1]|...|obj[min−1]}" fillcolor="#ffcc80"];
           bmp -> obj [label="index"];
       }
   }

This is the most deterministic mode. It is appropriate for safety-critical or memory-constrained
systems where heap allocation is undesirable or unavailable.

Dynamic-only pools (``min == 0``)
---------------------------------

When ``min`` is zero, all objects are allocated from the heap. A hash map tracks outstanding
allocations so that ``free`` and ``check`` operations can validate pointers.

.. graphviz::
   :caption: Dynamic-only pool (min == 0)

   digraph {
       rankdir=LR;
       node [shape=record, style=filled];

       subgraph cluster_pool {
           label="Dynamic Pool (min == 0)";
           style=filled;
           color="#e8eaf6";
           fillcolor="#e8eaf6";
           heap [label="Heap\n(aligned_alloc)" fillcolor="#c5cae9"];
           map  [label="Hash Map\n(pointer tracking)" fillcolor="#c5cae9"];
           heap -> map [label="register"];
       }
   }

This mode requires ``CONFIG_SYS_HASH_MAP`` and ``CONFIG_SYS_HASH_FUNC32``.

Hybrid pools (``0 < min < max``)
--------------------------------

When both ``min`` and ``max`` are non-zero and ``max > min``, the pool operates in hybrid
("elastic") mode. Allocation first attempts the static bitmap; only when the static slab is
exhausted does it fall through to the heap.

.. graphviz::
   :caption: Hybrid (elastic) pool (0 < min < max)

   digraph {
       rankdir=TB;
       node [shape=record, style=filled];

       alloc [label="sys_elastipool_alloc()" shape=ellipse fillcolor="#e0f7fa"];

       subgraph cluster_static {
           label="Static Slab";
           style=filled;
           color="#e8f5e9";
           fillcolor="#e8f5e9";
           bmp [label="Bitmap" fillcolor="#c8e6c9"];
           slab [label="{obj[0]|...|obj[min−1]}" fillcolor="#a5d6a7"];
       }

       subgraph cluster_dynamic {
           label="Dynamic Allocation";
           style=filled;
           color="#fce4ec";
           fillcolor="#fce4ec";
           heap [label="Heap" fillcolor="#f8bbd0"];
           map  [label="Hash Map" fillcolor="#f8bbd0"];
       }

       alloc -> bmp;
       bmp -> slab [label="index"];
       alloc -> heap [style=dashed];
       heap -> map [label="register" style=dashed];
   }

This mode gives the best of both worlds: guaranteed availability of the first ``min`` objects with
the ability to allocate up to ``max``.

In the threading subsystem, the pools are instantiated in ``zephyr/lib/os/thread.c``:

.. code-block:: c

   K_THREAD_ARRAY_DEFINE(sys_thread_pool, SYS_THREAD_THREAD_MIN);
   SYS_ELASTIPOOL_DEFINE_ADVANCED(thread_pool,
       sizeof(struct k_thread), __alignof(struct k_thread),
       SYS_THREAD_THREAD_MIN, CONFIG_SYS_THREAD_THREAD_MAX,
       thread_pool_heap_alloc, sys_thread_pool, static);

.. _posix_semaphores_design:

Semaphores
==========

A ``sem_t`` is a ``sys_sem``: a counting semaphore in the memory of the caller, usable from user
mode and shared between processes by sharing its memory (see
:ref:`posix_process_shared_synchronization`). :c:func:`sem_post` fails with ``EOVERFLOW`` when
the count is already at ``SEM_VALUE_MAX`` (:kconfig:option:`CONFIG_POSIX_SEM_VALUE_MAX`); the
limit check and the increment are one atomic step on both the user-mode futex path and the
kernel path, so two concurrent posts cannot both take the last free slot. :c:func:`sem_wait` and
:c:func:`sem_timedwait` are cancellation points that test for cancellation only when they are
about to block. A signal the calling thread does not block ends their wait with ``EINTR``: the
take is interruptible (``sys_sem_take_interruptible()``, over a futex wait signals interrupt in
user mode), and after a handler installed with ``SA_RESTART`` it goes on: always for
:c:func:`sem_wait`, and for :c:func:`sem_timedwait`, to its original deadline, unless
:kconfig:option:`CONFIG_SYS_SEM_TAKE_RESTART` is disabled - Linux restarts the untimed futex
wait and fails the timed one with ``EINTR``, which the Linux compatibility layer mirrors.

Named semaphores are elastipool objects (:kconfig:option:`CONFIG_POSIX_SEM_NSEMS_MAX`) on a list
keyed by name, each holding a ``sys_sem``, a reference count and a ``linked`` flag.
:c:func:`sem_open` reads its ``mode`` and ``value`` arguments only when ``O_CREAT`` is set. An
existing name is returned with its reference count raised and the creation attributes ignored,
unless ``O_EXCL`` is also set; ``value`` is validated only when a semaphore is created.
:c:func:`sem_close` accepts only a pointer returned by :c:func:`sem_open` and fails with
``EINVAL`` for anything else, such as an unnamed semaphore. :c:func:`sem_unlink` drops the
name's reference; the object returns to the pool when the last reference, from the name or from
an open, is gone.

.. _posix_barriers_design:

Barriers
========

A barrier is an elastipool object holding a mutex, a condition variable, the member count, the
number of arrivals in the current cycle, a cycle number and the number of threads inside
:c:func:`pthread_barrier_wait`. :c:func:`pthread_barrier_wait` records the cycle number on
entry, under the mutex, and counts its arrival. The last arrival advances the cycle, resets the
arrival count, wakes every waiter with one broadcast and returns
``PTHREAD_BARRIER_SERIAL_THREAD``; every other caller sleeps on the condition variable until the
cycle number has moved on, then returns 0. Because a waiter watches the cycle number rather than
the arrival count, a thread that returns and re-enters for the next cycle cannot stall the
threads still waking up from the previous one, so a barrier can be reused immediately, as POSIX
requires. :c:func:`pthread_barrier_destroy` fails with ``EBUSY`` while threads are blocked in the
current cycle. Otherwise it waits, under the mutex, until the threads released by the last trip
have left :c:func:`pthread_barrier_wait`, so the serial thread may destroy the barrier as soon
as its own wait returns, and then returns the object to the pool. The attribute object holds
only the ``pshared`` value.

.. _posix_rw_locks_design:

Reader-writer locks
===================

A reader-writer lock is an elastipool object holding an atomic reader count, a writer
semaphore, a writer gate semaphore and the owner of the write lock. Readers and writers alike
first take the writer semaphore, so a writer that is waiting keeps new readers out while it
holds it. A reader increments the reader count and, if it is the first reader, takes the writer
gate, then gives the writer semaphore back so other readers may follow. A writer keeps the
writer semaphore and then takes the writer gate, which the readers hold until the last of them
has left. The last reader decrements the count and gives the writer gate back; a new first
reader that arrives in between waits for the gate instead of assuming it is free, which closes
the window in which a writer could run beside a reader. The timed and try variants follow the
same path with a bounded or zero timeout on the writer semaphore. The attribute object holds
the ``pshared`` value.

A lock that still holds ``PTHREAD_RWLOCK_INITIALIZER`` is allocated and initialized by the first
lock call, under the pool lock, so threads racing on a statically initialized lock share one
object; :c:func:`pthread_rwlock_init` takes the same path.

.. _posix_networking_design:

Networking
==========

``<netinet/in.h>`` address tests
--------------------------------

The ``IN6_IS_ADDR_*()`` macros take a pointer to any 16-byte IPv6 address, a POSIX
``struct in6_addr`` of any alignment, and forward it to the Zephyr helpers behind
``ZSOCK_IN6_IS_ADDR_*()``, which read the bytes without alignment assumptions. The link-local and
site-local tests match the ``fe80::/10`` and ``fec0::/10`` prefixes of RFC 4291.
``IN6_IS_ADDR_V4COMPAT()`` is implemented in the header itself, as Zephyr has no notion of the
deprecated IPv4-compatible form (``::a.b.c.d`` other than ``::`` and ``::1``).

.. _posix_name_resolution:

Name resolution
---------------

:c:func:`getaddrinfo` is a translation layer over the kernel's resolver; the module adds the
databases POSIX puts in front of it. The service is a port number, taken as given; a service name
is ``EAI_SERVICE``, as one no database lists. An address literal, or a ``NULL`` host, is then
resolved in the caller without a system call, and ``AI_NUMERICHOST`` with a name is
``EAI_NONAME``. A name is looked up in ``/etc/hosts`` next, case-insensitively against the
canonical name and the aliases of every line, in the family the hints ask for. A name the hosts
database does not list goes to Zephyr's resolver (:kconfig:option:`CONFIG_DNS_RESOLVER`) through
its system call: one resolver, with the server list that DHCP and router advertisements maintain,
its cache and its source-port randomisation, shared by every process and by the kernel's own
clients. The result array is the caller's, from the C library heap, with at most
:kconfig:option:`CONFIG_DNS_RESOLVER_AI_MAX_ENTRIES` entries; :c:func:`freeaddrinfo` releases it.

Three changes to the resolver make that call safe from a user-mode process. The list that
``zsock_getaddrinfo()`` returns comes from the C library heap rather than the kernel's, whose lock
a user thread cannot take. The first query of a name is sent from the system work queue, as its
retransmits already were, so nothing of the resolver's runs on the caller's thread: no socket of
the resolver's is touched, renewed or permission-checked as the caller, whose descriptor table is
its own. The results collect on the privileged stack of the system call and are copied to the
caller's array in the calling thread, since the resolver's threads cannot assume the caller's
memory is mapped. A query cancelled before its first send is found by its name, so a lookup that
times out leaves nothing behind that could write into the caller's stack later.

The hosts database is read over a plain descriptor rather than through stdio: in a user-mode
build picolibc's ``fopen()`` allocates a kernel mutex object for the FILE that ``fclose()`` only
revokes, so each open would leak a kernel heap object until collection.

Distributed Kconfig
===================

A recurring problem in embedded systems is knowing *at compile time* how many of a given resource
the final application will need. Different subsystems, libraries, and tests each require some
number of mutexes, threads, stacks, etc.

Zephyr solves this with **distributed Kconfig variables**: each subsystem declares its own
``CONFIG_SYS_THREAD_<POOL>_MIN_ADD_<SUBSYSTEM>`` symbol that contributes to the total minimum
pool size. At build time, CMake sums all ``_MIN_ADD_*`` contributions together with the base
``CONFIG_SYS_THREAD_<POOL>_MIN`` value and emits a single ``SYS_THREAD_<POOL>_MIN`` compile
definition.

.. graphviz::
   :caption: Distributed Kconfig aggregation for SYS_THREAD_STACK_MIN

   digraph {
       rankdir=LR;
       node [shape=rect, style="filled,rounded"];

       app   [label="Application\nCONFIG_SYS_THREAD_STACK_MIN=2" fillcolor="#c8e6c9"];
       test  [label="Test suite\n_MIN_ADD_TEST=4"                 fillcolor="#bbdefb"];
       lib   [label="Library\n_MIN_ADD_MYLIB=1"                   fillcolor="#ffe0b2"];

       sum   [label="CMake\nΣ = 2 + 4 + 1 = 7" shape=ellipse     fillcolor="#f3e5f5"];
       def   [label="SYS_THREAD_STACK_MIN=7"                      fillcolor="#d1c4e9"];

       app  -> sum;
       test -> sum;
       lib  -> sum;
       sum  -> def;
   }

The aggregation is performed by this CMake loop in ``zephyr/lib/os/CMakeLists.txt``:

.. code-block:: cmake

   foreach(_pool STACK THREAD)
     import_kconfig(
       CONFIG_SYS_THREAD_${_pool}_MIN_ADD_
       ${DOTCONFIG}
       _sys_thread_${_pool}_min_add_keys
     )
     set(_min ${CONFIG_SYS_THREAD_${_pool}_MIN})
     foreach(_add ${_sys_thread_${_pool}_min_add_keys})
       math(EXPR _min "${_min} + ${${_add}}")
     endforeach()
     zephyr_compile_definitions(
       SYS_THREAD_${_pool}_MIN=${_min}
     )
   endforeach()

The result is a non-``CONFIG_`` prefixed compile definition (e.g., ``SYS_THREAD_STACK_MIN=7``)
that is used to size the static portion of the corresponding elastipool. The ``CONFIG_``-prefixed
``_MAX`` value (e.g., ``CONFIG_SYS_THREAD_STACK_MAX``) sets the upper bound.

This pattern has several advantages:

- **Decentralized** — each library or test declares exactly what it needs; no central manifest to
  maintain.
- **Additive** — contributions are summed, so adding a new subsystem cannot reduce the pool below
  what existing consumers require.
- **Extensible** — the same ``import_kconfig`` / sum / ``zephyr_compile_definitions`` pattern is
  already used for file descriptors (``ZVFS_OPEN_ADD_SIZE_*``) and is expected to expand to
  other bounded resources in the future.

To add a new contributor, create a Kconfig symbol in your subsystem:

.. code-block:: kconfig

   config SYS_THREAD_STACK_MIN_ADD_MYLIB
       int "Thread stacks required by mylib"
       default 3

Then set it in your ``prj.conf`` or ``testcase.yaml``:

.. code-block:: cfg

   CONFIG_SYS_THREAD_STACK_MIN_ADD_MYLIB=3

The build system automatically discovers all ``_MIN_ADD_*`` symbols and includes them in the sum.

.. _posix_clock_selection_design:

Clock selection
===============

:c:func:`clock_nanosleep` returns the error number and leaves ``errno`` alone, as POSIX
specifies for it alone among the sleeps: ``EINVAL`` for a flag other than ``TIMER_ABSTIME``, a
null or invalid request or an unknown clock, and ``EINTR`` when a signal ends the sleep. It
sleeps through :c:func:`sys_clock_nanosleep` like :c:func:`nanosleep`, which reports the same
conditions with ``-1`` and ``errno``. :c:func:`pthread_condattr_setclock` returns ``EINVAL``,
a positive error number, for a clock other than ``CLOCK_REALTIME`` and ``CLOCK_MONOTONIC``.

POSIX Timers
============

POSIX timers map ~1:1 onto kernel timers: ``timer_t`` handles are :c:struct:`k_timer` objects
allocated from the OS-managed system timer pool (:kconfig:option:`CONFIG_SYS_TIMER`), armed at
full tick resolution with the clock-based kernel timer APIs
(:kconfig:option:`CONFIG_TIMER_CLOCK`), and validated as kernel objects in user mode - a stale
or foreign ``timer_t`` faults instead of corrupting memory.

**Allocation.** Applications and libraries reserve guaranteed, statically-allocated timers by
defining int Kconfig symbols named ``CONFIG_SYS_TIMER_MIN_ADD_<NAME>``; the build system sums
them with :kconfig:option:`CONFIG_SYS_TIMER_MIN`. Up to
:kconfig:option:`CONFIG_SYS_TIMER_MAX` (default ``INT_MAX``) timers in total may be created,
the excess allocated dynamically without guarantees; setting the maximum equal to the
accumulated minimum prohibits dynamic allocation entirely. :c:func:`timer_create` reports pool
exhaustion as ``EAGAIN``.

**Expiry notification** is signal-based (never a callback in interrupt context, so it is
robust for user-mode callers) with POSIX one-pending semantics: at most one expiry signal per
timer is queued at a time, further expiries are accounted as overruns, and
:c:func:`timer_getoverrun` reads the count latched at the most recent delivery,
non-destructively, computed from the exact scheduled-expiry grid (expiries coalesced by
tickless wakeups are counted correctly). ``SIGEV_THREAD`` maps onto the kernel's
function-notification dispatch (see :c:member:`k_timer_notify.fn`): each expiry runs the
notification function in a fresh detached thread, as POSIX specifies, spawned by a single
kernel dispatcher woken through a reserved signal number just past ``SIGRTMAX`` that
applications can neither send, mask, nor wait on. ``sigev_notify_attributes`` are translated
at :c:func:`timer_create` time - stack size and priority are honored, the detach state is
always detached - and the caller may destroy the attribute object afterwards; no
per-timer allocation is made by the POSIX layer. :c:func:`timer_getoverrun` is valid
inside the notification function. ``SIGEV_THREAD_ID``, the extension Linux offers under
``_GNU_SOURCE``, is available there as well, with one difference: on Linux
``sigev_notify_thread_id`` carries a kernel thread ID (``gettid()``), whereas here it
carries a ``pthread_t`` value. A ``NULL`` ``evp`` behaves as POSIX specifies: ``SIGEV_SIGNAL`` with
``SIGALRM`` and the timer ID as the value.

**Clocks.** ``TIMER_ABSTIME`` deadlines are honored on both ``CLOCK_MONOTONIC`` and
``CLOCK_REALTIME``; with :kconfig:option:`CONFIG_TIMER_REALTIME` (selected by
:kconfig:option:`CONFIG_POSIX_TIMERS`), armed absolute ``CLOCK_REALTIME`` timers are
re-targeted when :c:func:`clock_settime` moves the wall clock - a forward jump past the
deadline fires the timer immediately, a backward jump defers it. Re-targeting applies to the
initial expiry only; afterwards a periodic timer's interval continues on the monotonic grid,
matching Linux.

**Reduced mode.** When signal-based expiry notification
(:kconfig:option:`CONFIG_TIMER_SIGNAL`) is unavailable, ``SIGEV_NONE`` timers remain fully
functional as time sources, while ``SIGEV_SIGNAL``, ``SIGEV_THREAD``, and
``SIGEV_THREAD_ID`` report ``ENOTSUP`` from :c:func:`timer_create` (``SIGEV_THREAD``
additionally requires the system thread pool, :kconfig:option:`CONFIG_SYS_THREAD` with
:kconfig:option:`CONFIG_THREAD_DETACH`). Every AEP profile enables the signal subsystem
by default.

Migration from earlier releases: :kconfig:option:`CONFIG_POSIX_TIMER_MAX` (still reported by
``TIMER_MAX`` and ``sysconf(_SC_TIMER_MAX)``) is no longer user configurable - it is derived
from :kconfig:option:`CONFIG_SYS_TIMER_MAX`, which bounds the pool; guaranteed capacity moved
to the distributed ``CONFIG_SYS_TIMER_MIN_ADD_<NAME>`` minimum, and
``CONFIG_TIMER_CREATE_WAIT`` was removed because :c:func:`timer_create` no longer blocks.

POSIX Message Queues
====================

POSIX message queues map 1:1 onto kernel message queues: a queue is a :c:struct:`k_msgq`
object allocated from the OS-managed system message queue pool
(:kconfig:option:`CONFIG_SYS_MSGQ`), and ``mqd_t`` is a file descriptor naming it. Every
``mq_*()`` call is one system call plus ``errno`` translation, so the whole option group is
usable from user mode: no kernel object pointer is ever exposed, and a stale or foreign
descriptor reports ``EBADF`` instead of corrupting memory.

**Allocation.** Applications and libraries reserve guaranteed, statically-allocated queues by
defining int Kconfig symbols named ``CONFIG_SYS_MSGQ_MIN_ADD_<NAME>``; the build system sums
them with :kconfig:option:`CONFIG_SYS_MSGQ_MIN`. Up to :kconfig:option:`CONFIG_SYS_MSGQ_MAX`
(default ``INT_MAX``) queues may exist, the excess allocated dynamically without guarantees;
setting the maximum equal to the accumulated minimum prohibits dynamic allocation entirely.
Statically allocated queues draw message storage from a fixed per-queue budget
(:kconfig:option:`CONFIG_SYS_MSGQ_BUF_SIZE`) and :c:func:`mq_open` reports a geometry that
does not fit as ``ENOSPC``; dynamically allocated queues size their storage to the request and
are not bound by that budget. Queue names are at most
:kconfig:option:`CONFIG_SYS_MSGQ_NAMELEN_MAX` characters.

**Messages** carry a priority and a length. :c:func:`mq_send` orders messages by descending
priority, FIFO within a priority, and :c:func:`mq_receive` reports the priority of the message
it returns along with its actual length - messages shorter than ``mq_msgsize`` are delivered
as sent, not padded. Priorities range from ``0`` to
:kconfig:option:`CONFIG_POSIX_MQ_PRIO_MAX` - 1 (reported by ``MQ_PRIO_MAX`` and by
``sysconf(_SC_MQ_PRIO_MAX)``).

**Descriptors.** The access mode and ``O_NONBLOCK`` are per open file description, as POSIX
specifies: two descriptors for one queue may differ in both, and :c:func:`mq_setattr` changes
``O_NONBLOCK`` for the calling descriptor alone. A queue persists after its last descriptor is
closed and is destroyed only once it has been unlinked and no descriptor remains; the name is
released immediately by :c:func:`mq_unlink`, so it may be reused for a new queue while the old
one is still being drained. Both timed calls take absolute ``CLOCK_REALTIME`` deadlines,
report expiry as ``ETIMEDOUT``, and are distinguished from a non-blocking descriptor's
``EAGAIN``.

**Notification.** :c:func:`mq_notify` supports ``SIGEV_NONE``, ``SIGEV_SIGNAL``,
``SIGEV_THREAD``, and (under ``_GNU_SOURCE``) Linux's ``SIGEV_THREAD_ID`` extension
(carrying a ``pthread_t`` rather than Linux's kernel thread ID). The
registration is armed in the kernel, so the empty-to-non-empty transition is detected
atomically with the send rather than by sampling the queue depth around it; it fires exactly
once and is consumed as it fires, after which a new registration may be armed. Arming while
one is already armed reports ``EBUSY``; removing one that was never armed succeeds, matching
Linux. ``SIGEV_SIGNAL`` targets the registering thread rather than the process
:ref:`†<posix_undefined_behaviour>` and delivers ``si_code`` ``SI_MESGQ``. ``SIGEV_THREAD`` maps onto the kernel's function
notification dispatch (see :c:member:`sys_msgq_notify.fn`): each arrival runs the
notification function in a fresh detached system-pool thread, spawned by a kernel dispatcher
woken through a reserved signal number past ``SIGRTMAX`` that applications can neither send,
mask, nor wait on - notification threads for registrations made by user threads run in user
mode, in the registrant's memory domain, with the registrant's object permissions.
``sigev_notify_attributes`` are translated at registration time - stack size and priority are
honored, the detach state is always detached - and the caller may destroy the attribute
object afterwards; no POSIX-side state or service thread is involved, so every notification
form works from user mode.

Migration from earlier releases: ``mqd_t`` is now an ``int`` file descriptor rather than an
opaque pointer, so a failed :c:func:`mq_open` compares against ``(mqd_t)-1`` and descriptors
count against the ZVFS descriptor table
(:kconfig:option:`CONFIG_ZVFS_OPEN_ADD_SIZE_SYS_MSGQ`). :c:func:`mq_receive` and
:c:func:`mq_timedreceive` return ``ssize_t``, as POSIX specifies.
:kconfig:option:`CONFIG_POSIX_MQ_OPEN_MAX`, ``CONFIG_MSG_SIZE_MAX``, and
``CONFIG_MQUEUE_NAMELEN_MAX`` are no longer user configurable - they derive from the
corresponding ``SYS_MSGQ`` bounds.

POSIX Asynchronous I/O
======================

Asynchronous I/O is a thin veneer over ``sys_aio``, an OS-managed pool of asynchronous I/O
requests (:kconfig:option:`CONFIG_SYS_AIO`) performed by a dedicated kernel service queue.
:c:struct:`aiocb` carries the request handle, and every ``aio_*()`` call is one system call
plus ``errno`` translation - no POSIX-side request state or service thread exists - so the
whole option group works from user mode. Handles are validated by pool membership on every
call: a stale or foreign handle reports ``EINVAL`` instead of corrupting memory.

**Dispatch.** Submission classifies the descriptor once: descriptors with a waitable
readiness condition (sockets, eventfds) are armed on ``ZVFS_POLLIN``/``ZVFS_POLLOUT``
readiness with a triggered work item over the events their backend registers for
:c:func:`poll`, so no thread parks while a request waits; always-ready descriptors (regular
files - see below), already-ready ones, and offloaded sockets execute directly on the
service queue thread. Operations execute one at a time in completion order
(:kconfig:option:`CONFIG_SYS_AIO_WORKQ_PRIO`,
:kconfig:option:`CONFIG_SYS_AIO_WORKQ_STACK_SIZE`): a slow operation delays those queued
behind it, the file-system driver runs on the service queue's stack, and a request whose
readiness regresses between the wakeup and the transfer may briefly block the queue. This
dispatcher is deliberately a small internal seam: a future backend with uniform,
driver-level asynchronous submission can replace it without changing the system call
contract or the POSIX layer above it. Connecting POSIX asynchronous I/O to :ref:`RTIO
<rtio>` is in the early planning stages - RTIO would first need to express operations on
integer file descriptors and file offsets (today its submissions address ``iodev`` objects
with no offset field), possibly by way of a ``posix_devctl()``-style uniform device
interface.

As a prerequisite, :c:func:`poll` was taught that descriptors whose backends have no poll
support - regular files, shared memory, message queues, and the standard streams - are
always ready for input and output, as POSIX requires of regular files, rather than failing
with an unspecified error.

**Completion** is recorded in the request and is sticky: :c:func:`aio_error` reports
``EINPROGRESS`` until the operation finishes, :c:func:`aio_suspend` waits any-of on
per-request completion signals (at most :kconfig:option:`CONFIG_SYS_AIO_WAIT_MAX` entries),
and :c:func:`aio_return` reaps the request, returning its slot to the pool. Closing a
descriptor with requests in flight completes them with ``EBADF``: the service queue
re-validates the descriptor's backing object before every transfer. :c:func:`aio_cancel`
removes armed and queued requests race-free - a claimed request completes with
``ECANCELED``, wakes waiters, and still fires its notification - and reports
``AIO_NOTCANCELED`` for one already executing.

**Notification** mirrors the message queue model: ``SIGEV_SIGNAL`` generates the signal
kernel-side with an ``SI_ASYNCIO`` code (the target is validated at submission, so no
sender permissions apply at completion time), and ``SIGEV_THREAD`` runs the notification
function in a fresh detached system-pool thread - in user mode, in the submitter's memory
domain, when the request was submitted from a user thread. Completion groups back
:c:func:`lio_listio`'s ``LIO_NOWAIT`` list notification: each submission joins the group,
and the group's single notification fires the moment its last member completes, after which
the group destroys itself.

**Allocation** follows the distributed-minimum idiom shared with ``sys_thread``,
``sys_timer``, and ``sys_msgq``: ``CONFIG_SYS_AIO_MIN_ADD_<NAME>`` contributions are summed
with :kconfig:option:`CONFIG_SYS_AIO_MIN` into a statically allocated, guaranteed pool
minimum, with :kconfig:option:`CONFIG_SYS_AIO_MAX` bounding the heap-allocated remainder.
``AIO_MAX`` and ``AIO_LISTIO_MAX`` derive from those bounds
(:kconfig:option:`CONFIG_POSIX_AIO_MAX`, :kconfig:option:`CONFIG_POSIX_AIO_LISTIO_MAX`).
:c:func:`aio_fsync` synchronizes data and metadata together: ``O_DSYNC`` and ``O_SYNC`` are
equivalent.

**Prioritization**: with :kconfig:option:`CONFIG_POSIX_PRIORITIZED_IO` (enabled by default;
selects :kconfig:option:`CONFIG_SYS_AIO_PRIORITY`), ``_POSIX_PRIORITIZED_IO`` is defined and
the service queue performs ready requests in priority order from a min-heap rather than in
submission order: each request is ordered by the calling thread's scheduling priority lowered
by ``aio_reqprio`` (0 through ``AIO_PRIO_DELTA_MAX``, one Zephyr priority level per unit),
first-in-first-out among equal priorities, for every descriptor served by the request pool.
:ref:`posix_scheduling_priorities` explains why that ordering is a min-heap in Zephyr's
native priority space.
When disabled, ``AIO_PRIO_DELTA_MAX`` is 0, ``aio_reqprio`` must be 0, and ready requests
are performed in submission order.

File System Implementation Details
==================================

The :ref:`POSIX_FILE_SYSTEM <posix_option_group_file_system>` option group is a thin layer over
the Zephyr Virtual File System (ZVFS) and, through it, the :ref:`file system API <file_system_api>`.
Path, directory-stream, and working-directory operations are ZVFS system calls, so the whole
option group works from user mode when :kconfig:option:`CONFIG_USERSPACE` is enabled.

ZVFS is the common waypoint for every file-descriptor consumer. The POSIX file API and the C
library's ``<stdio.h>`` both bottom out in the same ZVFS entry points - ``fopen()`` and
``open()`` are two spellings of ``zvfs_openat()`` - so an application reaches one file system
implementation whichever interface it uses.

**Timestamps through a descriptor.** :c:func:`futimens` resolves the ``UTIME_NOW`` and
``UTIME_OMIT`` markers against ``CLOCK_REALTIME`` and the descriptor's current times, then sets
them with one ZVFS call, ``zvfs_futime()``: the ``ZFD_IOCTL_UTIME`` request on the open object,
which the file and directory objects answer with ``fs_utime()`` on their retained path. The same
objects fill the timestamps for :c:func:`fstat`, so what a descriptor sets a descriptor reads back,
and the function works from user mode like the rest of the group. Which timestamps a backend
records is the file system's business: see *Timestamps* below.

The root is not a file system but a directory of mount points: :c:func:`statvfs` of ``"/"``
(and :c:func:`fstatvfs` of a descriptor of it) reports a read-only (``ST_RDONLY``) pseudo file
system with 4096-byte blocks and none of them, one file per mount point, and the file-name
maximum. Record locks (:c:func:`fcntl` with ``F_SETLK``, ``F_SETLKW`` and ``F_GETLK``) are kept
by ZVFS as unsigned 64-bit ranges; ``struct flock`` carries the POSIX ``off_t`` fields, so a
region before its reference point (a negative ``l_start`` or ``l_len``) is rejected with
``EINVAL`` and a lock that does not fit ``off_t`` on the way out of ``F_GETLK`` is ``EOVERFLOW``.

.. graphviz::
   :caption: libc and the POSIX API both reach the file system through ZVFS

   digraph {
       node [shape=rect, style="rounded,filled"];
       rankdir=TB;

       app        [label="application", fillcolor="#ffffff"];
       libc       [label="C library\n(fopen, fread, ...)", fillcolor="#dae8fc"];
       posix      [label="POSIX file API\n(open, stat, opendir, ...)", fillcolor="#d5e8d4"];
       zvfs       [label="ZVFS\n(fd table + per-fd vtable)", fillcolor="#ffe6cc"];
       fs         [label="file system subsystem\n(fs_open, fs_readdir, ...)", fillcolor="#f8cecc"];
       backend    [label="FatFs / LittleFS / ext2 / ...", fillcolor="#f8cecc"];

       app -> libc;
       app -> posix;
       libc -> zvfs;
       posix -> zvfs;
       zvfs -> fs;
       fs -> backend;
   }

The file system is only one of several descriptor types ZVFS multiplexes. Every open descriptor
is a slot in the ZVFS fd table carrying a vtable; a read, write, or ``ioctl`` on the descriptor
dispatches through that vtable to the owning backend, so the same ``read()``/``write()``/
``close()``/``poll()`` reach a regular file, a socket, an eventfd, or a message queue without the
caller knowing which.

.. graphviz::
   :caption: A ZVFS descriptor dispatches through its vtable to one of many backends

   digraph {
       node [shape=rect, style="rounded,filled"];
       rankdir=TB;

       fd    [label="ZVFS fd (K_OBJ_FILE slot + fd_op_vtable)", fillcolor="#ffe6cc"];
       file  [label="regular file\n(file system subsystem)", fillcolor="#f8cecc"];
       sock  [label="socket\n(network stack)", fillcolor="#dae8fc"];
       efd   [label="eventfd", fillcolor="#d5e8d4"];
       mq    [label="message queue", fillcolor="#e1d5e7"];

       fd -> file;
       fd -> sock;
       fd -> efd;
       fd -> mq;
   }

Zephyr kernel caveats
---------------------

These reflect the Zephyr kernel model rather than the file system.

Working directory
   ZVFS keeps the current working directory per process. A child created by :c:func:`fork` or
   :c:func:`posix_spawn` starts with a copy of its parent's, a :c:func:`chdir` in one process is
   invisible to every other, and the directory survives :c:func:`execve`, as POSIX requires.
   Threads that belong to no process - every thread when :kconfig:option:`CONFIG_PROCESS` is off
   - share the boot directory, which is the POSIX per-process model on a single-process system.
   Every path operation resolves its
   argument against it, so relative paths work throughout - including through ISO C
   :c:func:`fopen` and POSIX :c:func:`open`, which share the same ZVFS entry point.
   :c:func:`chdir`, :c:func:`fchdir`, and :c:func:`getcwd` read and update it. Resolution is
   purely lexical: ``.``, ``..``, and repeated separators are collapsed without consulting the
   file system. On a backend that supports symbolic links (such as ext2) this is a simplification
   - full POSIX pathname resolution would resolve a ``..`` component relative to the target of a
   preceding symbolic link, whereas lexical resolution collapses it textually.

Temporary files
   :c:func:`tmpfile` and :c:func:`tmpnam` are provided by the common C library
   (:kconfig:option:`CONFIG_COMMON_LIBC_TMPFILE`) for every libc, and require ``/tmp`` to exist
   on a mounted file system. ISO C removes the :c:func:`tmpfile` stream when it is closed or at
   normal program termination; the file is removed on the final close of its descriptor -
   :c:func:`fclose`, or the descriptor sweep at process exit when process support
   (:kconfig:option:`CONFIG_PROCESS`) is enabled. Without process support a stream that is never
   closed leaves its file in place, as there is no process termination at which to remove it.

Zephyr FS subsystem caveats
---------------------------

Because the POSIX layer is thin, its capabilities track the Zephyr FS subsystem - the
``fs_*`` API and its ``fs_file_system_t`` back-end interface - rather than the on-disk features
of any particular file system. The deviations below are gaps in what the subsystem exposes, not in
the POSIX code or the backing file system; when the subsystem grows an operation, the POSIX layer
surfaces it with little or no change.

No hard links
   The Zephyr FS subsystem exposes no hard-link operation, so :c:func:`link` always fails with
   ``EPERM`` - which POSIX permits for an implementation that prohibits the operation - and
   ``st_nlink`` is always 1. This is a subsystem limitation, not a file system one: ext2, for
   example, stores hard links on disk, but the subsystem offers no way to create or count them.

Symbolic links depend on the backend
   The subsystem exposes ``fs_symlink()``, ``fs_readlink()``, and ``fs_lstat()``, which back
   :c:func:`symlink`, :c:func:`readlink`, and :c:func:`lstat`, but creating and following a link
   is the backend's job; among the in-tree backends only ext2 implements it. Elsewhere
   :c:func:`symlink` fails, :c:func:`readlink` reports ``EINVAL``, and :c:func:`lstat` is
   equivalent to :c:func:`stat`. A backend that follows links does so component by component
   inside the driver, after ZVFS has already collapsed ``..`` lexically (see *Working directory*
   above). The file system layer builds them with :kconfig:option:`CONFIG_FILE_SYSTEM_SYMLINKS`,
   which the option group implies.

Permission bits depend on the backend
   The subsystem's ``struct fs_dirent`` carries the mode, owner and group a file system records
   (:kconfig:option:`CONFIG_FILE_SYSTEM_ATTRIBUTES`), and ``fs_chmod()``, ``fs_chown()`` and
   ``fs_lchown()`` change them; tmpfs and ext2 record them, FAT and LittleFS do not. Where none
   is recorded, :c:func:`stat` reports a synthesised mode - read and search for everyone, plus
   write unless the mount is read-only, and execute on every regular file - with ``st_uid`` and
   ``st_gid`` 0, and :c:func:`chmod` and :c:func:`chown` fail with ``ENOTSUP``. See
   :ref:`posix_file_attributes_design`.

Timestamps
   File timestamps are surfaced only when the backend records them, gated by
   :kconfig:option:`CONFIG_FS_DIRENT_EXT`. Where a backend stores no timestamps, ``fs_utime()``
   returns ``-ENOTSUP`` - which :c:func:`utime` surfaces as ``errno`` ``ENOTSUP`` - and
   :c:func:`stat` reports zero for ``st_atim``/``st_mtim``/``st_ctim`` (the subsystem clears the
   fields before asking the backend). No backend keeps a status-change time, so ``st_ctim``
   repeats ``st_mtim``. Per-backend behaviour is noted under the file-system-specific caveats
   below.

FAT-specific caveats
--------------------

FatFs (the ELM ChaN library behind :kconfig:option:`CONFIG_FAT_FILESYSTEM_ELM`) predates and
ignores POSIX naming conventions, which leaks through the abstraction in a few ways worth knowing
when FatFs is the backend.

Type-name collision with ``<dirent.h>``
   FatFs declares its public types with unprefixed names - ``DIR``, ``FIL``, ``FATFS``,
   ``FRESULT`` - in ``ff.h``. ``DIR`` collides with the POSIX ``DIR`` from ``<dirent.h>``, so a
   single translation unit cannot include both ``ff.h`` (needed to declare a ``FATFS`` mount
   object, for example) and ``<dirent.h>``. Code that mounts a FAT volume *and* walks directories
   with POSIX :c:func:`opendir`/:c:func:`readdir` must split those uses across separate
   translation units, or use the ``fs_*`` directory API on the FatFs side. This is a namespacing
   defect in the FatFs module, not in the POSIX layer, but the POSIX layer inherits the
   constraint.

Short file names
   Without :kconfig:option:`CONFIG_FS_FATFS_LFN`, FatFs is limited to 8.3 short names, so
   ``pathconf(_PC_NAME_MAX)`` reports 12 and longer names fail. Short names are stored
   upper-cased, so :c:func:`readdir` returns ``FILE.TXT`` for a file created as ``file.txt``.

Coarse, modification-only timestamps
   FAT records a single modification time with two-second granularity and no access time, so
   ``st_atim`` mirrors ``st_mtim`` and ``pathconf(_PC_TIMESTAMP_RESOLUTION)`` reflects the coarser
   value. Timestamp writes additionally require :kconfig:option:`CONFIG_FS_FATFS_FF_USE_CHMOD`.

Non-canonical ``errno`` values
   FatFs maps several conditions onto ``errno`` values that differ from the POSIX-preferred
   spelling: opening a non-directory as a directory reports ``ENOENT`` rather than ``ENOTDIR``,
   and removing a non-empty directory reports ``EACCES`` rather than ``ENOTEMPTY``. Tests that
   assert these paths accept either spelling.

rename() is not an atomic replace
   FatFs :c:func:`rename` fails with ``EEXIST`` when the target already exists, rather than
   atomically replacing it as POSIX requires.

LittleFS-specific caveats
-------------------------

No timestamps
   LittleFS records no per-file timestamps, so :c:func:`utime` fails with ``ENOTSUP`` and
   :c:func:`stat` reports zero for ``st_atim``/``st_mtim``/``st_ctim``.

ext2-specific caveats
---------------------

Among the in-tree backends, ext2 is the notable case where the on-disk format *does* support the
features the Zephyr FS subsystem withholds. The limitations in *Zephyr FS subsystem caveats* above
therefore still apply to ext2, even though the volume itself could satisfy them:

Hard links are not supported
   :c:func:`link` fails with ``EPERM`` and ``st_nlink`` is always 1, though ext2 stores hard links
   on disk.

Symbolic links are fast symbolic links only
   ext2 creates and follows symbolic links, but only as fast symbolic links: the target is stored
   in the inode itself, so :c:func:`symlink` rejects a target longer than 60 bytes with
   ``ENAMETOOLONG``. Resolution follows at most 8 links in one lookup before failing with
   ``ELOOP``.

Timestamps are whole seconds, and reads leave no trace
   ext2 stores the inode's access, modification and status-change times with one-second
   resolution: creation stamps all three, a write or truncation stamps the modification and
   status-change times, a new or removed entry stamps its directory, and :c:func:`utime` and
   :c:func:`futimens` store the given times. Reading a file does not update its access time
   (the ``noatime`` behaviour of Linux), so ``st_atim`` moves only through creation and the
   ``utime()`` family.

.. _posix_file_attributes_design:

File Attributes
===============

The :ref:`POSIX_FILE_ATTRIBUTES <posix_option_group_file_attributes>` and
:ref:`POSIX_FILE_ATTRIBUTES_FD <posix_option_group_file_attributes_fd>` option groups, and
:c:func:`lchown` of :ref:`POSIX_SYMBOLIC_LINKS <posix_option_group_symbolic_links>`, are thin
layers over four ZVFS system calls - ``zvfs_chmodat()``, ``zvfs_fchmod()``, ``zvfs_chownat()``
and ``zvfs_fchown()`` - and the per-process creation mask, ``zvfs_umask()``. Every call works
from user mode.

Storage
   A mode and an owner belong to the node, so they are the file system's: ``struct fs_dirent``
   reports them and ``fs_chmod()``, ``fs_chown()`` and ``fs_lchown()`` change them. tmpfs keeps
   them in its node, ext2 in the inode fields the on-disk format has always had (``i_mode``,
   ``i_uid``, ``i_gid``), so they survive a remount. A backend that records none leaves the
   fields zero and ZVFS reports the synthesised mode described under *Zephyr FS subsystem
   caveats*; :c:func:`chmod` and :c:func:`chown` on such a file fail with ``ENOTSUP`` (a
   missing file is still ``ENOENT``). The ``-1`` that leaves an ID unchanged is resolved by
   ZVFS from the node's current owner. The storage, the operations and the ``struct
   fs_dirent`` fields are built with :kconfig:option:`CONFIG_FILE_SYSTEM_ATTRIBUTES`, which
   the option group implies. A shared memory object has no node: it records its permission
   bits, owner and group itself, so :c:func:`fchmod` and :c:func:`fchown` change them and
   :c:func:`fstat` reports them.

Creation
   The file mode creation mask lives beside the working directory in the per-process ZVFS
   state: a child created by :c:func:`fork` or :c:func:`posix_spawn` starts with a copy of its
   parent's, threads that belong to no process share the boot mask, and the mask is ``022`` at
   boot. ``zvfs_openat()``, ``zvfs_mkdirat()`` and ``zvfs_mknodat()`` create a node with the backend's
   default mode and then withhold the mask's bits from the requested mode with one
   ``fs_chmod()``, only when they created the node: opening an existing file with ``O_CREAT``
   leaves its mode alone. A backend without modes has nothing to withhold.

Identity and access
   ZVFS keeps no identity, so it enforces nothing; what a caller may do is decided in the
   POSIX layer, where the credentials live. There is one identity, the privileged one, so
   :c:func:`access` and :c:func:`faccessat` grant read and write to everything (a read-only
   file system still refuses writes with ``EROFS``) and grant execute only when some execute
   bit is set, as Linux does for root; :c:func:`chown` may give a file to any owner. The
   class-based check for other identities is in place for when there are any. :c:func:`open`
   enforces nothing, as the privileged identity may open anything.

Deviations
   ``AT_SYMLINK_NOFOLLOW`` to :c:func:`fchmodat` or :c:func:`utimensat` on a symbolic link fails
   with ``EOPNOTSUPP``, which POSIX permits: no file system here stores a link's own permissions
   or times. No status-change time is kept, so a mode or owner change is invisible
   to ``st_ctim``. The set-user-ID, set-group-ID and sticky bits are stored and reported but
   have no effect.

.. _posix_xsi_multi_process_design:

XSI Multi Process
=================

The :ref:`XSI_MULTI_PROCESS <posix_option_group_xsi_multi_process>` option group
(:kconfig:option:`CONFIG_XSI_MULTI_PROCESS`) provides the resource usage and resource limit
functions of ``<sys/resource.h>`` over :ref:`POSIX_MULTI_PROCESS
<posix_option_group_multi_process>`. The scheduling priority functions (:c:func:`getpriority`,
:c:func:`setpriority`, :c:func:`nice`) and :c:func:`ulimit` are not provided.

Resource usage
   :c:func:`getrusage` reads the cycle counters :c:func:`times` reads, through
   ``k_process_cpu_stats()``: ``RUSAGE_SELF`` is the calling process's accumulated CPU time, that
   of its live threads and of the threads that have exited, and ``RUSAGE_CHILDREN`` the time of
   the children it has reaped, and of theirs. The kernel keeps one CPU time per thread, not split
   by mode, so all of it is reported as ``ru_utime`` and ``ru_stime`` is zero. ``struct rusage``
   carries the members every system has beyond the two POSIX names (``ru_maxrss``, the fault,
   block and message counts, the context switch counts), so a program written for another system
   compiles; nothing in the kernel counts them, and they are zero.

Resource limits
   ``RLIMIT_AS`` is each process's own. With :kconfig:option:`CONFIG_ZVFS_RLIMIT_AS`, which the
   option group selects where ZVFS maps memory, it is the bound ZVFS keeps on the bytes the
   process's mappings cover (``ZVFS_RLIMIT_AS``): inherited from the parent at :c:func:`fork`,
   kept across :c:func:`exec`, and in force on :c:func:`mmap`, which fails with ``ENOMEM`` for a
   mapping that would take the total past the soft limit. :c:func:`setrlimit` lowers either
   limit and raises the soft limit up to the hard one; a hard limit above the one in force fails
   with ``EPERM``, as there is no privilege to raise it. Every process starts at
   :kconfig:option:`CONFIG_ZVFS_RLIMIT_AS_DEFAULT`, ``RLIM_INFINITY`` by default. The other
   limits are the build's, and the same for every process: ``RLIMIT_NOFILE`` is the size of
   the descriptor table (:kconfig:option:`CONFIG_ZVFS_OPEN_MAX` plus the descriptors the enabled
   libraries add), ``RLIMIT_NPROC`` the number of process records, the statically defined ones and
   :kconfig:option:`CONFIG_SYS_PROCESS_MAX` heap-provided ones, ``RLIMIT_STACK`` is the stack a new thread or process
   is given (:kconfig:option:`CONFIG_DYNAMIC_THREAD_STACK_SIZE`, ``RLIM_INFINITY`` without dynamic
   stacks), ``RLIMIT_CORE`` is 0 since no core file is ever written, and the rest are
   ``RLIM_INFINITY``; the hard limit always equals the soft limit. :c:func:`getrlimit` reports
   them. :c:func:`setrlimit` checks its arguments (``EINVAL`` for an unknown resource or a soft
   limit above the hard limit) and accepts the limits in force, but no process can change one of
   them, so any other value fails with ``EPERM`` :ref:`†<posix_undefined_behaviour>`.

.. _posix_xsi_file_system_design:

XSI File System
===============

The :ref:`XSI_FILE_SYSTEM <posix_option_group_xsi_file_system>` option group
(:kconfig:option:`CONFIG_XSI_FILE_SYSTEM`) stands on ZVFS alone: none of its functions calls
another option group, so it builds and runs with :ref:`POSIX_FILE_SYSTEM
<posix_option_group_file_system>` and :ref:`POSIX_FD_MGMT <posix_option_group_fd_mgmt>` disabled,
and every function works from user mode.

Pathnames
   :c:func:`basename` and :c:func:`dirname` edit the string they are given, as the standard allows,
   and return ``"."`` or ``"/"`` from read-only storage when the answer is not part of the input.
   :c:func:`realpath` resolves one component at a time against the working directory
   (``zvfs_getcwd()``), dropping ``.`` and ``..``, and reads each symbolic link it meets with
   ``zvfs_readlinkat()`` to splice the target in front of what follows; more than ``SYMLOOP_MAX``
   links in one lookup is ``ELOOP``. Every component has to exist (``ENOENT``) and every one but
   the last has to be a directory (``ENOTDIR``). A ``NULL`` result buffer is one of ``PATH_MAX``
   bytes from :c:func:`malloc`.

Directory positions
   A directory stream's position is kept by ZVFS as the count of entries read since the stream was
   opened or last rewound: :c:func:`telldir` reports it (``zvfs_telldir()``) and :c:func:`seekdir`
   returns to it (``zvfs_seekdir()``), rewinding and reading forward when the position lies behind
   the current one. A position past the end leaves the stream at the end.

Tree walks
   :c:func:`nftw` and :c:func:`ftw` share one walker over ``zvfs_fdopendir()``, ``zvfs_readdir()``
   and ``zvfs_statat()``. It descends into a directory while holding that
   directory's stream open; when the descent would exceed the caller's descriptor limit, the
   stream is closed first and reopened afterwards at the position it had, which is what the
   directory position above is for. ``FTW_PHYS`` reports links as ``FTW_SL``; without it a
   link to nothing is ``FTW_SLN`` from :c:func:`nftw` and ``FTW_NS`` from :c:func:`ftw`, whose
   flags do not include it. ``FTW_MOUNT`` compares ``st_dev`` with the starting
   directory's, ``FTW_DEPTH`` reports a directory as ``FTW_DP`` after its contents, and
   ``FTW_CHDIR`` changes into the directory holding each reported object before the callback
   and back to the caller's working directory when the walk ends. A starting path whose status
   cannot be obtained is an error (``-1``); below it, such an object is reported as ``FTW_NS``.

Locks, nodes, names
   :c:func:`lockf` is the write-lock subset of the ZVFS record locks (``zvfs_fcntl()`` with
   ``ZVFS_F_SETLK``, ``ZVFS_F_SETLKW`` and ``ZVFS_F_GETLK``), which are owned by the process:
   ``F_TEST`` reports only other processes' locks, so a region the caller holds tests as free.
   A negative size locks the region ending at the current offset, measured with
   ``zvfs_lseek()``; a region that would start before the file is ``EINVAL``.
   :c:func:`mknod` is ``zvfs_mknodat()``: ``S_IFIFO`` makes a FIFO, ``S_IFCHR`` a character
   special file, ``S_IFREG`` or no type an empty regular file, and any other type is ``EINVAL``.
   A character special file is a node the file system stores with a device number (Linux's
   encoding); ``zvfs_openat()`` binds an open of it to the ZVFS driver of that number, so reads
   and writes never reach the file system, and a number without a driver is ``ENXIO``. ZVFS
   drives null, zero, full, and tty and console over the console's descriptions;
   ``zvfs_mkdevs()`` creates their nodes, conventionally in ``/dev``. :c:func:`tempnam` picks
   the first usable directory of ``TMPDIR``, its argument,
   ``P_tmpdir`` and ``/tmp``, usable meaning ``zvfs_accessat()`` grants search and write, and
   returns the first generated name (five prefix characters at most, six random ones) that
   ``zvfs_accessat()`` reports as absent; the name is allocated with :c:func:`malloc`.

Synchronization
   :c:func:`sync` is ``zvfs_sync()``: ZVFS walks its system-wide table of open file descriptions
   and flushes each one under the description's lock, the lock a close holds, so a description is
   either flushed or already closed; descriptions with nothing to flush are passed over. Data
   held only by a memory mapping is written back by :c:func:`msync`.

.. _posix_xsi_device_io_design:

XSI Device I/O
==============

The :ref:`XSI_DEVICE_IO <posix_option_group_xsi_device_io>` option group
(:kconfig:option:`CONFIG_XSI_DEVICE_IO`) is three functions, two of them over ZVFS and one
over the standard error stream, and every one works from user mode.

Vectored transfers
   :c:func:`readv` and :c:func:`writev` are ``zvfs_readv()`` and ``zvfs_writev()``
   (:kconfig:option:`CONFIG_ZVFS_READV_WRITEV`, which the group selects), the element array
   handed over as it is: the ZVFS element (``struct zvfs_iovec``) has the layout of
   ``struct iovec``, which the build asserts. The transfer is one operation. A file descriptor
   backend may implement the vectored methods of its vtable (``readv_offs`` and ``writev_offs``)
   and then receives the elements themselves; a backend without them is served one plain read
   or write around a buffer ZVFS gathers the elements into, or scatters over them, so a pipe or
   a datagram socket still sees a single operation, which is what distinguishes a vectored
   transfer from a loop over the elements. That buffer comes from the system heap
   (:kconfig:option:`CONFIG_HEAP_MEM_POOL_SIZE`); when it cannot be allocated the transfer is the
   first element alone, which is a short transfer, not a wrong one. The element count is bounded
   by :kconfig:option:`CONFIG_ZVFS_IOV_MAX`, the ``IOV_MAX`` that :c:func:`sysconf` reports
   (16, the X/Open minimum, by default); a count outside ``0`` to ``IOV_MAX`` is ``EINVAL``.
   The descriptor's offset moves by the result. In user mode the element array is copied into
   the kernel before anything reads it and every non-empty element's buffer is checked for the
   direction of the transfer.

Messages
   :c:func:`fmtmsg` writes the label, severity and text separated by ``": "`` on one line and
   ``TO FIX:`` with the action and tag on the next, each component only when it is given and
   selected by ``MSGVERB``, whose colon-separated component names are honoured and whose
   unrecognized value selects every component. Zephyr's console is the standard error stream,
   so ``MM_PRINT`` and ``MM_CONSOLE`` are one display, and a classification with neither
   displays nothing and is ``MM_OK``. A failed display is ``MM_NOMSG`` when the standard error
   stream was asked for and ``MM_NOCON`` otherwise.

.. _posix_mapped_files_design:

Memory-Mapped Files
===================

The :ref:`POSIX_MAPPED_FILES <posix_option_group_mapped_files>` and
:ref:`POSIX_MEMORY_PROTECTION <posix_option_group_memory_protection>` option groups are thin layers
over four ZVFS system calls: ``zvfs_mmap()``, ``zvfs_munmap()``, ``zvfs_msync()``, and
``zvfs_mprotect()`` (:kconfig:option:`CONFIG_ZVFS_MMAP`). The POSIX functions convert their
``PROT_*``, ``MAP_*``, and ``MS_*`` arguments to the ZVFS flag namespace and return the result;
everything else, including the mapping registry, lives in ZVFS, so mappings work from user mode
when :kconfig:option:`CONFIG_USERSPACE` is enabled.

.. graphviz::
   :caption: a mapping is a registry record over page storage and a referenced open file

   digraph {
       node [shape=rect, style="rounded,filled"];
       rankdir=LR;

       posix   [label="mmap / msync / munmap / mprotect", fillcolor="#d5e8d4"];
       zvfs    [label="zvfs_mmap()\nmapping registry", fillcolor="#ffe6cc"];
       pages   [label="page storage\nk_mem_map() or kernel heap", fillcolor="#dae8fc"];
       part    [label="memory-domain partition\n(user access)", fillcolor="#dae8fc"];
       file    [label="open file object\nread_offs / write_offs", fillcolor="#f8cecc"];

       posix -> zvfs;
       zvfs -> pages;
       zvfs -> part;
       zvfs -> file [label="reference, counted\nwith the descriptors"];
       pages -> file [label="fill at mmap\nwrite back at msync,\nmunmap, owner exit", style=dashed];
   }

Storage
   With an MMU (:kconfig:option:`CONFIG_MMU`), a mapping owns anonymously mapped pages from
   ``k_mem_map()``, with guard pages on both sides. The pages are pinned: under
   :kconfig:option:`CONFIG_DEMAND_PAGING` a lazily backed page would come into existence in the
   kernel's page tables only, on first touch, and the memory domains that map it would never
   see it. Pinning also makes every mapping trivially satisfy :c:func:`mlock`. Without an MMU, a
   mapping owns a block of the kernel heap at a 64-byte granule
   (:kconfig:option:`CONFIG_ZVFS_MMAP_PAGE_SIZE`, which :c:func:`sysconf` reports as
   ``_SC_PAGESIZE``). Lengths and file offsets are rounded to that granule.

File contents
   A file-backed mapping is a copy: the pages are filled from the file when the mapping is
   created (bytes past the end of the file within the last page read as zero) and, for a
   ``MAP_SHARED`` mapping that has been writable, written back on :c:func:`msync`, on
   :c:func:`munmap`, and when the owner exits. Write-back is clipped to the file's size at that
   time, so writing through a mapping never grows the file. With
   :kconfig:option:`CONFIG_ZVFS_MMAP_DIRTY_TRACK` (an MMU whose fault handler offers write
   faults to the kernel) the pages of a shared writable mapping start write-protected: the
   first write to a page faults, the page is recorded as modified and made writable, and
   :c:func:`msync` writes back only the modified pages before protecting them again, so a
   page changed through the descriptor in the meantime is not overwritten by a stale copy.
   ``MS_INVALIDATE`` writes the range back, re-reads it, and re-reads the same range of every
   other mapping of the same file (through any descriptor), so mappings see one another's
   synchronized stores as they would through a shared page cache.
   Without it the whole range is written back. ``MS_INVALIDATE`` re-reads the pages
   from the file. Two mappings of the same file are therefore coherent only through
   :c:func:`msync`; there is no page cache. A mapping counts as a reference on the open file
   object alongside its descriptors, so the file stays open after :c:func:`close` until the
   last mapping of it is released.

Objects that own their pages
   A file object that already has pages of its own answers ``ZFD_IOCTL_MMAP`` with their
   address, and the mapping refers to those pages in place. Shared memory objects
   (:c:func:`shm_open`) work this way, so every mapping of one object aliases the same memory,
   from kernel and user mode alike; as such mappings share their address, :c:func:`munmap` on
   it releases them all.

Protection
   A user thread reaches a mapping through a memory-domain partition on its pages, added to the
   caller's domain when a user thread creates the mapping (or later changes its protection) and
   removed when it is unmapped. Each mapping is one partition, so the number a user thread can
   hold at once is bounded by the domain's free partition slots. On MPU platforms the mapping's
   storage is a power-of-two block aligned to its size, as the protection regions require, and
   the calling thread's regions are reprogrammed before the system call returns, since Cortex-M
   otherwise applies domain changes only at the next context switch. The
   kernel's own view of the pages it owns follows the protection too, but supervisor-mode
   enforcement is a property of the architecture, not of the API: only user-mode accesses are
   guaranteed to fault.

Shared memory objects
   :c:func:`shm_open` and :c:func:`shm_unlink` are thin over the ``zvfs_shm_open()`` and
   ``zvfs_shm_unlink()`` system calls (:kconfig:option:`CONFIG_ZVFS_SHM`), so they work from user
   mode. An object is a named, system-wide entry in a pool of
   :kconfig:option:`CONFIG_ZVFS_SHM_MAX`, compared by name (not by hash), sized once with
   :c:func:`ftruncate`, read and written at offsets, and mapped in place: it owns pinned pages
   (a power-of-two heap block without an MMU) and hands their address to the mapping layer,
   so every :c:func:`mmap` of it aliases the same memory and :c:func:`munmap` on that address
   releases all of them. :c:func:`shm_unlink` removes the name at once, a later
   :c:func:`shm_open` with ``O_CREAT`` creates a fresh object under it, and the unlinked object
   is freed when its last descriptor and its last mapping are gone. Resizing a sized object
   and ``O_TRUNC`` on it fail with ``EBUSY``, since its pages may be mapped; there are no
   per-process permissions, so ``mode`` is recorded but not enforced.

Ownership
   A mapping belongs to the thread that created it or, with :kconfig:option:`CONFIG_PROCESS`, to
   that thread's process, and the mapping functions only reach the caller's own process's
   mappings. When the owner exits its mappings are torn down: shared file mappings are written
   back and every mapping is unmapped. A process that exits through :c:func:`_exit` does this in
   its own context, so the file is current by the time the process can be waited for; a thread,
   or a process whose last thread simply returns, leaves the work to the next mapping operation,
   because the exit path itself cannot block. :c:func:`msync` remains the only way to guarantee
   that modifications have reached the file at a given point.

Inheritance
   A child created with a copy of its parent's address space
   (:kconfig:option:`CONFIG_PROCESS_VM`) inherits the parent's mappings: ``MAP_SHARED`` mappings
   keep referring to the same pages, so writes are visible across the two processes and either
   may :c:func:`msync` them, while ``MAP_PRIVATE`` mappings are copied like the rest of the
   writable memory. Each side unmaps independently; the pages and the file reference go with
   the last of them. A child started on a new image has no mappings.

Deviations
   ``MAP_FIXED`` is not supported (``ENOTSUP``); the address hint is ignored. :c:func:`munmap`
   of part of a mapping trims it or splits it into two pieces that share the original's storage,
   which is released with the last piece; a mapping shared with forked copies, or granted to user
   mode on a board without an MMU (its protection region covers it whole), keeps its shape and
   fails with ``EINVAL``. :c:func:`mprotect` of part of a mapping splits it the same way and
   changes the part alone; the same mappings keep their shape and fail with ``EINVAL``. Writable
   and executable pages are never granted together (``ENOTSUP``).

.. _posix_memory_locking_design:

Memory Locking
==============

:c:func:`mlock`, :c:func:`munlock`, :c:func:`mlockall` and :c:func:`munlockall` are thin over
the ``zvfs_mlock()`` and ``zvfs_munlock()`` system calls (:kconfig:option:`CONFIG_ZVFS_MLOCK`),
so they work from user mode and validate their arguments in the kernel. A locked page is
resident and exempt from eviction, which only means something under
:kconfig:option:`CONFIG_DEMAND_PAGING`: without it every page is resident already, and all four
validate their arguments and succeed without effect.

Ranges
   :c:func:`mlock` and :c:func:`munlock` round the range to pages and pin or unpin them with the
   kernel's demand paging API. A user thread may only lock memory it can read: anything else,
   like a range outside memory, is not memory the process has and fails with ``ENOMEM``. A
   range that wraps fails with ``EINVAL``. A length of zero does nothing.

Whole address space
   ``MCL_CURRENT`` locks the caller's mappings and, from user mode, every partition of its
   memory domain, which is the memory a thread of the process can reach. ``MCL_FUTURE`` is a
   per-process flag (the kernel's own threads share one) that makes every mapping created from
   then on locked at creation; :c:func:`munlockall` clears it and unlocks the same set. The flag
   is not inherited by a child process.

Mappings
   The pages of a mapping are pinned for its lifetime, as :ref:`posix_mapped_files_design`
   describes, so locking them changes nothing and unlocking passes over them: a range or a
   partition that covers a mapping is unlocked around it. Locking is a property of pages, not
   of the process: pages shared with another process through a partition are locked and
   unlocked for both.

.. _posix_dynamic_linking_design:

Dynamic Linking
===============

The :ref:`POSIX_DYNAMIC_LINKING <posix_option_group_dynamic_linking>` Option Group is three
layers, each usable without the ones above it. :c:func:`dlopen`, :c:func:`dlsym`,
:c:func:`dlclose` and :c:func:`dlerror` are one-line wrappers over the Zephyr-native
``<zephyr/llext/dlfcn.h>`` (:kconfig:option:`CONFIG_LLEXT_DLFCN`), the same values for
``RTLD_*`` and ``LLEXT_RTLD_*`` included, so that an application wanting no POSIX symbols links
against the native names alone and either set binds to the same object. That layer gives the
system calls of the kernel linker (:kconfig:option:`CONFIG_LLEXT_DL`) the shape of ``<dlfcn.h>``:
opaque handles, the error as text per thread, and the running of constructors and destructors,
which the kernel reports but never calls. The kernel linker maps, binds and reference counts the
objects, over the page cache and the per-domain page remapping that let every process share an
object's text pages (:kconfig:option:`CONFIG_ZVFS_PAGE_CACHE`).

.. graphviz::
   :caption: the POSIX functions over the native layer over the kernel linker

   digraph {
       node [shape=rect, style="rounded,filled"];
       rankdir=LR;

       posix  [label="dlopen / dlsym / dlclose / dlerror\n<dlfcn.h>", fillcolor="#d5e8d4"];
       native [label="llext_dlopen / llext_dlsym / llext_dlclose / llext_dlerror\n<zephyr/llext/dlfcn.h>: handles, errors, constructors", fillcolor="#ffe6cc"];
       dl     [label="llext_dl_open / llext_dl_sym / llext_dl_sym_next\nllext_dl_info / llext_dl_close\nkernel linker: map, bind, count", fillcolor="#dae8fc"];
       pc     [label="zvfs page cache\nper-domain page remap", fillcolor="#dae8fc"];
       ldso   [label="ld.so\nexports both sets of names", fillcolor="#f8cecc"];

       posix -> native -> dl -> pc;
       ldso -> pc [label="MAP_FIXED"];
   }

Scope and binding
   A handle names the object and the objects it needs, breadth first. ``RTLD_DEFAULT`` and
   ``dlopen(NULL)`` name the process's global scope: the executable and its needed objects, then
   every object opened with ``RTLD_GLOBAL``, in load order, then the kernel's exported symbols.
   ``RTLD_NEXT`` names the objects loaded after the one holding the caller's return address, in
   load order, then the kernel's exports; a caller in no object, the statically linked image for
   one, is before every object. Relocations bind in the same order at open, so an executable may
   interpose a library's or the kernel's definition, as on Linux. Only ``STB_GLOBAL`` and
   ``STB_WEAK`` definitions with default or protected visibility are found.

Constructors and destructors
   The kernel never calls into an object: :c:func:`dlopen` runs ``DT_INIT`` and
   ``DT_INIT_ARRAY`` of the objects its open loaded, needed objects first, which the open's
   return value and the load-order numbers of ``llext_dl_info()`` identify, and runs nothing for
   an object that was open already. :c:func:`dlclose` works out from the reference counts of the
   handle's closure which objects its reference was the last on, runs their ``DT_FINI_ARRAY``
   (in reverse) and ``DT_FINI``, the newest object's first, while everything is still mapped,
   and then closes.

Errors
   :c:func:`dlerror` returns the text of the last failure of the calling thread, once; a call
   that succeeds does not clear it, as the standard requires (glibc clears it). The text is
   ``<file>: <strerror>`` for an open, ``undefined symbol: <name>`` for a lookup and
   ``invalid handle`` for a handle the process does not hold, including one closed, in a
   per-thread buffer of :kconfig:option:`CONFIG_LLEXT_DLFCN_ERROR_MAX` bytes; thread-local
   storage is therefore required.

``LD_LIBRARY_PATH``
   The kernel finds a needed object, and a bare name given to :c:func:`dlopen`, among the
   objects the process has open and then in the directories of
   :kconfig:option:`CONFIG_LLEXT_DL_LIBRARY_PATH`. With
   :kconfig:option:`CONFIG_POSIX_DYNAMIC_LINKING_LD_LIBRARY_PATH` the POSIX wrapper tries the
   directories of the caller's ``LD_LIBRARY_PATH`` first, for a bare name only; this is the one
   thing the wrapper adds. Off, nothing of it is built.

Shared C library
   By default a loaded object binds ``printf()`` or ``malloc()`` to the image's copies through the
   kernel's export table, which :kconfig:option:`CONFIG_POSIX_LLEXT_SYMBOLS` fills with the POSIX
   surface. With :kconfig:option:`CONFIG_LLEXT_LIBC_SHARED` the table carries system calls and
   kernel helpers only, and two shared objects provide the rest: ``/lib/libc.so``, the picolibc
   module built position-independent with the glue of ``lib/libc/picolibc/shared``, and
   ``/lib/libposix.so``, the POSIX layer the image is configured with, linked from the same
   objects as the image's own copy and needing ``libc.so``. An executable names them in
   ``DT_NEEDED`` and every process runs its own copy-on-write instance: stdio buffers, the malloc
   arena, the environment (``environ`` and the ``getenv()`` family are ``libc.so``'s, and
   ``putenv()`` with them) and the locale are private, the text is shared. ``errno`` stays the
   thread's, reached through ``z_errno_wrap()`` from both objects and the kernel. The build
   proves that the two objects define disjoint symbols; ``clock()`` returns -1 in ``libc.so``, a
   process's processor time being out of a C library's reach.

Interpreted executables
   An executable that names the :ref:`user-mode dynamic linker <ldso>` as its program
   interpreter is relocated and bound by that linker in its own address space, through
   ``MAP_FIXED`` mappings, and the kernel linker holds its instances only as mappings, in no
   scope. The linker exports the four POSIX names and the four native ones itself, so a program's
   references bind to it, and the kernel's exports come after the process's objects in every
   lookup, as they do under the kernel linker. Thread-local storage is the linker's too: it allots
   the slots, writes an object's image into the threads that exist and leaves the kernel the image
   a new thread starts with, so a :c:func:`pthread_create` under it needs nothing more.

Memory
   The page cache keeps every page resident, so it excludes demand paging; the memory locking
   Option Groups imply :kconfig:option:`CONFIG_DEMAND_PAGING` where the architecture has it, and
   a PSE54 configuration that links dynamically sets it to ``n``. With
   :kconfig:option:`CONFIG_ZVFS_PAGE_CACHE_RETAIN` and
   :kconfig:option:`CONFIG_LLEXT_DL_RETAIN_IMAGES` an object's pages and parsed tables outlive
   its last instance, so a command run again, or a library opened again, is neither read nor
   checked again while its file is unchanged.

Without an MMU
   The kernel linker's other backing, :kconfig:option:`CONFIG_LLEXT_DL_COPIED`, reads an object
   into one allocation of the llext heap laid out as the file is, protected as two partitions of
   the process's memory domain, executable up to the first writable segment and writable from
   there. Nothing is shared between processes but the parsed file, the range marked read-only
   after relocation stays writable, there is no interpreted executable, and the protection unit's
   regions bound how many objects a process has open: several on a RISC-V PMP with sixteen
   slots; a unit that wants power-of-two regions gets the object placed with its first writable
   segment at the middle of a range twice its larger part. The POSIX layer is the same.

Thread-local storage
   An object's ``__thread`` variables get a run of the words
   :kconfig:option:`CONFIG_THREAD_LOCAL_STORAGE_SLOTS` reserves in every thread of the process,
   behind :kconfig:option:`CONFIG_LLEXT_DL_TLS`: the objects are built for the initial-exec model,
   so each reference is an offset from the thread pointer bound at open; the image reaches the
   threads that exist at the open and the ones :c:func:`pthread_create` makes afterwards; the run is
   given back at the last close when it was the last allotted, as glibc reclaims static TLS.
   Under the user-mode dynamic linker such objects are refused for now.

Not provided
   Lazy binding: ``RTLD_LAZY`` is accepted and binds at open. ``dladdr()`` and ``dlinfo()`` are
   not POSIX and are not provided.
