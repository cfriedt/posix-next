.. _posix_option_group_xsi_device_io:

XSI_DEVICE_IO
=============

Enable this option group with :kconfig:option:`CONFIG_XSI_DEVICE_IO`.

.. csv-table:: XSI_DEVICE_IO
   :header: API, Supported
   :widths: 50,10

    :c:func:`fmtmsg`,yes
    :c:func:`readv`,yes
    :c:func:`writev`,yes

:c:func:`readv` and :c:func:`writev` move at most ``IOV_MAX`` elements, the value
:c:func:`sysconf` reports for ``_SC_IOV_MAX`` (:kconfig:option:`CONFIG_ZVFS_IOV_MAX`, 16 by
default), as one transfer: a pipe or a datagram socket sees a single read or write. The standard
error stream is the system console, so :c:func:`fmtmsg` makes one display for ``MM_PRINT`` and
``MM_CONSOLE`` alike.

.. doxygengroup:: posix_option_group_xsi_device_io
   :project: posix
