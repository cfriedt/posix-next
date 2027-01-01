.. zephyr:code-sample:: posix-toybox
   :name: toybox

   Run toybox commands as processes exec'd from an ext2 file system.

Overview
********

This sample runs `toybox`_, a multi-call binary providing the standard command line utilities, on
Zephyr. Toybox is built by the toybox module as a position-independent shared object with its
default command set, less the commands that need Linux kernel interfaces Zephyr does not have
(``zephyr/toybox.frag`` in the toybox module lists them), installed into an ext2 file system on a
RAM disk as ``/bin/toybox`` with a ``/bin`` symlink for every command, and then run with the
standard POSIX process API: :c:func:`posix_spawn` and :c:func:`waitpid`. Toybox dispatches on
the name it was invoked by, so each command is available under its own name. Every command
runs as a user-mode process in a memory domain of its own, with C library state of its own.

The image is a shared object the kernel maps from the file (:kconfig:option:`CONFIG_LLEXT_DL`):
every process runs the same text pages and copies only the data pages it writes, and the pages
and parsed tables of an image stay cached past the last process running it
(:kconfig:option:`CONFIG_ZVFS_PAGE_CACHE_RETAIN`,
:kconfig:option:`CONFIG_LLEXT_DL_RETAIN_IMAGES`), so a command run again is neither read nor
relocated from scratch. In the default configuration the kernel linker binds the image to the
kernel's exported symbols; with :kconfig:option:`CONFIG_SAMPLE_TOYBOX_DYNAMIC` (the ``dynamic``
scenarios) the image names ``/lib/ld.so`` as its program interpreter and the
:ref:`dynamic linker in user mode <ldso>`, built by the sample and installed there, maps and
binds it in the process's own address space. The ``measure`` scenarios run ``/bin/true`` fifty
times before the tour and print what the first run and the warm runs cost, and the free page
frames before and after: the kept image's pages are the difference. On ``qemu_riscv64`` and
``qemu_cortex_a53`` under QEMU a warm run takes about a third of what the relocatable object
(:kconfig:option:`CONFIG_TOYBOX_IMAGE_RELOCATABLE`, copied and relocated for every process) did.
The clock starts at the time the image was built (``SOURCE_DATE_EPOCH``, when set), so ``date``
and the times of the files in the root file system show the build date rather than 1970.
With :kconfig:option:`CONFIG_SAMPLE_TOYBOX_PROC_CONFIG`, the default, the build's configuration is in
``/proc/config.gz``, gzip-compressed as Linux keeps it, so ``zcat /proc/config.gz`` prints the
``.config`` the image was built with.

Where the architecture duplicates address spaces (``CONFIG_ARCH_HAS_PROCESS_VM``: the 64-bit
qemu targets), ``CONFIG_SAMPLE_TOYBOX_FORK`` is on by default and toysh :c:func:`fork`\ s: every
command runs in a forked child without loading the image again, subshells, command substitution
and ``timeout`` work, and a command that misbehaves dies alone. The ``spawn`` scenario builds the
sample without it, as a platform without :c:func:`fork` would. ``/bin/fault``, a small image built
beside toybox, stores through a null pointer; the shell reports the signal and goes on. The shell
leads the console's foreground process group, so Ctrl-C interrupts the command it runs:

.. code-block:: console

   $ fault; echo $?
   fault: storing through a null pointer
   139
   $ timeout -s SEGV 1 sleep 10; echo $?
   124

With :kconfig:option:`CONFIG_SAMPLE_TOYBOX_LIBC_SHARED` (the ``libc`` scenarios) the C library
and the POSIX layer are shared objects of their own, ``/lib/libc.so`` and ``/lib/libposix.so``,
that toybox names in ``DT_NEEDED`` and every process maps like the image, so the kernel exports
system calls and kernel helpers only. ``/bin/ldd``, a second small image, lists the shared
objects a program needs and where the loader finds each on
:kconfig:option:`CONFIG_LLEXT_DL_LIBRARY_PATH`, without running the program:

.. code-block:: console

   $ ldd /bin/toybox
           libposix.so => /lib/libposix.so
           libc.so => /lib/libc.so

A build is a closed world, so what toybox, ``fault`` and ``ldd`` do not import from the two
libraries is dead weight: ``west build -t prune`` relinks the libraries down to the names their
users import and rebuilds the image on the result, printing the sizes before and after
(``scripts/build/llext_unused_support.py`` in the Zephyr tree, which also reports the unused exports and system calls of any build directory). With :kconfig:option:`CONFIG_SAMPLE_TOYBOX_EXPORT_ALLOW`, on by default
there, the image itself exports and dispatches only what ``export-allow.txt`` beside this file
lists: what the programs and libraries import, and the system calls the image's own code can
make from user mode, both derived from a build by the same script (``--allowlist``). The
``libc.unused`` scenario fails the build if an object's unused exports outgrow
``unused-exports.json`` beside this file, or if an object imports a name the image no longer
provides; regenerate the files from the report when a change means to add exports.

The image is on qemu's user-mode network, which needs no setup on the host: the virtual
gateway reaches the host's network and its DNS forwarders ask the host's resolver, so
``ping``, ``wget`` and ``nc`` work by name from the shell wherever the host can resolve and
reach the name. The services the image runs on are the defaults of ``Kconfig.common``, which
the Linux toybox sample (``samples/subsys/kcl/toybox``) sources too; a board's ``.conf``
overrides any of them. User-mode processes default on where the board has an MMU;
``mps2/an385`` has none, so its commands run in kernel mode, and with no network device its
tour stops at the loopback. The in-browser bundle runs the same image on a QEMU without a
network backend, so there the network is up but reaches nothing: names do not resolve and
pings past loopback time out.

Building and Running
********************

.. zephyr-app-commands::
   :zephyr-app: samples/posix/toybox
   :board: qemu_riscv64
   :goals: run
   :compact:

Try it in your browser
**********************

.. web-demo::
   :button: Run toybox on Zephyr in your browser

   The ``qemu_riscv64`` build of this sample with :kconfig:option:`CONFIG_SAMPLE_TOYBOX_TOUR`
   disabled, so that it boots straight into the shell, running under `QEMU compiled to
   WebAssembly <https://github.com/ktock/qemu-wasm>`_. Everything runs in your browser; the
   download is about 6 MB. ``scripts/web-demo`` in the posix-next repository builds the bundle
   from this sample's build directory.

.. _toybox: https://landley.net/toybox/
