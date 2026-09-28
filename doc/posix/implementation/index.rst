.. _posix_details:

Implementation Details
######################

In many ways, Zephyr provides support like any POSIX OS; API bindings are provided in the C
programming language, POSIX headers are available in the standard include path, when configured.

Unlike other multi-purpose POSIX operating systems

- Zephyr is not "a POSIX OS". The Zephyr kernel was not designed around the POSIX standard, and
  POSIX support is an opt-in feature
- Zephyr apps are not linked separately, nor do they execute as subprocesses
- Zephyr, libraries, and application code are compiled and linked together, running similarly to
  a single-process application, in a single (possibly virtual) address space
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

.. _posix_pending_corrections:

Pending corrections
===================

Three functions the tables claim deviate from POSIX until corrected:

- :c:func:`clock_nanosleep` fails with ``-1`` and ``errno``, like :c:func:`nanosleep`, where
  POSIX has it return the error number :ref:`†<posix_undefined_behaviour>`.
- :c:func:`pselect` ignores its signal mask: the wait runs under the caller's mask
  :ref:`†<posix_undefined_behaviour>`.
- :c:func:`sem_wait` and :c:func:`sem_timedwait` are not interruptible: a signal does not end
  their wait, and its handler runs once they return :ref:`†<posix_undefined_behaviour>`.

Organization and Source Layout of POSIX Options and Option Groups
=================================================================

IEEE Std 1003.1 defines POSIX
`Options <https://pubs.opengroup.org/onlinepubs/9699919799/basedefs/V1_chap02.html#tag_02_01_03>`_
and
`Subprofiling Option Groups <https://pubs.opengroup.org/onlinepubs/9699919799/xrat/V4_subprofiles.html>`_
separately. Zephyr usually maps each standard Option Group to a directory under

- ``lib/posix/``
  - for groups such as C extensions that generally do not require OS involvement, and
- ``lib/posix/options``
  - for features that generally do require OS involvement.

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
``lib/posix/options/``.

The general rule is that Option Groups will *always* have an associated Kconfig option and *some*
Options (but not all) have an associated Kconfig option in Zephyr. The latter is mostly for
maintainability.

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

.. _posix_implementation_signals:

Signal Implementation Details
=============================

The :ref:`POSIX_SIGNALS <posix_option_group_signals>` option group is implemented on top of the
kernel signal API (``k_sig_*``). Zephyr does not yet conventionally support interrupted or
restarted system calls. As a result, signals are delivered to a thread on its return from a
system call, so a thread that never enters the kernel does not run a signal handler
:ref:`†<posix_undefined_behaviour>`.

.. note::
    Efforts to support the standard behaviour (interrupting blocking system calls, with
    ``EINTR`` and optional restart semantics) are underway.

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

Zephyr does not support processes, which shapes the implementation in several ways:

No processes
   Zephyr has a single process, so a ``pid_t`` is either the value returned by :c:func:`getpid`,
   which names the calling thread, or the ``pthread_t`` of a specific thread. Sending a signal to
   a process group is not supported and fails with ``ESRCH``.

Dispositions are per-thread
   POSIX associates a signal action with the process, but the kernel action database is keyed by
   (signal, thread), so an action installed by one thread is not in force for another. A thread
   that needs to catch a signal must install the action itself.

Kernel threads block all signals by default
   A kernel thread must opt in to signal delivery, with :c:func:`sigprocmask` or
   ``pthread_sigmask()``, before any signal can be delivered to it. User-mode threads start with
   no signals blocked, in line with the POSIX specification.

A fault taken in user mode is a signal
   With :kconfig:option:`CONFIG_SIGNAL_FAULT` (arm64, Cortex-M, riscv and x86), a memory,
   instruction or arithmetic fault a user thread takes generates ``SIGSEGV``, ``SIGBUS``,
   ``SIGILL``, ``SIGFPE`` or ``SIGTRAP`` for that thread, with ``si_code`` and ``si_addr`` as Linux
   reports them. The thread resumes in a stub that touches no stack and enters the kernel, so a
   stack overflow reaches it too, and a handler the thread can take runs through the normal
   trampoline. When the signal is blocked, ignored or at its default action, or the fault happened
   inside a handler, the thread ends with the signal. Nothing of the faulting context is saved: a
   handler that returns ends the thread the same way, and one that means to continue leaves by
   ``siglongjmp()``. A fault taken in kernel mode keeps the fatal error path. RISC-V has no
   arithmetic traps and never generates ``SIGFPE``.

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

.. _posix_barriers_design:

Barriers
========

:ref:`POSIX_BARRIERS <posix_option_group_barriers>` is implemented, but a barrier only works for
one cycle, and the † on :c:func:`pthread_barrier_wait` in the option, conformance and profile
tables records that. The behaviour is kept here so it can be corrected deliberately.

:c:func:`pthread_barrier_wait`
   Arrivals are counted under the barrier's mutex. The last arrival resets the count, returns
   ``PTHREAD_BARRIER_SERIAL_THREAD`` and signals one waiter; each waiter wakes, sees the count
   back at zero, and signals the next one on its way out. The chain breaks as soon as a thread
   that has already returned enters the barrier again for the next cycle before every waiter of
   the previous cycle has run: its arrival makes the count non-zero again, the remaining waiters
   go back to sleep without passing the signal on, and they never wake. POSIX requires that a
   barrier can be reused by the same threads immediately after a successful return, so a barrier
   used in a loop deadlocks (upstream issue #118999).

.. _posix_rw_locks_design:

Reader-writer locks
===================

:ref:`POSIX_RW_LOCKS <posix_option_group_rw_locks>` is implemented over semaphores, but a read
unlock can hand the writer gate back while a reader still holds the lock, and the † on
:c:func:`pthread_rwlock_unlock` in the option, conformance and profile tables records that.

:c:func:`pthread_rwlock_unlock`
   Readers share a writer gate: the first reader takes it and the last reader gives it back. The
   last reader decides that it is the last one and gives the gate back in two separate steps,
   and a reader that arrives between them finds the gate still taken, does not wait for it, and
   proceeds as if it held it. The departing reader then gives the gate back, and a writer takes
   it and runs beside the new reader (upstream issue #104908). The window is a few instructions
   wide, so it is rarely hit, but the exclusion the lock exists to provide is not guaranteed.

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

Message Queue Notification
==========================

:c:func:`mq_notify` supports ``SIGEV_NONE``, ``SIGEV_SIGNAL``, ``SIGEV_THREAD``, and (under
``_GNU_SOURCE``) Linux's ``SIGEV_THREAD_ID`` extension (carrying a ``pthread_t`` rather than
Linux's kernel thread ID), dispatched through the same sigevent machinery as POSIX timers. The registration stores a copy of the caller's
``struct sigevent`` (caller-owned attributes are never modified), fires exactly once when the
queue transitions from empty to non-empty, and is consumed before dispatch. ``SIGEV_SIGNAL``
targets the registering thread until Zephyr gains process support. The delivered ``si_code``
is ``SI_QUEUE`` rather than ``SI_MESGQ``, a documented limitation until the kernel records a
message-queue-specific code.

.. _posix_mapped_files_design:

Memory-Mapped Files
===================

The :ref:`POSIX_MAPPED_FILES <posix_option_group_mapped_files>` and
:ref:`POSIX_MEMORY_PROTECTION <posix_option_group_memory_protection>` option groups and the
:ref:`_POSIX_SHARED_MEMORY_OBJECTS <posix_option_shared_memory_objects>` option are present in
name but their implementation is a placeholder, and the † markers on their entries in the
option, conformance and profile tables reflect that. The current behaviour and its
shortcomings are recorded here so they can be corrected deliberately rather than discovered.

:c:func:`mmap`
   Anonymous mappings call ``k_mem_map()`` directly: there is no system call, so a user thread
   calling :c:func:`mmap` faults. ``MAP_FIXED`` treats ``addr`` as a *physical* address and maps
   it with ``k_mem_map_phys_bare()``, which is not what POSIX means by fixed placement and lets
   any caller map arbitrary physical memory. A file descriptor is handed to ``ZFD_IOCTL_MMAP``,
   which only shared memory objects implement, so mapping a regular file fails; descriptor 0 is
   rejected outright. Without an MMU every mapping fails with ``ENOTSUP``. File contents are
   never read into a mapping and modifications are never written to a file.

:c:func:`msync`
   A no-op that returns 0. Nothing is written back, whatever the flags.

:c:func:`munmap`
   No record of mappings exists, so the call unmaps whatever address it is given, provided a
   physical page stands behind it, including memory :c:func:`mmap` never mapped.

:c:func:`mprotect`
   Fails with ``ENOSYS``.

:c:func:`shm_open`, :c:func:`shm_unlink`
   Shared memory objects are built in the POSIX library from file-descriptor table internals
   (``zvfs_reserve_fd()``, the kernel heap, a kernel mutex taken by the caller), so neither
   function can be called from user mode and their tests skip under
   :kconfig:option:`CONFIG_USERSPACE`. Names are compared by a 32-bit hash, so two distinct
   names can collide. After :c:func:`shm_unlink` the name stays reserved: reopening it fails
   with ``EACCES`` instead of creating a new object as POSIX requires. An object is sized once
   by :c:func:`ftruncate`; :c:func:`mmap` of an object hands out the kernel's own address,
   which a user thread cannot reach, and without an MMU fails with ``ENOTSUP``.

Protection
   Page protection is fixed at creation from the ``k_mem_map()`` flags and is never enforced
   for user threads, which cannot reach the pages at all: they are absent from the memory
   domains, so the shared memory object tests skip under :kconfig:option:`CONFIG_USERSPACE`.

Lifetime
   Mappings belong to no one. Nothing is released when the creating thread exits.
