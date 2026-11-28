/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TESTS_POSIX_SHARED_RESTART_COMMON_H_
#define TESTS_POSIX_SHARED_RESTART_COMMON_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/sys/util.h>

/*
 * Whether a call that a handler installed with SA_RESTART interrupts restarts: as the
 * configuration chooses, or, against the host C library, as Linux does.
 */
#if defined(CONFIG_NATIVE_LIBC)
#define RESTART_SLEEP     false
#define RESTART_TIMEDWAIT false
#define RESTART_POLL      false
#define RESTART_SELECT    false
#define RESTART_RCVTIMEO  false
/* a futex wait without a timeout restarts; one with a timeout fails with EINTR */
#define RESTART_SEM       true
#define RESTART_SEM_TIMED false
#else
#define RESTART_SLEEP     IS_ENABLED(CONFIG_SYS_CLOCK_NANOSLEEP_RESTART)
#define RESTART_TIMEDWAIT IS_ENABLED(CONFIG_SIGNAL_TIMEDWAIT_RESTART)
#define RESTART_POLL      IS_ENABLED(CONFIG_ZVFS_POLL_RESTART)
#define RESTART_SELECT    IS_ENABLED(CONFIG_ZVFS_SELECT_RESTART)
#define RESTART_RCVTIMEO  IS_ENABLED(CONFIG_NET_SOCKETS_TIMEOUT_RESTART)
#define RESTART_SEM       true
#define RESTART_SEM_TIMED IS_ENABLED(CONFIG_SYS_SEM_TAKE_RESTART)
#endif

/* a wait of RESTART_WAIT_MS, interrupted RESTART_COUNT times, RESTART_PERIOD_MS apart */
#define RESTART_WAIT_MS   300
#define RESTART_PERIOD_MS 50
#define RESTART_COUNT     5

enum restart_how {
	/* sigaction() with SA_RESTART */
	RESTART_SA_RESTART,
	/* sigaction() without it */
	RESTART_SA_NONE,
	/* signal() */
	RESTART_SIGNAL,
};

/*
 * Installs a SIGUSR1 handler as @p how says, and has another thread send SIGUSR1 to the calling
 * thread RESTART_COUNT times, RESTART_PERIOD_MS apart, then call @p after (when not NULL).
 */
void restart_begin(enum restart_how how, void (*after)(void *arg), void *arg);
/* waits for that thread and restores SIGUSR1's action and mask; returns how often the handler ran */
int restart_end(void);
/* a RESTART_WAIT_MS wait took @p elapsed_ms: restarted to its deadline, or cut short */
void restart_check_elapsed(bool restarted, uint32_t elapsed_ms);

#endif /* TESTS_POSIX_SHARED_RESTART_COMMON_H_ */
