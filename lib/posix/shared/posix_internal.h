/*
 * Copyright (c) 2018 Intel Corporation
 * Copyright (c) 2022 Meta
 * Copyright (c) 2023 Meta
 * Copyright (c) 2025, Friedt Professional Engineering Services, Inc.
 * Copyright (c) The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_LIB_POSIX_POSIX_INTERNAL_H_
#define ZEPHYR_LIB_POSIX_POSIX_INTERNAL_H_

#include <zephyr/sys/process.h>
#include <errno.h>
#include <sys/types.h>
#include <zephyr/sys/atomic.h>
#include <limits.h>
#include <sched.h>
#include <stdbool.h>
#include <stdint.h>
#include <signal.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>
#include <pthread.h>
#include <zephyr/sys/dlist.h>
#include <zephyr/sys/elastipool.h>
#include <zephyr/sys/slist.h>
#include <zephyr/sys/sem.h>
#include <zephyr/sys/timer.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>

#define POSIX_OBJ_INITIALIZER (-1)

/*
 * The exec-family search for @a file: as-is when it contains a slash, else
 * found along PATH (CONFIG_POSIX_DEFAULT_PATH when unset) by zvfs_exe_resolve()
 * into @a buf.
 * Returns the path to load, or NULL with the POSIX errno value in @a err.
 */
const char *z_posix_exe_path(const char *file, char *buf, size_t buf_size, int *err);

/* the longest #! line an exec reads */
#define Z_POSIX_EXEC_SCRIPT_LINE 128

/*
 * A #! script at @a path: the interpreter its first line names, the line's optional argument,
 * @a path and argv[1...] become the vector in @a vec (room for the entries of @a argv plus
 * four), with the line read into @a line.
 * Returns 1 with vec[0] the interpreter to exec, 0 when the file is not a #! script (or cannot
 * be read: the loader reports what is there), -ENOEXEC for a line naming no interpreter, or
 * -E2BIG when the vector does not fit.
 */
#ifdef CONFIG_POSIX_EXEC_LLEXT
int z_posix_exec_script(const char *path, char *const argv[], char *line, size_t line_size,
			char *vec[], size_t vec_len);
#else
static inline int z_posix_exec_script(const char *path, char *const argv[], char *line,
				      size_t line_size, char *vec[], size_t vec_len)
{
	ARG_UNUSED(path);
	ARG_UNUSED(argv);
	ARG_UNUSED(line);
	ARG_UNUSED(line_size);
	ARG_UNUSED(vec);
	ARG_UNUSED(vec_len);

	return 0;
}
#endif /* CONFIG_POSIX_EXEC_LLEXT */

/*
 * Zephyr is effectively single-process; this is the constant PID reported by
 * getpid() and recognized by kill(). Shared here so that POSIX_SIGNALS does
 * not depend on POSIX_MULTI_PROCESS for the getpid() symbol.
 *
 * PID 0 indicates another namespace to some POSIX systems (and is used by the
 * scheduler in others), PID 1 is usually init, and negative PIDs may address
 * process groups via kill(), so an arbitrary value >= 2 is used.
 */
#define POSIX_THIS_PID 42

/*
 * The PID of the calling thread's process. With CONFIG_PROCESS this is the
 * numeric id of the kernel process object; otherwise Zephyr is effectively
 * single-process and the constant above is returned. Shared so that
 * POSIX_SIGNALS (which does not require CONFIG_PROCESS) resolves it uniformly.
 */
static inline pid_t z_posix_this_pid(void)
{
#ifdef CONFIG_PROCESS
	return sys_process_id(k_getpid());
#else
	return POSIX_THIS_PID;
#endif
}

struct posix_condattr {
	/* leaves room for CLOCK_REALTIME (1, default) and CLOCK_MONOTONIC (4) */
	unsigned char clock: 3;
	char initialized: 1;
	unsigned char pshared: 1;
};

struct posix_thread_attr {
	void *stack;
	size_t stacksize;
	size_t guardsize;
	union {
		uint32_t: 32;
		struct {
			int8_t priority;
			uint8_t schedpolicy: 3;
			bool cancelstate: 1;
			bool canceltype: 1;
			bool contentionscope: 1;
			bool detachstate: 1;
			bool inheritsched: 1;
			bool initialized: 1;
		};
	};
};

BUILD_ASSERT(sizeof(pthread_attr_t) >= sizeof(struct posix_thread_attr),
	     "struct posix_thread_attr does not fit within pthread_attr_t");

struct pthread_mutexattr {
	unsigned char type: 2;
	unsigned char protocol: 2;
	bool initialized: 1;
	unsigned char pshared: 1;
};

BUILD_ASSERT(sizeof(pthread_mutexattr_t) >= sizeof(struct pthread_mutexattr));

static inline bool valid_posix_policy(int policy)
{
#ifdef SCHED_SPORADIC
	if (IS_ENABLED(CONFIG_POSIX_THREAD_SPORADIC_SERVER) && (policy == SCHED_SPORADIC)) {
		return true;
	}
#endif
	return policy == SCHED_FIFO || policy == SCHED_RR || policy == SCHED_OTHER;
}

static inline int posix_sched_priority_min(int policy)
{
#ifdef SCHED_SPORADIC
	if (IS_ENABLED(CONFIG_POSIX_SPORADIC_SERVER) && (policy == SCHED_SPORADIC)) {
		return 0;
	}
#endif
	if (!valid_posix_policy(policy)) {
		errno = EINVAL;
		return -1;
	}

	return 0;
}

static inline int posix_sched_priority_max(int policy)
{
	if (IS_ENABLED(CONFIG_COOP_ENABLED) && policy == SCHED_FIFO) {
		return CONFIG_NUM_COOP_PRIORITIES - 1;
	} else if (IS_ENABLED(CONFIG_PREEMPT_ENABLED) &&
		   (policy == SCHED_RR || policy == SCHED_OTHER)) {
		return CONFIG_NUM_PREEMPT_PRIORITIES - 1;
	}

#ifdef SCHED_SPORADIC
	if ((IS_ENABLED(CONFIG_POSIX_THREAD_SPORADIC_SERVER) ||
	     IS_ENABLED(CONFIG_POSIX_SPORADIC_SERVER)) &&
	    IS_ENABLED(CONFIG_PREEMPT_ENABLED) && (policy == SCHED_SPORADIC)) {
		return CONFIG_NUM_PREEMPT_PRIORITIES - 1;
	}
#endif

	errno = EINVAL;
	return -1;
}

static inline bool posix_thread_attr_is_valid(const struct posix_thread_attr *attr)
{
	if ((attr == NULL) || !attr->initialized) {
		return false;
	}

	if (attr->stack != NULL) {
		if (attr->stacksize < PTHREAD_STACK_MIN) {
			return false;
		}
	}

	if (!valid_posix_policy(attr->schedpolicy)) {
		return false;
	}

	return true;
}

/* get a pointer to a pool object that has already been allocated using handle */
void *posix_get_pool_obj_unlocked(const struct sys_elastipool *pool, uint32_t handle);
/* get a pointer to a pool object if already initialized, otherwise, initialize a new one */
void *posix_init_pool_obj_unlocked(const struct sys_elastipool *pool, uint32_t handle,
				   void (*cb)(void *obj));

static inline void *posix_get_pool_obj(const struct sys_elastipool *pool, struct sys_sem *lock,
				       uint32_t handle)
{
	void *ret = NULL;

	SYS_SEM_LOCK(lock) {
		ret = posix_get_pool_obj_unlocked(pool, handle);
	}

	return (void *)ret;
}

static inline void *posix_init_pool_obj(const struct sys_elastipool *pool, struct sys_sem *lock,
					uint32_t handle, void (*cb)(void *obj))
{
	void *ret = NULL;

	SYS_SEM_LOCK(lock) {
		ret = posix_init_pool_obj_unlocked(pool, handle, cb);
	}

	return (void *)ret;
}

struct posix_thread *to_posix_thread(pthread_t pth);

int posix_to_zephyr_priority(int priority, int policy);
int zephyr_to_posix_priority(int priority, int *policy);
bool is_posix_policy_prio_valid(int priority, int policy);
int posix_thread_attr_default_priority(void);

#ifdef SCHED_SPORADIC
/* sporadic server parameters are validated but budgets are not enforced */
static inline bool posix_sporadic_param_is_valid(const struct sched_param *param)
{
	return (param->sched_ss_max_repl >= 1) &&
	       (param->sched_ss_max_repl <= _POSIX_SS_REPL_MAX) &&
	       is_posix_policy_prio_valid(param->sched_ss_low_priority, SCHED_SPORADIC);
}
#endif

BUILD_ASSERT((sizeof(void *) == sizeof(pthread_barrier_t)) ||
		     (sizeof(void *) == 2 * sizeof(pthread_barrier_t)),
	     "unsupported pthread_barrier_t size");
BUILD_ASSERT((sizeof(void *) == sizeof(pthread_key_t)) ||
		     (sizeof(void *) == 2 * sizeof(pthread_key_t)),
	     "unsupported pthread_key_t size");

/* FIXME: Need to adjust the toolchain so that pthread_t, pthread_key_t, etc are the same size
 * of uintptr_t (i.e. void *) */
static inline void *posix_to_kernel_object(void *input, size_t size, void *ref)
{
	void *output = NULL;

	if (sizeof(void *) == size) {
		output = (void *)*((uintptr_t *)input);
	} else if ((sizeof(void *) == 2 * size) && (sizeof(uint32_t) == size)) {
		output = (void *)(uintptr_t)(((uintptr_t)ref & GENMASK64(63, 32)) |
					     *(uint32_t *)input);
	}

	return output;
}

static inline uintptr_t posix_from_kernel_object(void *input, size_t size)
{
	uintptr_t output = 0;

	if (sizeof(void *) == size) {
		output = (uintptr_t)input;
	} else if (sizeof(void *) == 2 * size) {
		output = (uintptr_t)input & GENMASK64(31, 0);
	}

	return output;
}

static inline struct k_thread *to_k_thread(const pthread_t *th)
{
	extern struct k_thread sys_thread_pool[];

	return (struct k_thread *)posix_to_kernel_object((void *)th, sizeof(pthread_t),
							 sys_thread_pool);
}

static inline pthread_t to_pthread_thread(const struct k_thread *kth)
{
	return (pthread_t)posix_from_kernel_object((void *)kth, sizeof(pthread_t));
}

enum posix_atfork_stage {
	POSIX_ATFORK_PREPARE,
	POSIX_ATFORK_PARENT,
	POSIX_ATFORK_CHILD,
};

struct posix_atfork {
	void (*prepare)(void);
	void (*parent)(void);
	void (*child)(void);
};

#ifndef POSIX_THREAD_ATFORK_MAX
#define POSIX_THREAD_ATFORK_MAX 0
#endif

/*
 * Per-process POSIX attributes. The boot image's live in a static; an image
 * process with C library state of its own carries a block in a slot there.
 */
struct posix_process_attr {
	atomic_t atfork_count;
	struct posix_atfork atfork[MAX(POSIX_THREAD_ATFORK_MAX, 1)];
};

/* the calling process's block, or NULL when it cannot be allocated */
struct posix_process_attr *z_posix_process_attr(void);
/* the boot image's block, shared by every thread without process state */
struct posix_process_attr *z_posix_boot_process_attr(void);

int z_posix_atfork_register(void (*prepare)(void), void (*parent)(void), void (*child)(void));
void z_posix_atfork_run(enum posix_atfork_stage stage);
/* kernel si_code values differ from the libc's SI_* constants */
static inline int z_si_code_to_posix(int code)
{
	switch (code) {
	case K_SI_QUEUE:
		return SI_QUEUE;
	case K_SI_TIMER:
		return SI_TIMER;
#ifdef CONFIG_MSGQ_NOTIFY
	case K_SI_MSGQ:
		return SI_MESGQ;
#endif /* CONFIG_MSGQ_NOTIFY */
#ifdef CONFIG_SYS_AIO
	case K_SI_ASYNCIO:
		return SI_ASYNCIO;
#endif /* CONFIG_SYS_AIO */
	default:
		/* K_SI_CLD_* equal their CLD_* aliases; the default is identity */
		return code;
	}
}

static inline bool z_sig_posix_reserved(int signo)
{
	return signo == CONFIG_THREAD_CANCEL_SIGNAL_NUMBER ||
	       signo == (CONFIG_THREAD_CANCEL_SIGNAL_NUMBER + 1);
}

/* a POSIX signal number an application may name */
static inline bool z_sig_posix_valid(int signo)
{
	if (signo <= 0 || z_sig_posix_reserved(signo)) {
		return false;
	}

	if (signo < SIGRTMIN) {
		return signo <= 31;
	}

	return signo <= SIGRTMAX;
}

/*
 * Every C library on Zephyr numbers signals as the kernel does, so a POSIX signal number is the
 * kernel's. The set types can differ in size: a C library's sigset_t may hold fewer words than the
 * kernel's set, and a signal that does not fit is dropped.
 */
BUILD_ASSERT(SIGHUP == K_SIG_HUP);
BUILD_ASSERT(SIGINT == K_SIG_INT);
BUILD_ASSERT(SIGQUIT == K_SIG_QUIT);
BUILD_ASSERT(SIGILL == K_SIG_ILL);
BUILD_ASSERT(SIGTRAP == K_SIG_TRAP);
BUILD_ASSERT(SIGABRT == K_SIG_ABRT);
BUILD_ASSERT(SIGBUS == K_SIG_BUS);
BUILD_ASSERT(SIGFPE == K_SIG_FPE);
BUILD_ASSERT(SIGKILL == K_SIG_KILL);
BUILD_ASSERT(SIGUSR1 == K_SIG_USR1);
BUILD_ASSERT(SIGSEGV == K_SIG_SEGV);
BUILD_ASSERT(SIGUSR2 == K_SIG_USR2);
BUILD_ASSERT(SIGPIPE == K_SIG_PIPE);
BUILD_ASSERT(SIGALRM == K_SIG_ALRM);
BUILD_ASSERT(SIGTERM == K_SIG_TERM);
BUILD_ASSERT(SIGCHLD == K_SIG_CHLD);
BUILD_ASSERT(SIGCONT == K_SIG_CONT);
BUILD_ASSERT(SIGSTOP == K_SIG_STOP);
BUILD_ASSERT(SIGTSTP == K_SIG_TSTP);
BUILD_ASSERT(SIGTTIN == K_SIG_TTIN);
BUILD_ASSERT(SIGTTOU == K_SIG_TTOU);
BUILD_ASSERT(SIGURG == K_SIG_URG);
BUILD_ASSERT(SIGXCPU == K_SIG_XCPU);
BUILD_ASSERT(SIGXFSZ == K_SIG_XFSZ);
BUILD_ASSERT(SIGVTALRM == K_SIG_VTALRM);
BUILD_ASSERT(SIGPROF == K_SIG_PROF);
BUILD_ASSERT(SIGWINCH == K_SIG_WINCH);
BUILD_ASSERT(SIGPOLL == K_SIG_POLL);
BUILD_ASSERT(SIGPWR == K_SIG_PWR);
BUILD_ASSERT(SIGSYS == K_SIG_SYS);
BUILD_ASSERT(SIGRTMIN == K_SIG_RTMIN);
BUILD_ASSERT(K_SIG_CANCEL < K_SIG_RTMIN);

static inline int z_sig_from_posix(int sig)
{
	return z_sig_posix_valid(sig) ? sig : -1;
}

static inline int z_sig_to_posix(int sig)
{
	return sig;
}

static inline struct k_sig_set *z_sig_set_from_posix(const sigset_t *set, struct k_sig_set *buf)
{
	if (sizeof(struct k_sig_set) == sizeof(sigset_t)) {
		return (struct k_sig_set *)(const void *)set;
	}
	memset(buf, 0, sizeof(*buf));
	memcpy(buf, set, MIN(sizeof(*buf), sizeof(*set)));

	return buf;
}

static inline sigset_t *z_sig_set_to_posix(const struct k_sig_set *kset, sigset_t *buf)
{
	if (sizeof(struct k_sig_set) == sizeof(sigset_t)) {
		return (sigset_t *)(const void *)kset;
	}
	memset(buf, 0, sizeof(*buf));
	memcpy(buf, kset, MIN(sizeof(*buf), sizeof(*kset)));

	return buf;
}

static inline int z_sig_ksigno_to_posix(int ksigno)
{
	int posix = z_sig_to_posix(ksigno);

	return (posix > 0) ? posix : ksigno;
}

/*
 * Shared by the POSIX_SIGNALS and XSI_SIGNALS option groups (z_sig_posix.c)
 */

/* deliver a kernel signal number to a POSIX kill() pid: a process, 0, -1 or -group; -errno */
int z_sig_posix_kill(pid_t pid, int ksigno);
/* the kernel handler of every POSIX handler: calls it with the POSIX number and siginfo_t */
void z_sig_shim(int ksigno, struct k_sig_info *kinfo, void *context);
/* a POSIX action as the kernel's, and back */
void z_sig_action_from_posix(const struct sigaction *act, struct k_sig_action *kact);
void z_sig_action_to_posix(const struct k_sig_action *kact, struct sigaction *act);
/* block until the calling thread's delivery count moves past start */
void z_sig_wait_delivered(unsigned long start);
/* pthread_sigmask() for the calling thread: 0 or a positive errno (z_sig_mask.c) */
int z_sig_posix_mask(int how, const sigset_t *ZRESTRICT set, sigset_t *ZRESTRICT oset);

/* forward declaration to avoid pulling in conflicting <sys/time.h> and <time.h> */
struct timeval;
struct timespec;
bool timeval_to_timespec(const struct timeval *tv, struct timespec *ts);

/*
 * Shared sigevent dispatch (timers, mq_notify)
 */

/*
 * Validate a sigevent for dispatch. @p thread_via_signal selects the SIGEV_THREAD transport:
 * true for kernel-dispatched timer notifications, false for one-shot threads (mq).
 *
 * @retval 0 valid; -EINVAL malformed; -ENOTSUP valid but unsupported in this configuration
 */
int posix_sigev_validate(const struct sigevent *evp, bool thread_via_signal);

/*
 * One-shot dispatch of a validated sigevent (mq_notify send-side): SIGEV_NONE does nothing;
 * SIGEV_SIGNAL / SIGEV_THREAD_ID queue a signal; SIGEV_THREAD spawns a detached one-shot
 * thread running the notification function.
 */
int posix_sigev_notify_now(const struct sigevent *evp, k_tid_t default_target);

/*
 * Map a validated sigevent to a kernel timer notification (for SIGEV_THREAD, translating
 * thread attributes to kernel notification-thread parameters at creation time).
 * Returns 1 when @p out was populated, 0 for SIGEV_NONE, negative on error.
 */
int posix_sigev_to_notify(const struct sigevent *evp, struct k_timer_notify *out);

#endif
