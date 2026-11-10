.. _posix_option_group_xsi_file_system:

XSI_FILE_SYSTEM
===============

Enable this option group with :kconfig:option:`CONFIG_XSI_FILE_SYSTEM`.

.. csv-table:: XSI_FILE_SYSTEM
   :header: API, Supported
   :widths: 50,10

    :c:func:`basename`,yes
    :c:func:`dirname`,yes
    :c:func:`ftw`,yes
    :c:func:`lockf`,yes
    :c:func:`mknod`,yes
    :c:func:`nftw`,yes
    :c:func:`realpath`,yes
    :c:func:`seekdir`,yes
    :c:func:`sync`,yes
    :c:func:`telldir`,yes
    :c:func:`tempnam`,yes

:c:func:`mknod` makes FIFOs (:kconfig:option:`CONFIG_FILE_SYSTEM_FIFOS`, which the group implies),
character special files (:kconfig:option:`CONFIG_FILE_SYSTEM_DEVICES`, implied too) and regular
files; any other type is refused with ``EINVAL``. A character special file names a device by
Linux's numbers, and an open of it reaches the device: ``/dev/null`` (1, 3), ``/dev/zero`` (1, 5),
``/dev/full`` (1, 7), ``/dev/tty`` (5, 0) and ``/dev/console`` (5, 1), whose nodes an application
creates at startup with ``zvfs_mkdevs()``. :c:func:`sync` writes back every open file
description; data held only by a memory
mapping is written back by :c:func:`msync`. A position from :c:func:`telldir` is the count of
entries read since the stream was opened or rewound.
:c:func:`lockf` takes the write locks of :c:func:`fcntl`, which are process-wide: a region the
caller already holds never conflicts, so ``F_TEST`` reports only other processes' locks.

.. doxygengroup:: posix_option_group_xsi_file_system
   :project: posix
