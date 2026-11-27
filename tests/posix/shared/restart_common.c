/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include "restart_common.h"

#include <pthread.h>
#include <signal.h>

#include <zephyr/ztest.h>

#include "linux_compat_test.h"

ZTEST_BMEM static pthread_t restart_target;
ZTEST_BMEM static pthread_t restart_thread;
ZTEST_BMEM static void (*restart_after)(void *arg);
ZTEST_BMEM static void *restart_after_arg;
ZTEST_BMEM static volatile int restart_calls;
ZTEST_BMEM static struct sigaction restart_old_action;
ZTEST_BMEM static sigset_t restart_old_mask;

static void restart_handler(int signo)
{
	ARG_UNUSED(signo);

	restart_calls++;
}

static void *restart_interrupter(void *arg)
{
	ARG_UNUSED(arg);

	for (int i = 0; i < RESTART_COUNT; i++) {
		msleep(RESTART_PERIOD_MS);
		(void)pthread_kill(restart_target, SIGUSR1);
	}
	if (restart_after != NULL) {
		restart_after(restart_after_arg);
	}

	return NULL;
}

void restart_begin(enum restart_how how, void (*after)(void *arg), void *arg)
{
	sigset_t set;
	struct sigaction act = {
		.sa_handler = restart_handler,
		.sa_flags = (how == RESTART_SA_RESTART) ? SA_RESTART : 0,
	};

	restart_calls = 0;
	restart_after = after;
	restart_after_arg = arg;
	restart_target = pthread_self();

	zassert_ok(sigaction(SIGUSR1, NULL, &restart_old_action));
	if (how == RESTART_SIGNAL) {
		zassert_not_equal(signal(SIGUSR1, restart_handler), SIG_ERR);
	} else {
		zassert_ok(sigemptyset(&act.sa_mask));
		zassert_ok(sigaction(SIGUSR1, &act, NULL));
	}
	zassert_ok(sigemptyset(&set));
	zassert_ok(sigaddset(&set, SIGUSR1));
	zassert_ok(pthread_sigmask(SIG_UNBLOCK, &set, &restart_old_mask));

	zassert_ok(pthread_create(&restart_thread, NULL, restart_interrupter, NULL));
}

int restart_end(void)
{
	sigset_t set;

	zassert_ok(pthread_join(restart_thread, NULL));
	/* a signal sent during the join is still pending: each call here delivers one at its return */
	do {
		zassert_ok(sigpending(&set));
	} while (sigismember(&set, SIGUSR1) == 1);
	zassert_ok(sigaction(SIGUSR1, &restart_old_action, NULL));
	if (sigismember(&restart_old_mask, SIGUSR1) == 1) {
		zassert_ok(sigemptyset(&set));
		zassert_ok(sigaddset(&set, SIGUSR1));
		zassert_ok(pthread_sigmask(SIG_BLOCK, &set, NULL));
	}

	return restart_calls;
}

void restart_check_elapsed(bool restarted, uint32_t elapsed_ms)
{
	if (restarted) {
		/* restarted with its full timeout each time, the wait would take 550 ms */
		zassert_true((elapsed_ms >= RESTART_WAIT_MS - 10) && (elapsed_ms < 500),
			     "the restarted wait did not keep its deadline: %u ms", elapsed_ms);
	} else {
		zassert_true(elapsed_ms < RESTART_WAIT_MS - RESTART_PERIOD_MS,
			     "the first signal did not end the wait: %u ms", elapsed_ms);
	}
}
