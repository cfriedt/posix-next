/*
 * Copyright (c) 2026, Friedt Professional Engineering Services, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/internal/syscall_handler.h>
#include <zephyr/kcl/linux/exec.h>
#include <zephyr/kernel.h>
#include <zephyr/llext/elf.h>
#include <zephyr/logging/log.h>
#include <zephyr/random/random.h>
#include <zephyr/sys/process.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/zvfs.h>
#include <zephyr/sys/internal/fdtable_priv.h>

#include "kcl_linux.h"
#include <kernel_internal.h>
#include <mmu.h>

LOG_MODULE_REGISTER(kcl_linux, CONFIG_KCL_LINUX_LOG_LEVEL);

#if defined(CONFIG_X86_64)
#define ZKCL_LINUX_EM EM_X86_64
#elif defined(CONFIG_X86)
#define ZKCL_LINUX_EM EM_386
#elif defined(CONFIG_ARM64)
#define ZKCL_LINUX_EM EM_AARCH64
#elif defined(CONFIG_ARM)
#define ZKCL_LINUX_EM EM_ARM
#elif defined(CONFIG_RISCV)
#define ZKCL_LINUX_EM EM_RISCV
#endif

/* the program header as the ELF specification lays it out (llext's differs) */
#if defined(CONFIG_64BIT)
struct elf_phdr {
	uint32_t p_type;
	uint32_t p_flags;
	uint64_t p_offset;
	uint64_t p_vaddr;
	uint64_t p_paddr;
	uint64_t p_filesz;
	uint64_t p_memsz;
	uint64_t p_align;
};
#else
struct elf_phdr {
	uint32_t p_type;
	uint32_t p_offset;
	uint32_t p_vaddr;
	uint32_t p_paddr;
	uint32_t p_filesz;
	uint32_t p_memsz;
	uint32_t p_flags;
	uint32_t p_align;
};
#endif

#define PHDRS_MAX 16
#define PARTS_MAX (PHDRS_MAX + 2)

#define PAGE ZKCL_LINUX_PAGE_SIZE

/*
 * Reaping runs under the process lock, where the heap must not be touched:
 * the state of a reaped process waits here until the next load.
 */
static struct zkcl_linux_process *graveyard[CONFIG_SYS_PROCESS_MAX + 4];
static struct k_spinlock graveyard_lock;

/* the range goes once the mappings of the reaped processes that had it are gone */
static void image_range_release(struct zkcl_linux_image *img)
{
	z_zvfs_mmap_orphans_release();
	if ((img->mem != NULL) && !img->region) {
		z_mem_virt_release(img->mem, img->size);
	}
}

static void image_unref(struct zkcl_linux_image *img)
{
	if ((img != NULL) && (atomic_dec(&img->refs) == 1)) {
		image_range_release(img);
		k_free(img);
	}
}

static void process_free(struct zkcl_linux_process *p)
{
	image_unref(p->interp);
	image_unref(p->image);
	if (p->stack_owned) {
		k_free(p->stack_mem);
	}
	k_free(p);
}

static void graveyard_drain(void)
{
	while (true) {
		struct zkcl_linux_process *p = NULL;

		K_SPINLOCK(&graveyard_lock) {
			for (size_t i = 0; i < ARRAY_SIZE(graveyard); i++) {
				if (graveyard[i] != NULL) {
					p = graveyard[i];
					graveyard[i] = NULL;
					break;
				}
			}
		}
		if (p == NULL) {
			break;
		}
		process_free(p);
	}
}

void z_kcl_process_drop(struct k_process *proc)
{
	struct zkcl_linux_process *p = proc->compat;
	bool buried = false;

	proc->compat = NULL;
	if (p == NULL) {
		return;
	}
	K_SPINLOCK(&graveyard_lock) {
		for (size_t i = 0; i < ARRAY_SIZE(graveyard); i++) {
			if (graveyard[i] == NULL) {
				graveyard[i] = p;
				buried = true;
				break;
			}
		}
	}
	__ASSERT(buried, "process graveyard full");
}

static int read_at(struct fs_file_t *f, size_t off, void *buf, size_t len)
{
	int ret = fs_seek(f, off, FS_SEEK_SET);

	while ((ret == 0) && (len > 0)) {
		ssize_t n = fs_read(f, buf, len);

		if (n <= 0) {
			return (n < 0) ? (int)n : -ENOEXEC;
		}
		buf = (uint8_t *)buf + n;
		len -= n;
	}

	return ret;
}

static int segment_prot(uint32_t flags)
{
	return ZVFS_PROT_READ | (((flags & PF_W) != 0U) ? ZVFS_PROT_WRITE : 0) |
	       (((flags & PF_X) != 0U) ? ZVFS_PROT_EXEC : 0);
}

/* a mapping is whole pages of one segment: no page holds two, each lies in the file as in memory */
static bool image_placeable(const struct elf_phdr *ph, size_t nload)
{
	for (size_t i = 0; i < nload; i++) {
		if (((ph[i].p_vaddr - ph[i].p_offset) % PAGE) != 0U) {
			return false;
		}
		if ((i > 0) && (ROUND_DOWN(ph[i].p_vaddr, PAGE) <
				ROUND_UP(ph[i - 1].p_vaddr + ph[i - 1].p_memsz, PAGE))) {
			return false;
		}
	}

	return true;
}

/* [lo, hi) onto the file from @a off, or onto zeros when @a fd is negative */
static int place(struct k_process *proc, struct k_mem_domain *domain, int fd, size_t off,
		 uintptr_t lo, uintptr_t hi, int prot)
{
	if (hi <= lo) {
		return 0;
	}

	return z_zvfs_mmap_placed(proc, domain, fd, off, hi - lo, prot, (void *)lo);
}

/*
 * Each segment's file pages placed in a reservation with its access, zeros past the
 * file bytes; past the last segment, when it is writable, the zeros run on as the
 * break area, else the break area is zeros of its own.
 */
static int image_place(struct k_process *proc, struct k_mem_domain *domain, const char *path,
		       const struct elf_phdr *ph, size_t nload, uintptr_t lo, uintptr_t hi,
		       bool fixed, bool brk, struct zkcl_linux_image *img, uintptr_t *base)
{
	const bool last_rw = (ph[nload - 1].p_flags & PF_W) != 0U;
	uintptr_t end;
	int ret = 0;
	int fd;

	img->size = (hi - lo) + (brk ? ROUND_UP(CONFIG_KCL_LINUX_BRK_SIZE, PAGE) : 0);
#ifdef CONFIG_MEM_USER_REGION
	{
		uintptr_t at;

		/* the process's own addresses: at the link address when fixed */
		ret = sys_process_user_reserve(proc, fixed ? lo : 0, img->size, fixed, &at);
		if (ret != 0) {
			return ret;
		}
		img->mem = (void *)at;
		img->region = true;
	}
#else
	ARG_UNUSED(fixed);
	img->mem = z_mem_virt_reserve(img->size);
	if (img->mem == NULL) {
		return -ENOMEM;
	}
#endif /* CONFIG_MEM_USER_REGION */
	*base = (uintptr_t)img->mem - lo;
	end = (uintptr_t)img->mem + img->size;
	fd = zvfs_open(path, ZVFS_O_RDONLY, 0);
	if (fd < 0) {
		return -ENOENT;
	}
	for (size_t i = 0; (ret == 0) && (i < nload); i++) {
		uintptr_t start = *base + ROUND_DOWN(ph[i].p_vaddr, PAGE);
		uintptr_t tail = *base + ph[i].p_vaddr + ph[i].p_filesz;
		uintptr_t file_end = ROUND_UP(tail, PAGE);
		uintptr_t mem_end = *base + ROUND_UP(ph[i].p_vaddr + ph[i].p_memsz, PAGE);
		int prot = segment_prot(ph[i].p_flags);

		ret = place(proc, domain, fd, ROUND_DOWN(ph[i].p_offset, PAGE), start, file_end,
			    prot);
		if ((ret == 0) && (ph[i].p_memsz > ph[i].p_filesz) && (tail != file_end)) {
			/* the file's bytes after the segment's are not its: zeros */
			ret = z_zvfs_mmap_write(proc, (void *)tail, NULL, file_end - tail);
		}
		if (ret == 0) {
			ret = place(proc, domain, -1, 0, file_end,
				    ((i == nload - 1) && last_rw) ? end : mem_end, prot);
		}
	}
	if ((ret == 0) && !last_rw && (end > *base + hi)) {
		ret = place(proc, domain, -1, 0, *base + hi, end, ZVFS_PROT_READ | ZVFS_PROT_WRITE);
	}
	(void)zvfs_close(fd);

	return ret;
}

/* the placed image's mappings, and its range in the user region, out of the process */
static void image_unplace(struct k_process *proc, struct zkcl_linux_image *img)
{
	if ((img != NULL) && (img->mem != NULL)) {
		z_zvfs_munmap_placed(proc, img->mem, img->size);
#ifdef CONFIG_MEM_USER_REGION
		if (img->region) {
			(void)sys_process_user_release(proc, (uintptr_t)img->mem, img->size);
		}
#endif /* CONFIG_MEM_USER_REGION */
	}
}

#ifdef CONFIG_KCL_LINUX_EXEC_FIXED
/* where the toolchain links a fixed-address executable's text by default */
#if defined(CONFIG_RISCV)
#define LINKED_TEXT 0x10000
#else
#define LINKED_TEXT 0x400000
#endif
BUILD_ASSERT((LINKED_TEXT >= CONFIG_MEM_USER_REGION_BASE) &&
	     (LINKED_TEXT + PAGE <= CONFIG_MEM_USER_REGION_BASE + CONFIG_MEM_USER_REGION_SIZE),
	     "fixed-address executables are linked outside the user region: on a board whose "
	     "RAM begins at 0, move the kernel up (KERNEL_VM_OFFSET, SRAM_OFFSET) and set "
	     "MEM_USER_REGION_BASE/SIZE below it");

/* a fixed image, its break area included, lies in the region */
static bool fixed_fits(uintptr_t lo, uintptr_t hi)
{
	size_t size = (hi - lo) + ROUND_UP(CONFIG_KCL_LINUX_BRK_SIZE, PAGE);

	return k_mem_user_region_contains(lo, size);
}
#else
static inline bool fixed_fits(uintptr_t lo, uintptr_t hi)
{
	ARG_UNUSED(lo);
	ARG_UNUSED(hi);
	return false;
}
#endif /* CONFIG_KCL_LINUX_EXEC_FIXED */

#ifdef CONFIG_KCL_LINUX_EXEC_DYNAMIC
/* the interpreter the executable names: a position-independent image of its own, no break area */
static int interp_load(struct k_process *proc, struct k_mem_domain *domain, const char *path,
		       struct zkcl_linux_process *p)
{
	struct elf_phdr *ph = NULL;
	struct fs_file_t f;
	elf_ehdr_t ehdr;
	uintptr_t lo = UINTPTR_MAX;
	uintptr_t hi = 0;
	size_t nload = 0;
	int ret;

	fs_file_t_init(&f);
	ret = fs_open(&f, path, FS_O_READ);
	if (ret < 0) {
		LOG_ERR("%s: interpreter not found: %d", path, ret);
		return -ENOENT;
	}
	ret = read_at(&f, 0, &ehdr, sizeof(ehdr));
	if (ret < 0) {
		goto out;
	}
	ret = -ENOEXEC;
	if ((memcmp(ehdr.e_ident, "\177ELF", 4) != 0) || (ehdr.e_type != ET_DYN) ||
	    (ehdr.e_machine != ZKCL_LINUX_EM) || (ehdr.e_phentsize != sizeof(struct elf_phdr)) ||
	    (ehdr.e_phnum == 0U) || (ehdr.e_phnum > PHDRS_MAX)) {
		LOG_ERR("%s: not a position-independent interpreter for this machine", path);
		goto out;
	}
	ph = k_malloc(ehdr.e_phnum * sizeof(*ph));
	if (ph == NULL) {
		ret = -ENOMEM;
		goto out;
	}
	ret = read_at(&f, ehdr.e_phoff, ph, ehdr.e_phnum * sizeof(*ph));
	if (ret < 0) {
		goto out;
	}
	ret = -ENOEXEC;
	for (size_t i = 0; i < ehdr.e_phnum; i++) {
		if (ph[i].p_type != PT_LOAD) {
			continue;
		}
		if (((nload > 0) && (ph[i].p_vaddr < ph[nload - 1].p_vaddr)) ||
		    (ph[i].p_filesz > ph[i].p_memsz)) {
			LOG_ERR("%s: malformed segment %zu", path, i);
			goto out;
		}
		ph[nload++] = ph[i];
		lo = MIN(lo, ROUND_DOWN(ph[i].p_vaddr, PAGE));
		hi = MAX(hi, ROUND_UP(ph[i].p_vaddr + ph[i].p_memsz, PAGE));
	}
	if ((nload == 0) || !image_placeable(ph, nload)) {
		LOG_ERR("%s: not placeable", path);
		goto out;
	}
	p->interp = k_calloc(1, sizeof(*p->interp));
	if (p->interp == NULL) {
		ret = -ENOMEM;
		goto out;
	}
	p->interp->refs = ATOMIC_INIT(1);
	ret = image_place(proc, domain, path, ph, nload, lo, hi, false, false, p->interp,
			  &p->interp_base);
	if (ret < 0) {
		goto out;
	}
	p->interp_entry = p->interp_base + ehdr.e_entry;
	LOG_DBG("%s: %zu segments at %p (bias %lx), entry %lx", path, nload, p->interp->mem,
		(unsigned long)p->interp_base, (unsigned long)p->interp_entry);
out:
	k_free(ph);
	(void)fs_close(&f);
	return ret;
}
#else
static inline int interp_load(struct k_process *proc, struct k_mem_domain *domain,
			      const char *path, struct zkcl_linux_process *p)
{
	ARG_UNUSED(proc);
	ARG_UNUSED(domain);
	ARG_UNUSED(path);
	ARG_UNUSED(p);
	return -ENOEXEC;
}
#endif /* CONFIG_KCL_LINUX_EXEC_DYNAMIC */

/* load an executable into a fresh state: static, or with its interpreter beside it */
static int image_load(struct k_process *proc, const char *path, struct k_mem_domain *domain,
		      struct zkcl_linux_process **out)
{
	struct zkcl_linux_process *p = NULL;
	struct k_mem_partition parts[PARTS_MAX];
	struct elf_phdr *ph = NULL;
	struct fs_file_t f;
	elf_ehdr_t ehdr;
	uintptr_t lo = UINTPTR_MAX;
	uintptr_t hi = 0;
	uintptr_t phdr = 0;
	size_t nload = 0;
	size_t nparts;
	size_t added = 0;
	char interp[CONFIG_KCL_LINUX_INTERP_MAX] = "";
	bool fixed;
	int ret;

	graveyard_drain();

	fs_file_t_init(&f);
	ret = fs_open(&f, path, FS_O_READ);
	if (ret < 0) {
		return -ENOENT;
	}
	ret = read_at(&f, 0, &ehdr, sizeof(ehdr));
	if (ret < 0) {
		LOG_ERR("%s: reading the header: %d", path, ret);
		goto out;
	}
	ret = -ENOEXEC;
	if ((memcmp(ehdr.e_ident, "\177ELF", 4) != 0) ||
	    (ehdr.e_ident[EI_CLASS] != (IS_ENABLED(CONFIG_64BIT) ? ELFCLASS64 : ELFCLASS32)) ||
	    (ehdr.e_machine != ZKCL_LINUX_EM) || (ehdr.e_phentsize != sizeof(struct elf_phdr)) ||
	    (ehdr.e_phnum == 0U) || (ehdr.e_phnum > PHDRS_MAX)) {
		LOG_ERR("%s: not an executable for this machine (class %u, machine %u, %u headers of %u)",
			path, ehdr.e_ident[EI_CLASS], ehdr.e_machine, ehdr.e_phnum, ehdr.e_phentsize);
		goto out;
	}
	fixed = ehdr.e_type == ET_EXEC;
	if ((ehdr.e_type != ET_DYN) && !(IS_ENABLED(CONFIG_KCL_LINUX_EXEC_FIXED) && fixed)) {
		/* a fixed-address executable needs addresses of the process's own */
		LOG_ERR("%s: not position independent", path);
		goto out;
	}

	ph = k_malloc(ehdr.e_phnum * sizeof(*ph));
	if (ph == NULL) {
		ret = -ENOMEM;
		goto out;
	}
	ret = read_at(&f, ehdr.e_phoff, ph, ehdr.e_phnum * sizeof(*ph));
	if (ret < 0) {
		goto out;
	}
	ret = -ENOEXEC;
	for (size_t i = 0; i < ehdr.e_phnum; i++) {
		if (ph[i].p_type == PT_INTERP) {
			if (!IS_ENABLED(CONFIG_KCL_LINUX_EXEC_DYNAMIC) ||
			    (ph[i].p_filesz == 0U) || (ph[i].p_filesz >= sizeof(interp)) ||
			    (read_at(&f, ph[i].p_offset, interp, ph[i].p_filesz) < 0)) {
				LOG_ERR("%s: dynamically linked", path);
				goto out;
			}
			interp[ph[i].p_filesz] = '\0';
			continue;
		}
		if (ph[i].p_type != PT_LOAD) {
			continue;
		}
		if (((nload > 0) && (ph[i].p_vaddr < ph[nload - 1].p_vaddr)) ||
		    (ph[i].p_filesz > ph[i].p_memsz)) {
			LOG_ERR("%s: malformed segment %zu", path, i);
			goto out;
		}
		ph[nload++] = ph[i];
		lo = MIN(lo, ROUND_DOWN(ph[i].p_vaddr, PAGE));
		hi = MAX(hi, ROUND_UP(ph[i].p_vaddr + ph[i].p_memsz, PAGE));
		/* the program headers, where the segment holding them puts them */
		if ((ehdr.e_phoff >= ph[i].p_offset) &&
		    (ehdr.e_phoff < ph[i].p_offset + ph[i].p_filesz)) {
			phdr = ph[i].p_vaddr + (ehdr.e_phoff - ph[i].p_offset);
		}
	}
	if (nload == 0) {
		LOG_ERR("%s: nothing to load", path);
		goto out;
	}

	p = k_calloc(1, sizeof(*p));
	if (p == NULL) {
		ret = -ENOMEM;
		goto out;
	}
	p->image = k_calloc(1, sizeof(*p->image));
	p->stack_size = ROUND_UP(CONFIG_KCL_LINUX_STACK_SIZE, PAGE);
	/* a guard page below the stack, in no partition: an overflow faults instead of
	 * overwriting whatever the heap placed there
	 */
	p->stack_mem = k_aligned_alloc(PAGE, PAGE + p->stack_size);
	p->stack_owned = true;
	if ((p->image == NULL) || (p->stack_mem == NULL)) {
		ret = -ENOMEM;
		goto out;
	}
	p->stack = (uint8_t *)p->stack_mem + PAGE;
	p->image->refs = ATOMIC_INIT(1);
	if (!image_placeable(ph, nload)) {
		/* a mapping is whole pages of one segment */
		LOG_ERR("%s: two segments share a page", path);
		ret = -ENOEXEC;
		goto out;
	}
	if (fixed && !fixed_fits(lo, hi)) {
		/* at its link address, which must be in the user region */
		LOG_ERR("%s: fixed at %lx..%lx, not placeable there", path, (unsigned long)lo,
			(unsigned long)hi);
		ret = -ENOEXEC;
		goto out;
	}
	ret = image_place(proc, domain, path, ph, nload, lo, hi, fixed, true, p->image, &p->base);
	if ((ret == 0) && (interp[0] != '\0')) {
		ret = interp_load(proc, domain, interp, p);
	}
	if (ret < 0) {
		goto out;
	}
	p->entry = p->base + ehdr.e_entry;
	p->phdr = p->base + phdr;
	p->phnum = ehdr.e_phnum;
	p->phentsize = ehdr.e_phentsize;
	p->brk_start = p->base + hi;
	p->brk = p->brk_start;
	p->brk_end = (uintptr_t)p->image->mem + p->image->size;
	sys_rand_get(p->random, sizeof(p->random));
	for (size_t i = 0; i < ARRAY_SIZE(p->socks); i++) {
		p->socks[i].fd = -1;
	}
	zkcl_linux_termios_init(&p->termios);

	/* the image's mappings are partitions of their own: the stack is the only one added here */
	nparts = 0;
	parts[nparts].start = (uintptr_t)p->stack;
	parts[nparts].size = p->stack_size;
	parts[nparts].attr = K_MEM_PARTITION_P_RW_U_RW;
	nparts++;
	if (nparts > ARRAY_SIZE(p->parts)) {
		LOG_ERR("%s: %zu partitions", path, nparts);
		ret = -ENOEXEC;
		goto out;
	}
	for (; added < nparts; added++) {
		ret = k_mem_domain_add_partition(domain, &parts[added]);
		if (ret != 0) {
			LOG_ERR("%s: partition %zu (%zu bytes at %lx): %d", path, added,
				parts[added].size, (unsigned long)parts[added].start, ret);
			ret = -ENOMEM;
			goto out;
		}
	}
	memcpy(p->parts, parts, nparts * sizeof(parts[0]));
	p->nparts = nparts;

	LOG_DBG("%s: %zu segments at %p (bias %lx), entry %lx, stack %p", path, nload,
		p->image->mem, (unsigned long)p->base, (unsigned long)p->entry, p->stack);
	*out = p;
	ret = 0;
out:
	if ((ret != 0) && (p != NULL)) {
		for (size_t i = 0; i < added; i++) {
			(void)k_mem_domain_remove_partition(domain, &parts[i]);
		}
		image_unplace(proc, p->interp);
		image_unplace(proc, p->image);
		process_free(p);
	}
	k_free(ph);
	(void)fs_close(&f);

	return ret;
}

int z_kcl_exec_load(struct k_process *proc, k_tid_t leader, const char *path,
		    struct sys_process_start *start)
{
	struct k_mem_domain *domain = leader->mem_domain_info.mem_domain;
	struct zkcl_linux_process *p;
	int ret;

	if (((leader->base.user_options & K_USER) == 0U) || (domain == NULL) ||
	    (domain == &k_mem_domain_default)) {
		/* a Linux executable runs in user mode, in a domain of its own */
		return -EINVAL;
	}
	ret = image_load(proc, path, domain, &p);
	if (ret != 0) {
		return ret;
	}
	proc->compat = p;
	start->entry = zkcl_linux_start;

	return 0;
}

#ifdef CONFIG_ZVFS_TEXT_BUSY
/* the file at @a path is the process's image from here on, held against writers */
static int text_take(const char *path, uint32_t *dev, uint64_t *ino)
{
	int ret = z_zvfs_text_exec_get(path, dev, ino);

	if ((ret < 0) && (ret != -ETXTBSY) && (ret != -ENOMEM)) {
		/* a path that does not resolve: the load says why */
		*dev = 0;
		*ino = 0;
		ret = 0;
	}

	return ret;
}

/* the held file is the process's image, in place of the one it ran */
static void text_switch(struct k_process *proc, uint32_t dev, uint64_t ino)
{
	if (proc->text_ino != 0) {
		z_zvfs_text_exec_put(proc->text_dev, proc->text_ino);
	}
	proc->text_dev = dev;
	proc->text_ino = ino;
}

static void text_drop(uint32_t dev, uint64_t ino)
{
	if (ino != 0) {
		z_zvfs_text_exec_put(dev, ino);
	}
}
#else
static inline int text_take(const char *path, uint32_t *dev, uint64_t *ino)
{
	ARG_UNUSED(path);
	*dev = 0;
	*ino = 0;
	return 0;
}

static inline void text_switch(struct k_process *proc, uint32_t dev, uint64_t ino)
{
	ARG_UNUSED(proc);
	ARG_UNUSED(dev);
	ARG_UNUSED(ino);
}

static inline void text_drop(uint32_t dev, uint64_t ino)
{
	ARG_UNUSED(dev);
	ARG_UNUSED(ino);
}
#endif /* CONFIG_ZVFS_TEXT_BUSY */

/*
 * execve(): the new executable's segments join the domain beside the old
 * one's, which then leave it; the old state waits in the graveyard like a
 * reaped process's, and the leader restarts on the new image. Descriptors,
 * their socket state included, stay, minus the close-on-exec ones.
 */
/* the running image's memory out of the process's domain; a second call finds it gone */
static void old_image_drop(struct k_process *proc, struct k_mem_domain *domain,
			   struct zkcl_linux_process *old)
{
	for (size_t i = 0; i < old->nparts; i++) {
		(void)k_mem_domain_remove_partition(domain, &old->parts[i]);
	}
	old->nparts = 0;
	image_unplace(proc, old->interp);
	image_unplace(proc, old->image);
	/* a fork child's share of the images is its own */
	image_unref(old->interp);
	image_unref(old->image);
	old->interp = NULL;
	old->image = NULL;
	/* the program's own mappings; the new image's placed ones stay */
	z_zvfs_munmap_owner(proc);
}

int zkcl_linux_exec_self(const char *path)
{
	struct k_process *proc = _current->process;
	struct k_mem_domain *domain = _current->mem_domain_info.mem_domain;
	struct zkcl_linux_process *old = zkcl_linux_current();
	struct zkcl_linux_process *p;
	uint32_t dev;
	uint64_t ino;
	int ret;

	if ((old == NULL) || (domain == NULL)) {
		return -EINVAL;
	}
	/* the restart runs the layer's own start code, which makes native system calls */
	arch_user_syscall_abi_set(_current, ARCH_USER_SYSCALL_ABI_NATIVE);
	ret = text_take(path, &dev, &ino);
	if (ret != 0) {
		return ret;
	}
	ret = image_load(proc, path, domain, &p);
#ifdef CONFIG_KCL_LINUX_EXEC_FIXED
	if (ret == -EEXIST) {
		/*
		 * the new image wants addresses the running one holds: the old image goes
		 * first, and from here a failure ends the process, as Linux ends one whose
		 * exec() fails past the point of no return
		 */
		old_image_drop(proc, domain, old);
		ret = image_load(proc, path, domain, &p);
		if (ret != 0) {
			text_drop(dev, ino);
			LOG_ERR("%s: %d after the old image was dropped", path, ret);
			k_exit(128 + K_SIG_SEGV);
			CODE_UNREACHABLE;
		}
	}
#endif /* CONFIG_KCL_LINUX_EXEC_FIXED */
	if (ret != 0) {
		text_drop(dev, ino);
		return ret;
	}
	text_switch(proc, dev, ino);
	old_image_drop(proc, domain, old);
	memcpy(p->socks, old->socks, sizeof(p->socks));
	p->termios = old->termios;
	z_kcl_process_drop(proc);
	proc->compat = p;

	return 0;
}

/*
 * A fork() child shares the image and runs on copies of everything writable
 * (the process layer copies the domain's frames at the same addresses), so
 * its state is the parent's with nothing of its own to free; its mappings are
 * copied by the page cache with the address space.
 */
int zkcl_linux_process_clone(k_tid_t child)
{
	struct zkcl_linux_process *src = zkcl_linux_current();
	struct zkcl_linux_process *p;

	if (src == NULL) {
		return -EINVAL;
	}
	graveyard_drain();
	p = k_malloc(sizeof(*p));
	if (p == NULL) {
		return -ENOMEM;
	}
	memcpy(p, src, sizeof(*p));
	atomic_inc(&p->image->refs);
	if (p->interp != NULL) {
		atomic_inc(&p->interp->refs);
	}
	p->stack_owned = false;
	child->process->compat = p;
#ifdef CONFIG_USER_THREAD_POINTER
	arch_user_thread_pointer_set(child, arch_user_thread_pointer_get(_current));
#endif /* CONFIG_USER_THREAD_POINTER */
	/* the child resumes in Linux code, as its parent was running when it forked */
	arch_user_syscall_abi_set(child, ARCH_USER_SYSCALL_ABI_LINUX);

	return 0;
}

int z_impl_zkcl_linux_process_info(struct zkcl_linux_process_info *info)
{
	struct zkcl_linux_process *p = zkcl_linux_current();

	if (p == NULL) {
		return -ENOENT;
	}
	info->entry = p->entry;
	info->start = (p->interp != NULL) ? p->interp_entry : p->entry;
	info->base = p->interp_base;
	info->phdr = p->phdr;
	info->phnum = p->phnum;
	info->phentsize = p->phentsize;
	info->stack = (uintptr_t)p->stack;
	info->stack_size = p->stack_size;
	memcpy(info->random, p->random, sizeof(info->random));

	return 0;
}

static inline int z_vrfy_zkcl_linux_process_info(struct zkcl_linux_process_info *info)
{
	K_OOPS(K_SYSCALL_MEMORY_WRITE(info, sizeof(*info)));
	return z_impl_zkcl_linux_process_info(info);
}
#include <zephyr/syscalls/zkcl_linux_process_info_mrsh.c>

void z_impl_zkcl_linux_enter(void)
{
	arch_user_syscall_abi_set(_current, ARCH_USER_SYSCALL_ABI_LINUX);
}

static inline void z_vrfy_zkcl_linux_enter(void)
{
	z_impl_zkcl_linux_enter();
}
#include <zephyr/syscalls/zkcl_linux_enter_mrsh.c>
