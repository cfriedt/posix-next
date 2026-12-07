.. _posix_option_group_dynamic_linking:

POSIX_DYNAMIC_LINKING
=====================

Enable this Option Group with :kconfig:option:`CONFIG_POSIX_DYNAMIC_LINKING`.

An object is an ELF shared object built with ``add_llext_target(TYPE SHARED)`` (see
:ref:`llext`), loaded by the kernel linker (:kconfig:option:`CONFIG_LLEXT_DL`) into the calling
process: :c:func:`dlopen` maps its segments from the file through the page cache, so every
process that has it open runs the same text pages and copies only the data pages it writes,
opens its needed objects first, binds it against the process's scope and runs its constructors.
``RTLD_LAZY`` binds at open all the same. An object is one instance per process however often it
is opened; ``RTLD_GLOBAL`` adds its symbols to the global scope, from then on; a name without a
slash is found among the objects the process has open, then in the directories of
:kconfig:option:`CONFIG_LLEXT_DL_LIBRARY_PATH`, and, with
:kconfig:option:`CONFIG_POSIX_DYNAMIC_LINKING_LD_LIBRARY_PATH`, in those of the caller's
``LD_LIBRARY_PATH`` first. :c:func:`dlopen` with a null name returns a handle on the program
itself. :c:func:`dlsym` looks a symbol up in a handle's object and the objects it needs, and the
XSI handles ``RTLD_DEFAULT`` and ``RTLD_NEXT`` name the global scope (the executable, the global
objects in load order, the kernel's exported symbols) and the objects loaded after the caller's.
:c:func:`dlclose` drops a reference and, with the last one, runs the destructors of the object and
of the needed objects that go with it, the newest first, before unmapping them. :c:func:`dlerror`
returns the text of the thread's last failure once; it stays pending through calls that succeed,
as the standard has it. The limits are the kernel linker's:
:kconfig:option:`CONFIG_LLEXT_DL_MAX_PER_PROCESS` objects open in one process,
:kconfig:option:`CONFIG_LLEXT_DL_MAX_DEPTH` for a chain of needed objects and
:kconfig:option:`CONFIG_LLEXT_DL_PATH_MAX` for a path. A process started through the
:ref:`user-mode dynamic linker <ldso>` binds the four functions to the linker itself. See
:ref:`posix_dynamic_linking_design` for the layers underneath.

.. csv-table:: POSIX_DYNAMIC_LINKING
   :header: API, Supported
   :widths: 50,10

    :c:func:`dlclose`,yes
    :c:func:`dlerror`,yes
    :c:func:`dlopen`,yes
    :c:func:`dlsym`,yes

Please refer to `Subprofiling Considerations <https://pubs.opengroup.org/onlinepubs/9699919799/xrat/V4_subprofiles.html>`_ for details on the ``POSIX_DYNAMIC_LINKING`` Option
Group.

.. doxygengroup:: posix_option_group_dynamic_linking
   :project: posix
