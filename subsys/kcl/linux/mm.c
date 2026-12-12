/*
 * Copyright (c) 2026, Friedt Professional Engineering Services, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Memory: the program break grows into the area reserved after the
 * executable's data; mappings are the page cache's, through zvfs_mmap() and
 * its family, with the Linux flags translated. A file mapping shares the
 * file's pages, a private one copies a page when it is written, a shared
 * writable one is written back by zvfs, MAP_FIXED replaces what the process
 * had at the address, and a fork copies every mapping with the address space.
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/zvfs.h>

#include "kcl_linux.h"

LOG_MODULE_DECLARE(kcl_linux, CONFIG_KCL_LINUX_LOG_LEVEL);

#define PAGE ZKCL_LINUX_PAGE_SIZE

#define PROT_READ  0x1
#define PROT_WRITE 0x2
#define PROT_EXEC  0x4

#define MAP_SHARED          0x01
#define MAP_PRIVATE         0x02
#define MAP_FIXED           0x10
#define MAP_ANONYMOUS       0x20
#define MAP_DENYWRITE       0x800
#define MAP_NORESERVE       0x4000
#define MAP_POPULATE        0x8000
#define MAP_STACK           0x20000
#define MAP_FIXED_NOREPLACE 0x100000
/* flags with no effect here: a Linux program may pass them freely */
#define MAP_IGNORED (MAP_DENYWRITE | MAP_NORESERVE | MAP_POPULATE | MAP_STACK)

#define MS_ASYNC      1
#define MS_INVALIDATE 2
#define MS_SYNC       4

ZKCL_LINUX_IMPL(brk)(unsigned long brk)
{
	struct zkcl_linux_process *p = zkcl_linux_current();

	if (p == NULL) {
		return -ENOMEM;
	}
	if ((brk >= p->brk_start) && (brk <= p->brk_end)) {
		p->brk = brk;
	}
	LOG_DBG("brk(%lx) -> %lx [%lx, %lx)", brk, (unsigned long)p->brk,
		(unsigned long)p->brk_start, (unsigned long)p->brk_end);

	return p->brk;
}

/* the Linux protection bits are zvfs's */
static int zvfs_prot(unsigned long prot)
{
	return (int)(prot & (PROT_READ | PROT_WRITE | PROT_EXEC));
}

ZKCL_LINUX_IMPL(mmap)(unsigned long addr, unsigned long len, unsigned long prot,
		      unsigned long flags, unsigned long fd, unsigned long off)
{
	const bool anon = (flags & MAP_ANONYMOUS) != 0UL;
	const bool fixed = (flags & (MAP_FIXED | MAP_FIXED_NOREPLACE)) != 0UL;
	void *at = (void *)addr;
	int zflags = 0;

	const unsigned long prots = PROT_READ | PROT_WRITE | PROT_EXEC;
	const unsigned long known = MAP_SHARED | MAP_PRIVATE | MAP_FIXED | MAP_FIXED_NOREPLACE |
				    MAP_ANONYMOUS | MAP_IGNORED;

	if ((len == 0UL) || ((prot & ~prots) != 0UL) || ((flags & ~known) != 0UL)) {
		return -EINVAL;
	}
	if (((flags & MAP_SHARED) != 0UL) == ((flags & MAP_PRIVATE) != 0UL)) {
		return -EINVAL;
	}
	if (fixed && !IS_ENABLED(CONFIG_ZVFS_MMAP_FIXED)) {
		return -ENOTSUP;
	}
	zflags |= ((flags & MAP_SHARED) != 0UL) ? ZVFS_MAP_SHARED : ZVFS_MAP_PRIVATE;
	zflags |= anon ? ZVFS_MAP_ANONYMOUS : 0;
	zflags |= fixed ? ZVFS_MAP_FIXED : 0;
	if (anon) {
		fd = (unsigned long)-1;
	} else if ((int)fd < 0) {
		return -EBADF;
	}
	if (zvfs_mmap(ROUND_UP(len, PAGE), zvfs_prot(prot), zflags, (int)fd, off, &at) != 0) {
		LOG_DBG("mmap(%lx, %lu, %lx, %lx, %d, %lu): %d", addr, len, prot, flags, (int)fd,
			off, errno);
		return -errno;
	}
	LOG_DBG("mmap(%lu bytes, prot %lx, flags %lx, fd %d) -> %p", len, prot, flags, (int)fd, at);

	return (long)at;
}

ZKCL_LINUX_IMPL(munmap)(unsigned long addr, size_t len)
{
	if (zvfs_munmap((void *)addr, ROUND_UP(len, PAGE)) != 0) {
		return -errno;
	}

	return 0;
}

ZKCL_LINUX_IMPL(msync)(unsigned long start, size_t len, int flags)
{
	int zflags = 0;

	if ((flags & ~(MS_ASYNC | MS_INVALIDATE | MS_SYNC)) != 0) {
		return -EINVAL;
	}
	zflags |= ((flags & MS_SYNC) != 0) ? ZVFS_MS_SYNC : ZVFS_MS_ASYNC;
	zflags |= ((flags & MS_INVALIDATE) != 0) ? ZVFS_MS_INVALIDATE : 0;
	if (zvfs_msync((void *)start, len, zflags) != 0) {
		return -errno;
	}

	return 0;
}

/* [start, start + len) is memory the loader gave the process: image, interpreter or stack */
static bool loaded_range(const struct zkcl_linux_process *p, uintptr_t start, size_t len)
{
	const uintptr_t end = start + len;
	const uintptr_t image = (uintptr_t)p->image->mem;
	const uintptr_t stack = (uintptr_t)p->stack;

	if (end < start) {
		return false;
	}
	if ((start >= image) && (end <= image + p->image->size)) {
		return true;
	}
	if ((start >= stack) && (end <= stack + p->stack_size)) {
		return true;
	}
	if (p->interp != NULL) {
		const uintptr_t interp = (uintptr_t)p->interp->mem;

		if ((start >= interp) && (end <= interp + p->interp->size)) {
			return true;
		}
	}

	return false;
}

ZKCL_LINUX_IMPL(mprotect)(unsigned long start, size_t len, unsigned long prot)
{
	struct zkcl_linux_process *p = zkcl_linux_current();

	if ((p == NULL) || ((prot & ~(unsigned long)(PROT_READ | PROT_WRITE | PROT_EXEC)) != 0UL)) {
		return -EINVAL;
	}
	if ((start & (PAGE - 1)) != 0UL) {
		return -EINVAL;
	}
	len = ROUND_UP(len, PAGE);
	if (loaded_range(p, start, len)) {
		/* the loader's own memory keeps the access it was given */
		return 0;
	}
	if (zvfs_mprotect((void *)start, len, zvfs_prot(prot)) != 0) {
		return -errno;
	}

	return 0;
}

ZKCL_LINUX_IMPL(madvise)(unsigned long start, size_t len, int behavior)
{
	ARG_UNUSED(start);
	ARG_UNUSED(len);
	ARG_UNUSED(behavior);

	return 0;
}
