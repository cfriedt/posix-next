.. _posix_option_group_xsi_threads_ext:

XSI_THREADS_EXT
===============

The ``XSI_THREADS_EXT`` option group of POSIX.1-2008 (Issue 7) provides thread concurrency
hints.

Enable this option group with :kconfig:option:`CONFIG_XSI_THREADS_EXT`.

This is an Issue 7 legacy group. Issue 8 has no ``XSI_THREADS_EXT`` unit: the guard size
attributes are part of :ref:`POSIX_THREADS_EXT <posix_option_group_posix_threads_ext>` and
:c:func:`pthread_getconcurrency` and :c:func:`pthread_setconcurrency` were removed from the
standard. The group is kept for applications written to Issue 7; no profile lists it.

Combined stack address and size control is provided by
:ref:`pthread_attr_getstack() <posix_option_thread_attr_stackaddr>` and
:ref:`pthread_attr_setstack() <posix_option_thread_attr_stackaddr>` when both
:ref:`_POSIX_THREAD_ATTR_STACKADDR <posix_option_thread_attr_stackaddr>` and
:ref:`_POSIX_THREAD_ATTR_STACKSIZE <posix_option_thread_attr_stacksize>` are
enabled.

.. csv-table:: XSI_THREADS_EXT
   :header: API, Supported
   :widths: 50,10

    :c:func:`pthread_getconcurrency`,yes
    :c:func:`pthread_setconcurrency`,yes

.. doxygengroup:: posix_option_group_xsi_threads_ext
   :project: posix
