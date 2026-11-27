/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <zephyr/ztest.h>

/*
 * Experimental CONFIG_PROCESS_VM fork over the kernel-assisted resume: the
 * child's first run returns to user mode from the parent's captured syscall
 * frame (no setjmp/longjmp), so fork() must be called from user mode - a
 * kernel-mode caller has no syscall frame and gets ENOTSUP.
 */

static ZTEST_DMEM volatile int fork_shared = 10;
static Z_THREAD_LOCAL volatile int fork_tls = 30;

static void fork_handler(int signo)
{
	ARG_UNUSED(signo);
}

/* the child inherits every parent disposition across fork (POSIX) */
static void fork_dispositions(void)
{
	pid_t pid;
	int status = -1;
	struct sigaction oact;
	struct sigaction act = {
		.sa_handler = fork_handler,
		.sa_flags = 0,
	};

	zassert_ok(sigemptyset(&act.sa_mask));
	zassert_ok(sigaction(SIGUSR1, &act, NULL));
	act.sa_handler = SIG_IGN;
	zassert_ok(sigaction(SIGUSR2, &act, NULL));

	/* in force for the parent before the fork */
	zassert_ok(sigaction(SIGUSR1, NULL, &oact));
	zassert_equal(fork_handler, oact.sa_handler);
	zassert_ok(sigaction(SIGUSR2, NULL, &oact));
	zassert_equal(SIG_IGN, oact.sa_handler);

	pid = fork();
	zassert_true(pid >= 0, "fork failed: %d", errno);
	if (pid == 0) {
		/*
		 * Kernel-staged user memory (syscall copy-outs, the signal
		 * trampoline frame) aliases the parent's frames in the fork
		 * child, so neither sigaction() queries nor handler delivery
		 * can run here. The inherited ignore is still observable end
		 * to end: were the disposition not inherited, the default
		 * action for SIGUSR2 would end this thread before _exit(9).
		 */
		if (raise(SIGUSR2) != 0) {
			_exit(6);
		}
		_exit(9);
	}

	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 9,
		      "the child did not inherit the parent's dispositions (exit %d)",
		      WEXITSTATUS(status));

	act.sa_handler = SIG_DFL;
	zassert_ok(sigaction(SIGUSR1, &act, NULL));
	zassert_ok(sigaction(SIGUSR2, &act, NULL));
}

/* the child's signal mask is the parent's: a blocked signal pends, an unblocked one acts */
static void fork_sigmask(void)
{
	int status = -1;
	pid_t pid;
	sigset_t set;
	sigset_t old;

	zassert_ok(sigemptyset(&set));
	zassert_ok(sigaddset(&set, SIGUSR2));
	zassert_ok(pthread_sigmask(SIG_BLOCK, &set, &old));

	pid = fork();
	zassert_true(pid >= 0, "fork failed: %d", errno);
	if (pid == 0) {
		/* SIGUSR2 stays pending; the default action for SIGTERM ends the child */
		if (raise(SIGUSR2) != 0) {
			_exit(6);
		}
		(void)raise(SIGTERM);
		_exit(9);
	}

	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFSIGNALED(status), "the child did not inherit the parent's mask (status %d)",
		     status);
	zassert_equal(WTERMSIG(status), SIGTERM);

	zassert_ok(pthread_sigmask(SIG_SETMASK, &old, NULL));
}

/* SIGKILL ends a child that spins in user space and never enters the kernel */
static void fork_kill(void)
{
	const struct timespec spin = {.tv_nsec = 100 * NSEC_PER_MSEC};
	int status = -1;
	pid_t pid;

	pid = fork();
	zassert_true(pid >= 0, "fork failed: %d", errno);
	if (pid == 0) {
		/* preemptible, so that a parent on the same CPU runs while it spins */
		k_thread_priority_set(k_current_get(), K_LOWEST_APPLICATION_THREAD_PRIO);
		while (true) {
			/* never enters the kernel */
		}
	}

	zassert_ok(nanosleep(&spin, NULL));
	zassert_ok(kill(pid, SIGKILL));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFSIGNALED(status), "the spinning child was not killed (status %#x)", status);
	zassert_equal(WTERMSIG(status), SIGKILL);
}

#ifdef CONFIG_PROCESS_STOP
/*
 * A stop halts a child wherever it is: spinning in user space, or asleep, whose sleep goes on
 * through the stop and does not fail when the child is continued.
 */
static void fork_stop(void)
{
	const struct timespec tick = {.tv_nsec = 100 * NSEC_PER_MSEC};
	const struct timespec past_sleep = {.tv_sec = 1, .tv_nsec = 200 * NSEC_PER_MSEC};
	int status = -1;
	pid_t pid;

	pid = fork();
	zassert_true(pid >= 0, "fork failed: %d", errno);
	if (pid == 0) {
		/* preemptible, so that a parent on the same CPU runs while it spins */
		k_thread_priority_set(k_current_get(), K_LOWEST_APPLICATION_THREAD_PRIO);
		while (true) {
			/* never enters the kernel */
		}
	}
	zassert_ok(nanosleep(&tick, NULL));
	zassert_ok(kill(pid, SIGSTOP));
	zassert_equal(waitpid(pid, &status, WUNTRACED), pid);
	zassert_true(WIFSTOPPED(status), "the spinning child did not stop (status %#x)", status);
	zassert_equal(WSTOPSIG(status), SIGSTOP);
	zassert_ok(kill(pid, SIGCONT));
	zassert_ok(kill(pid, SIGKILL));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFSIGNALED(status) && (WTERMSIG(status) == SIGKILL), "status %#x", status);

	pid = fork();
	zassert_true(pid >= 0, "fork failed: %d", errno);
	if (pid == 0) {
		/* scalar arguments only in a fork child (see the fork model's deviations) */
		_exit((sleep(1) == 0) ? 7 : 1);
	}
	zassert_ok(nanosleep(&tick, NULL));
	zassert_ok(kill(pid, SIGSTOP));
	zassert_equal(waitpid(pid, &status, WUNTRACED), pid);
	zassert_true(WIFSTOPPED(status), "the sleeping child did not stop (status %#x)", status);
	/* the sleep ends while the child is stopped */
	zassert_ok(nanosleep(&past_sleep, NULL));
	zassert_ok(kill(pid, SIGCONT));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status), "status %#x", status);
	zassert_equal(WEXITSTATUS(status), 7, "the sleep failed after the stop");
}
#endif /* CONFIG_PROCESS_STOP */

static ZTEST_DMEM volatile unsigned int atfork_stages;

static void atfork_prepare(void)
{
	atfork_stages |= 1U;
}

static void atfork_parent(void)
{
	atfork_stages |= 2U;
}

static void atfork_child(void)
{
	atfork_stages |= 4U;
}

/* prepare runs before the fork, parent after it here, child after it there (POSIX) */
static void fork_atfork(void)
{
	pid_t pid;
	int status = -1;

	atfork_stages = 0;
	zassert_ok(pthread_atfork(atfork_prepare, atfork_parent, atfork_child));

	pid = fork();
	zassert_true(pid >= 0, "fork failed: %d", errno);
	if (pid == 0) {
		_exit((atfork_stages == (1U | 4U)) ? 9 : 1);
	}

	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 9, "the child did not see prepare and child only");
	zassert_equal(atfork_stages, 1U | 2U, "the parent ran %#x", atfork_stages);
}

/* posted by the round trip a thread makes after the kills: a user thread cannot reach another's
 * stack
 */
static ZTEST_BMEM sem_t fork_round_done;

/* forks a child and reaps it; posts when the round trip completed */
static void *fork_round_trip(void *arg)
{
	pid_t pid = fork();

	ARG_UNUSED(arg);
	if (pid == 0) {
		_exit(0);
	}
	if ((pid > 0) && (waitpid(pid, NULL, 0) == pid)) {
		(void)sem_post(&fork_round_done);
	}

	return NULL;
}

/*
 * SIGSTOP, SIGCONT and SIGKILL sent to children that exit the moment they run, as stress-ng's
 * sigchld stressor sends them: on two CPUs the signals land on the exit itself. A stop halts no
 * exit, the exit runs once, the status is the exit's or the kill's, and the kernel keeps nothing
 * of the child: a fork afterwards completes instead of waiting on a lock the child took with it.
 */
static void fork_kill_exiting(void)
{
	struct timespec deadline;
	pthread_t th;
	int status;
	int rc;

	for (int i = 0; i < 64; i++) {
		pid_t pid = fork();

		zassert_true(pid >= 0, "round %d: fork failed: %d", i, errno);
		if (pid == 0) {
			_exit(0);
		}
		if (IS_ENABLED(CONFIG_PROCESS_STOP)) {
			rc = kill(pid, SIGSTOP);
			zassert_equal(rc, 0, "round %d: stop %d errno %d", i, rc, errno);
			rc = kill(pid, SIGCONT);
			zassert_equal(rc, 0, "round %d: continue %d errno %d", i, rc, errno);
		}
		rc = kill(pid, SIGKILL);
		zassert_equal(rc, 0, "round %d: kill %d errno %d", i, rc, errno);
		status = -1;
		zassert_equal(waitpid(pid, &status, 0), pid, "round %d: errno %d", i, errno);
		zassert_true((WIFEXITED(status) && (WEXITSTATUS(status) == 0)) ||
			     (WIFSIGNALED(status) && (WTERMSIG(status) == SIGKILL)),
			     "round %d: status %#x", i, status);
	}

	zassert_ok(sem_init(&fork_round_done, 0, 0));
	zassert_ok(pthread_create(&th, NULL, fork_round_trip, NULL));
	zassert_ok(clock_gettime(CLOCK_REALTIME, &deadline));
	deadline.tv_sec += 5;
	zassert_ok(sem_timedwait(&fork_round_done, &deadline),
		   "a fork after the kills did not complete");
	zassert_ok(pthread_join(th, NULL));
	zassert_ok(sem_destroy(&fork_round_done));
}

ZTEST_USER(posix_fork, test_fork)
{
	volatile int on_stack = 20;
	volatile int *tls_addr = &fork_tls;

	zassert_equal(fork_shared, 10, "app-data not initialized before fork");
	zassert_equal(fork_tls, 30, "TLS not initialized before fork");

	pid_t pid = fork();

	zassert_true(pid >= 0, "fork failed: %d", errno);

	if (pid == 0) {
		/* TLS keeps its address and contents across fork (POSIX) */
		if ((&fork_tls != tls_addr) || (fork_tls != 30)) {
			_exit(2);
		}
		fork_shared = 11;
		on_stack = 21;
		fork_tls = 31;
		_exit((fork_shared == 11 && on_stack == 21 && fork_tls == 31) ? 7 : 1);
	}

	int status = -1;

	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 7, "child could not diverge its own copy");

	zassert_equal(on_stack, 20, "parent stack was mutated");
	zassert_equal(fork_shared, 10, "parent app-data was mutated");
	zassert_equal(fork_tls, 30, "parent TLS was mutated");

	/* descriptors: the child inherits copies sharing the descriptions */
	eventfd_t val = 0;
	int efd = eventfd(0, 0);

	zassert_true(efd >= 0, "eventfd failed: %d", errno);

	pid = fork();
	zassert_true(pid >= 0, "fork failed: %d", errno);
	if (pid == 0) {
		/* the inherited descriptor reaches the same open description */
		if (eventfd_write(efd, 5) != 0) {
			_exit(3);
		}
		/* closing here drops only this process's descriptor */
		_exit((close(efd) == 0) ? 8 : 4);
	}

	status = -1;
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 8);

	/* the parent's descriptor survives the child's close and exit */
	zassert_ok(eventfd_read(efd, &val));
	zassert_equal(val, 5);
	zassert_ok(close(efd));

	fork_dispositions();
	fork_sigmask();
	fork_atfork();
	fork_kill();
	fork_kill_exiting();
#ifdef CONFIG_PROCESS_STOP
	fork_stop();
#endif /* CONFIG_PROCESS_STOP */
}

ZTEST_SUITE(posix_fork, NULL, NULL, NULL, NULL, NULL);
