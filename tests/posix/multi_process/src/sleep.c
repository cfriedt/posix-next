/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <signal.h>
#include <unistd.h>

#include <zephyr/ztest.h>

#include "../../shared/linux_compat_test.h"

/* under native libc, sleep() blocks on the host clock, which the simulated clock does not track */
static uint32_t uptime_ms(void)
{
	return IS_ENABLED(CONFIG_NATIVE_LIBC) ? now_ms() : (uint32_t)k_uptime_get();
}

struct waker_work {
	k_tid_t tid;
	struct k_work_delayable dwork;
};
static struct waker_work wake_work;

static void waker_func(struct k_work *work)
{
	struct waker_work *ww;
	struct k_work_delayable *dwork = k_work_delayable_from_work(work);

	ww = CONTAINER_OF(dwork, struct waker_work, dwork);
	/* a signal ends the sleep; a bare k_wakeup() does not */
	(void)k_sig_queue((k_pid_t)ww->tid, K_SIG_USR1, (union k_sig_val){0}, K_SIG_SCOPE_THREAD);
}
K_WORK_DELAYABLE_DEFINE(waker, waker_func);

static void sleep_signal_handler(int sig)
{
	ARG_UNUSED(sig);
}

ZTEST(posix_multi_process, test_sleep)
{
	uint32_t then;
	uint32_t now;
	/* call sleep(10), wakeup after 1s, expect >= 8s left */
	const uint32_t sleep_min_s = 1;
	const uint32_t sleep_max_s = 10;
	const uint32_t sleep_rem_s = 8;

	/* sleeping for 0s should return 0 */
	zassert_ok(sleep(0));

	/* test that sleeping for 1s sleeps for at least 1s */
	then = uptime_ms();
	zassert_equal(0, sleep(1));
	now = uptime_ms();
	zassert_true((now - then) >= 1 * MSEC_PER_SEC);

	/* test that sleeping for 2s sleeps for at least 2s */
	then = uptime_ms();
	zassert_equal(0, sleep(2));
	now = uptime_ms();
	zassert_true((now - then) >= 2 * MSEC_PER_SEC);

	if (!IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		struct sigaction act = {.sa_handler = sleep_signal_handler};
		sigset_t set;

		/* a caught signal ends the sleep early, which reports the seconds left */
		zassert_ok(sigemptyset(&set));
		zassert_ok(sigaddset(&set, SIGUSR1));
		zassert_ok(sigprocmask(SIG_UNBLOCK, &set, NULL));
		zassert_ok(sigaction(SIGUSR1, &act, NULL));
		wake_work.tid = k_current_get();
		k_work_init_delayable(&wake_work.dwork, waker_func);
		zassert_equal(1, k_work_schedule(&wake_work.dwork, K_SECONDS(sleep_min_s)));
		zassert_true(sleep(sleep_max_s) >= sleep_rem_s);

		/* and does so under SA_RESTART too */
		act.sa_flags = SA_RESTART;
		zassert_ok(sigaction(SIGUSR1, &act, NULL));
		zassert_equal(1, k_work_schedule(&wake_work.dwork, K_SECONDS(sleep_min_s)));
		zassert_true(sleep(sleep_max_s) >= sleep_rem_s);
		act.sa_flags = 0;
		act.sa_handler = SIG_DFL;
		zassert_ok(sigaction(SIGUSR1, &act, NULL));
		zassert_ok(sigprocmask(SIG_BLOCK, &set, NULL));
	}
}
