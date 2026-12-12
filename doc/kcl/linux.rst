.. _kcl_linux:

Linux
#####

The Linux layer (:kconfig:option:`CONFIG_KCL_LINUX`) makes every Linux system
call of the architecture a system call of the Zephyr image, at its Linux
number. Zephyr already invokes system calls the way Linux does on x86_64
(``syscall``), AArch64 (``svc``) and RISC-V (``ecall``), so a user-mode thread
executing Linux binary code has its system calls dispatched to the layer
without any change to the trap path. Calls the layer does not provide fail
with ``ENOSYS``.

Architectures
*************

A Linux program owns the thread-pointer register in user mode (``fs`` base,
``tpidr_el0``, ``tp``) while the kernel keeps its own TLS base per thread:
:kconfig:option:`CONFIG_USER_THREAD_POINTER` switches the register on every
transition between user and kernel mode. Where Linux's system call convention
differs from Zephyr's, :kconfig:option:`CONFIG_USER_SYSCALL_ABI` lets the
layer switch a thread to it as it enters the executable: on RISC-V the number
is in ``a7`` rather than ``t0`` (and ``gp`` is the program's too), on ARM64 the
trap is ``svc #0``. On x86_64 the two conventions coincide. The forked child
of a Linux process inherits both settings.

System calls
************

The layer's system calls are named ``zkcl_linux_syscall_<name>()`` after the
Linux system call, with the prototype of the Linux kernel's implementation:
Linux types become ``zkcl_linux_*`` types of
:file:`include/zephyr/kcl/linux/types.h`. Their numbers are pinned with
``zephyr_syscall_reserve()``: :file:`scripts/build/gen_syscalls.py` gives the
listed calls their Linux numbers and packs Zephyr's own system calls into the
IDs left over.

:file:`subsys/kcl/linux/syscalls.json` holds every call's prototype and its
number on each architecture, rebuilt by
:file:`subsys/kcl/linux/gen_linux_syscalls.py` from the
`system-calls <https://github.com/hrw/syscalls-table>`_ package and a Linux
source tree; the build generates the architecture's declarations, number table
and verifiers from it at configure time.
Implementations, ``z_impl_zkcl_linux_syscall_<name>()``, call the virtual file
system, the process layer and the kernel, validate the executable's pointers
themselves, and return the C library's errno numbers, which the verifier
renumbers to Linux's.

Every call the layer implements has an option of its own,
``CONFIG_KCL_LINUX_SYSCALL_<NAME>`` (:file:`subsys/kcl/linux/Kconfig.syscalls`),
on by default and depending on the Zephyr service the implementation is built
on: :kconfig:option:`CONFIG_KCL_LINUX` *implies* those services rather than
selecting them, so all are on by default and any one, or any single call, can
be switched off, which drops its implementation from the image; the call then
fails with ENOSYS like one the layer never had. The file system features the
calls rely on, symbolic links and FIFO special files
(:kconfig:option:`CONFIG_FILE_SYSTEM_SYMLINKS`,
:kconfig:option:`CONFIG_FILE_SYSTEM_FIFOS`), are implied the same way.

Executables
***********

With :kconfig:option:`CONFIG_KCL_LINUX_EXEC`, :c:func:`sys_exec_load` loads
static Linux executables: position-independent (``-static-pie``) ELF images
without an interpreter. Their segments are mapped from the file through the
page cache (:kconfig:option:`CONFIG_ZVFS_PAGE_CACHE`) with the segment's access,
followed by an area for ``brk()`` and a stack: every process running the
executable shares its read-only pages, a process copies only the pages it
writes, as the program's start code does when it relocates itself, and with
:kconfig:option:`CONFIG_ZVFS_PAGE_CACHE_RETAIN` the pages stay cached between
runs, so a command run again is not read again. The ``brk()`` area follows the
data as zeros. A mapping is whole pages of one segment, so an executable two of
whose segments share a page is refused with ``ENOEXEC``; toolchains align
segments to the page size by default. The loader needs per-domain page remapping
(:kconfig:option:`CONFIG_ARCH_HAS_MEM_PAGE_REMAP`), which on x86 means
:kconfig:option:`CONFIG_X86_KPTI` off.

With :kconfig:option:`CONFIG_MEM_USER_REGION` the image lies in the user
region, where its addresses are the process's own, and
:kconfig:option:`CONFIG_KCL_LINUX_EXEC_FIXED` then accepts executables linked
at a fixed address (``ET_EXEC``: ``-static`` without ``-static-pie``,
``-no-pie``, Go's default), placed at their link addresses; two processes may
run the same one at once, and a Linux ``execve()`` of one over a running image
at the same addresses drops the running image first, so a failure past that
point ends the process, as on Linux. The toolchain's default text address
(0x400000 on x86_64 and AArch64, 0x10000 on RISC-V) must lie in the region: on
``qemu_x86_64`` RAM begins at 0 and the kernel is identity mapped, so the
samples move the kernel up inside RAM (:kconfig:option:`CONFIG_SRAM_OFFSET` and
:kconfig:option:`CONFIG_KERNEL_VM_OFFSET` at 64 MiB, 128 MiB of RAM in
:file:`boards/qemu_x86_64.overlay`) and give the region the memory below it,
whose page frames stay ordinary free frames; the build refuses the option when
the default address is outside the region. Any board whose RAM window contains
that address needs the same fragment. Linking the kernel in the upper half of
the address space, as Linux does, would free the whole lower half on every
board without moving RAM, at the cost of a kernel code model change and a
non-identity boot path on x86_64; nothing else needs it, so it was not done.
A running executable is held against writers as a native image is
(:kconfig:option:`CONFIG_ZVFS_TEXT_BUSY`, which the layer implies): opening it
for writing or truncating it fails with ``ETXTBSY``, and so does running a file
some descriptor has open for writing, ``execve()`` from a Linux program
included. The leader builds the initial stack as Linux
does, with the argument, environment and auxiliary vectors, and enters the
executable in user mode. Any process creation over :c:func:`sys_exec_load`,
:c:func:`posix_spawn` and :c:func:`execve` included, therefore takes Linux
executables like any other image. The layer depends on no POSIX option: it
selects the kernel, ``sys_`` and ZVFS services it is built on.

With :kconfig:option:`CONFIG_KCL_LINUX_EXEC_DYNAMIC` an executable with an
interpreter runs too: the loader it names, the C library's
``ld-linux-x86-64.so.2`` on x86_64, is placed from the file system like a
second position-independent image and entered with ``AT_BASE`` its load
address and ``AT_ENTRY`` the program's; it then maps the shared libraries
itself, so the image must hold them at their Linux paths (the hello sample's
``dynamic`` scenario carries the host's loader and ``libc.so.6``).

``mmap()`` and its family are the page cache's own: a file mapping shares the
file's pages, a private one copies a page when it is written, a shared
writable one is written back, ``MAP_FIXED`` replaces whatever the process had
at the address, as a dynamic loader lays a library's segments over its first
one, ``munmap()`` may take part of a mapping, and a fork copies every mapping
with the address space. Each mapping is a partition of the process's domain;
the samples set :kconfig:option:`CONFIG_MAX_DOMAIN_PARTITIONS` to 32.
``mprotect()`` changes the access of mapped regions and leaves the loader's
own memory, the executable's segments and the stack, as it was given.

A Linux executable runs its own thread-local storage: on x86_64 the FS base it
sets with ``arch_prctl()`` is switched in on every return to user mode and the
kernel's own TLS base on every entry (:kconfig:option:`CONFIG_USER_THREAD_POINTER`).

Tracing
*******

The generated verifiers wrap every implementation in the tracing subsystem's
system call hooks, so :kconfig:option:`CONFIG_TRACING_SYSCALL` records a Linux
process's calls like Zephyr's own. With :kconfig:option:`CONFIG_TRACING_USER`
an application implements ``sys_trace_syscall_enter_user()`` and
``sys_trace_syscall_exit_user()``; the kcl/hello sample logs them and
:file:`scripts/linux_syscall_graph.py` draws the sequence as a graph.

Limitations
***********

* Fixed-address (``ET_EXEC``) and dynamically linked executables are refused.
* Sockets are the network stack's; the address families and address
  structures are converted, and a Linux ICMP datagram ("ping") socket is
  emulated on a raw ICMP socket.
* ``mmap()`` provides anonymous private memory and copies of files: a file
  mapping is read into memory when it is made, and a shared writable one is
  written back through its descriptor at ``munmap()`` and ``msync()`` while
  that descriptor still names the file; ``mprotect()`` is accepted without
  effect.
* ``fork()``, ``vfork()`` and the fork flavour of ``clone()`` create a child
  with a copy of the address space (:kconfig:option:`CONFIG_PROCESS_VM`);
  threads and ``execve()`` from a Linux process are not provided yet, and the
  child's tid pointers of ``clone()`` are not written.
* ``mknod()`` creates FIFOs and regular files; there are no device or socket
  nodes to create, so those requests fail with ``EPERM``.
* Signals 1 to 31 share the kernel's numbers: the signal mask and the default
  and ignore dispositions are the kernel's, so ``kill()`` ends a process with a
  wait status that names the signal, but a handler installed by the process is
  never called and a signal it handles is dropped. ``futex()`` provides the
  wait and wake operations of a single-threaded process.
* The console is the terminal: the canonical, echo and CR-to-NL input modes of
  ``termios`` reach it and ``poll()`` waits on it, so full-screen programs run;
  its size is reported as 80 by 24.
* x86_64, aarch64 and riscv64 run Linux executables; the generated tables
  also exist for riscv32, arm and i386, whose entry paths are not done.

API Reference
*************

.. doxygengroup:: kcl_linux
