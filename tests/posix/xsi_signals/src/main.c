/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The XSI Signals option group stands alone: these tests install, generate and observe signals
 * with its own functions, except for the delivery on an alternate stack, which only sigaction()
 * (POSIX_SIGNALS) can request.
 */

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include "../../shared/linux_compat_test.h"

#ifdef CONFIG_NATIVE_LIBC
/* the host libc marks the XSI signal functions deprecated */
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

ZTEST_BMEM static volatile int handled;
ZTEST_BMEM static volatile uintptr_t handler_local;
ZTEST_BMEM static uint8_t __aligned(16) altstack[2 * MINSIGSTKSZ];

/* ASAN would move the local to a fake stack of its own, off the stack the handler runs on */
#ifdef CONFIG_ASAN
__attribute__((no_sanitize_address))
#endif
static void handler(int sig)
{
	volatile int local;

	handler_local = (uintptr_t)&local;
	handled = sig;
}

/*
 * A signal for the test thread. killpg() generates it for the whole process, which is one
 * thread's worth on Zephyr; on the host, where native_sim is a process of many threads, the
 * signal is raised at the test thread itself so that holding it is observed where it is held.
 */
static int generate(int sig)
{
	return IS_ENABLED(CONFIG_NATIVE_LIBC) ? raise(sig) : killpg(0, sig);
}

static void handler_install(int sig)
{
	handled = 0;
	zassert_not_equal(sigset(sig, handler), SIG_ERR);
}

static void disposition_reset(int sig)
{
	zassert_not_equal(sigset(sig, SIG_DFL), SIG_ERR);
}

ZTEST(xsi_signals, test_killpg)
{
	errno = 0;
	zassert_equal(killpg(-1, SIGUSR1), -1);
	zassert_equal(errno, EINVAL);

	errno = 0;
	zassert_equal(killpg(0, -1), -1);
	zassert_equal(errno, EINVAL);

	/*
	 * 0: the caller's own process group. On the host that group is the test runner's as
	 * well, so the process becomes a group of its own first.
	 */
	if (IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		zassert_ok(setpgid(0, 0));
	}
	zassert_ok(killpg(0, 0));
	handler_install(SIGUSR1);
	zassert_ok(killpg(0, SIGUSR1));
	for (int i = 0; IS_ENABLED(CONFIG_NATIVE_LIBC) && (handled == 0) && (i < 100); i++) {
		msleep(1);
	}
	zassert_equal(handled, SIGUSR1);
	disposition_reset(SIGUSR1);
}

static void sigaltstack_errors(void)
{
	stack_t ss = {.ss_sp = altstack, .ss_size = sizeof(altstack), .ss_flags = SS_ONSTACK};

	/* SS_ONSTACK is not a flag to set; Linux takes it as a request for the stack all the same */
	IF_NOT_NATIVE_LIBC({
		errno = 0;
		zassert_equal(sigaltstack(&ss, NULL), -1);
		zassert_equal(errno, EINVAL);
	})

	ss = (stack_t){.ss_sp = altstack, .ss_size = MINSIGSTKSZ - 1};
	errno = 0;
	zassert_equal(sigaltstack(&ss, NULL), -1);
	zassert_equal(errno, ENOMEM);
}

static bool on_altstack(uintptr_t addr)
{
	return (addr >= (uintptr_t)altstack) && (addr < (uintptr_t)altstack + sizeof(altstack));
}

#ifdef CONFIG_POSIX_SIGNALS
static void sigaltstack_delivery(void)
{
	struct sigaction act = {.sa_handler = handler, .sa_flags = SA_ONSTACK};

	handled = 0;
	zassert_ok(sigemptyset(&act.sa_mask));
	zassert_ok(sigaction(SIGUSR1, &act, NULL));
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, SIGUSR1);
	zassert_true(on_altstack(handler_local), "handler ran at %p", (void *)handler_local);
}
#endif /* CONFIG_POSIX_SIGNALS */

static void sigaltstack_user(void)
{
	stack_t ss = {.ss_sp = altstack, .ss_size = sizeof(altstack)};
	stack_t oss;

	zassert_ok(sigaltstack(NULL, &oss));
	/* ASAN gives every host thread an alternate stack of its own */
	if (!IS_ENABLED(CONFIG_ASAN) || !IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		zassert_equal(oss.ss_flags, SS_DISABLE);
	}

	zassert_ok(sigaltstack(&ss, NULL));
	zassert_ok(sigaltstack(NULL, &oss));
	zassert_equal(oss.ss_sp, (void *)altstack);
	zassert_equal(oss.ss_size, sizeof(altstack));
	zassert_equal(oss.ss_flags, 0);

	/* a handler installed without SA_ONSTACK runs where the thread runs */
	handler_install(SIGUSR1);
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, SIGUSR1);
	zassert_false(on_altstack(handler_local));

#ifdef CONFIG_POSIX_SIGNALS
	sigaltstack_delivery();
#endif /* CONFIG_POSIX_SIGNALS */
	disposition_reset(SIGUSR1);

	ss.ss_flags = SS_DISABLE;
	zassert_ok(sigaltstack(&ss, NULL));
	zassert_ok(sigaltstack(NULL, &oss));
	zassert_equal(oss.ss_flags, SS_DISABLE);
}

ZTEST_USER(xsi_signals, test_sigaltstack)
{
	sigaltstack_errors();
	if ((IS_ENABLED(CONFIG_SIGNAL_ALTSTACK) && k_is_user_context()) ||
	    IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		sigaltstack_user();
	} else {
		/* only user threads take signals on an alternate stack */
		stack_t oss;

		errno = 0;
		zassert_equal(sigaltstack(NULL, &oss), -1);
		zassert_equal(errno, ENOTSUP);
	}
}

ZTEST(xsi_signals, test_sighold)
{
	errno = 0;
	zassert_equal(sighold(-1), -1);
	zassert_equal(errno, EINVAL);

	handler_install(SIGUSR1);
	zassert_ok(sighold(SIGUSR1));
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, 0, "delivered while held");
	/* it pends, and is delivered when released */
	zassert_ok(sigrelse(SIGUSR1));
	zassert_equal(handled, SIGUSR1);
	disposition_reset(SIGUSR1);
}

ZTEST(xsi_signals, test_sigignore)
{
	errno = 0;
	zassert_equal(sigignore(-1), -1);
	zassert_equal(errno, EINVAL);

	handler_install(SIGUSR1);
	zassert_ok(sigignore(SIGUSR1));
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, 0);
	zassert_equal(sigset(SIGUSR1, SIG_DFL), SIG_IGN);
}

ZTEST(xsi_signals, test_siginterrupt)
{
	errno = 0;
	zassert_equal(siginterrupt(-1, 1), -1);
	zassert_equal(errno, EINVAL);

	handler_install(SIGUSR1);
	zassert_ok(siginterrupt(SIGUSR1, 1));
	zassert_ok(siginterrupt(SIGUSR1, 0));
	/* the disposition stays */
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, SIGUSR1);
	zassert_equal(sigset(SIGUSR1, SIG_DFL), handler);
}

static void sigpause_raiser(struct k_work *work)
{
	ARG_UNUSED(work);

	(void)killpg(0, SIGUSR1);
}

/*
 * On the host the pausing thread blocks the whole simulation, so no Zephyr thread could raise
 * the signal: a thread of the host does, and sends it to the pausing thread rather than to the
 * process of many threads.
 */
static void *host_raiser(void *arg)
{
	const struct timespec delay = {.tv_nsec = 10 * NSEC_PER_MSEC};

	(void)nanosleep(&delay, NULL);
	(void)pthread_kill(*(pthread_t *)arg, SIGUSR1);

	return NULL;
}

ZTEST(xsi_signals, test_sigpause)
{
	static K_WORK_DELAYABLE_DEFINE(raiser, sigpause_raiser);
	pthread_t pauser;
	pthread_t host;

	errno = 0;
	zassert_equal(sigpause(-1), -1);
	zassert_equal(errno, EINVAL);

	handler_install(SIGUSR1);
	zassert_ok(sighold(SIGUSR1));
	if (IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		pauser = pthread_self();
		zassert_ok(pthread_create(&host, NULL, host_raiser, &pauser));
	} else {
		k_work_schedule(&raiser, K_MSEC(10));
	}
	errno = 0;
	zassert_equal(sigpause(SIGUSR1), -1);
	zassert_equal(errno, EINTR);
	zassert_equal(handled, SIGUSR1);
	if (IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		zassert_ok(pthread_join(host, NULL));
	}

	/* the mask is restored: the signal is held again */
	handled = 0;
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, 0, "the mask was not restored");
	zassert_ok(sigrelse(SIGUSR1));
	zassert_equal(handled, SIGUSR1);
	disposition_reset(SIGUSR1);
}

ZTEST(xsi_signals, test_sigrelse)
{
	errno = 0;
	zassert_equal(sigrelse(-1), -1);
	zassert_equal(errno, EINVAL);

	handler_install(SIGUSR2);
	zassert_ok(sighold(SIGUSR2));
	zassert_ok(sigrelse(SIGUSR2));
	zassert_ok(generate(SIGUSR2));
	zassert_equal(handled, SIGUSR2);
	/* releasing a signal that is not held is not an error */
	zassert_ok(sigrelse(SIGUSR2));
	disposition_reset(SIGUSR2);
}

ZTEST(xsi_signals, test_sigset)
{
	zassert_equal(sigset(-1, SIG_DFL), SIG_ERR);

	handled = 0;
	zassert_equal(sigset(SIGUSR1, handler), SIG_DFL);
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, SIGUSR1);

	/* SIG_HOLD adds to the mask and leaves the disposition */
	handled = 0;
	zassert_equal(sigset(SIGUSR1, SIG_HOLD), handler);
	zassert_ok(generate(SIGUSR1));
	zassert_equal(handled, 0);

	/* from a held signal: SIG_HOLD back, and the signal is released */
	zassert_equal(sigset(SIGUSR1, handler), SIG_HOLD);
	zassert_equal(handled, SIGUSR1);

	zassert_equal(sigset(SIGUSR1, SIG_DFL), handler);
}

static void before(void *arg)
{
	ARG_UNUSED(arg);

	/* the test thread takes the signals the tests generate, whatever it was started with */
	(void)sigrelse(SIGUSR1);
	(void)sigrelse(SIGUSR2);
	disposition_reset(SIGUSR1);
	disposition_reset(SIGUSR2);
}

ZTEST_SUITE(xsi_signals, NULL, NULL, before, NULL, NULL);
