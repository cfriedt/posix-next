/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <pthread.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <unistd.h>

#include <zephyr/ztest.h>
#ifdef CONFIG_POSIX_EXEC_LLEXT
#include <ff.h>
#include <zephyr/fs/fs.h>
#include <zephyr/llext/llext.h>
#endif /* CONFIG_POSIX_EXEC_LLEXT */

#include "image_registry.h"
#include "spawn_internal.h"

static char *const spawn_argv[] = {"child", NULL};
static char *const spawn_envp[] = {NULL};

#ifdef CONFIG_POSIX_EXEC_LLEXT
#include <stdlib.h>
#include <zephyr/llext/symbol.h>

/* what the image links against: its own process's malloc, working directory and descriptors */
EXPORT_SYMBOL(malloc);
EXPORT_SYMBOL(free);
EXPORT_SYMBOL(chdir);
EXPORT_SYMBOL(fcntl);
EXPORT_SYMBOL(getcwd);
EXPORT_SYMBOL(pthread_atfork);

#define SPAWN_IMAGE "/RAM:/hello.llext"
/* a directory beside the images: a same-named candidate that is not an executable file */
#define SPAWN_CWD "/RAM:/wd"
#define SPAWN_NOEXEC_IMAGE "/RAM:/noexec.llext"
/* a #! script naming the image as its interpreter, one naming a missing one, and plain text */
#define SPAWN_SCRIPT "/RAM:/script.sh"
#define SPAWN_SCRIPT_NOINTERP "/RAM:/nointerp.sh"
#define SPAWN_TEXT "/RAM:/text.txt"
static const char spawn_script[] = "#!/RAM:/hello.llext  s \nnot read\n";
static const char spawn_script_nointerp[] = "#!/RAM:/nope.llext\n";
static const char spawn_text[] = "hello\n";

static const uint8_t hello_llext[] = {
#include "hello_ext.inc"
};
static const uint8_t noexec_llext[] = {
#include "noexec_ext.inc"
};

static FATFS fat_fs;
static struct fs_mount_t fs_mnt = {
	.type = FS_FATFS,
	.mnt_point = "/RAM:",
	.fs_data = &fat_fs,
};

static void spawn_image_install(const char *path, const uint8_t *data, size_t len)
{
	struct fs_file_t f;

	fs_file_t_init(&f);
	zassert_ok(fs_open(&f, path, FS_O_CREATE | FS_O_WRITE));
	zassert_equal(fs_write(&f, data, len), (ssize_t)len);
	zassert_ok(fs_close(&f));
}

static void *spawn_suite_setup(void)
{
	/* the RAM disk is formatted on the first mount (CONFIG_FS_FATFS_MOUNT_MKFS) */
	zassert_ok(fs_mount(&fs_mnt));
	spawn_image_install(SPAWN_IMAGE, hello_llext, sizeof(hello_llext));
	spawn_image_install(SPAWN_NOEXEC_IMAGE, noexec_llext, sizeof(noexec_llext));
	spawn_image_install(SPAWN_SCRIPT, (const uint8_t *)spawn_script, strlen(spawn_script));
	spawn_image_install(SPAWN_SCRIPT_NOINTERP, (const uint8_t *)spawn_script_nointerp,
			    strlen(spawn_script_nointerp));
	spawn_image_install(SPAWN_TEXT, (const uint8_t *)spawn_text, strlen(spawn_text));
	zassert_ok(fs_mkdir(SPAWN_CWD));

	return NULL;
}

/* a bare name is searched along PATH: the images under their directory */
static void posix_spawnp_path(void)
{
	char *const argv[] = {"hello", NULL};
	char *const envp[] = {NULL};
	pid_t pid = -1;
	int status = -1;

	/* PATH is colon-separated: a FAT mount's name is reached through the working directory */
	zassert_ok(chdir("/RAM:"));
	zassert_ok(setenv("PATH", "wd:.", 1));
	zassert_ok(posix_spawnp(&pid, "hello.llext", NULL, NULL, argv, envp));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 1);
	/* nothing of that name along the path */
	zassert_equal(posix_spawnp(&pid, "nonesuch.llext", NULL, NULL, argv, envp), ENOENT);
	/* a directory of that name is not an executable file */
	zassert_equal(posix_spawnp(&pid, "wd", NULL, NULL, argv, envp), EACCES);
	/* with a slash the name is taken as given */
	zassert_equal(posix_spawnp(&pid, "/RAM:/nonesuch.llext", NULL, NULL, argv, envp), ENOENT);
	/* without PATH the default search path applies, and the image is not there */
	zassert_ok(unsetenv("PATH"));
	zassert_equal(posix_spawnp(&pid, "hello.llext", NULL, NULL, argv, envp), ENOENT);
	zassert_ok(chdir("/"));
}

/* images loaded from the file system into the child by the kernel */
static void posix_spawn_image(void)
{
	char *const argv[] = {"hello", "x", NULL};
	char *const user_envp[] = {"SPAWN=1", "ATFORK=1", NULL};
	char *const kernel_envp[] = {"SPAWN=1", NULL};
	char *const *envp = IS_ENABLED(CONFIG_USERSPACE) ? user_envp : kernel_envp;
	pid_t pid = -1;
	int status = -1;

	if (IS_ENABLED(CONFIG_USERSPACE)) {
		/* fill this process's fork handler table: a user image, with a libc state of its
		 * own, registers into one of its own; a kernel-mode image shares this table
		 */
		zassert_ok(pthread_atfork(NULL, NULL, NULL));
		zassert_equal(pthread_atfork(NULL, NULL, NULL), ENOMEM);
	}

	for (int i = 0; i < 3; i++) {
		zassert_ok(posix_spawn(&pid, SPAWN_IMAGE, NULL, NULL, argv, envp));
		zassert_equal(waitpid(pid, &status, 0), pid);
		zassert_true(WIFEXITED(status));
		zassert_equal(WEXITSTATUS(status), 42);
	}
	/* reaping unloaded the image: no instance lingers (a kernel-side lookup) */
	if (!k_is_user_context()) {
		zassert_is_null(llext_by_name("hello.llext.0"));
	}

	/* the working directory is per process: inherited at spawn, then the child's own */
	{
		char *const cwd_argv[] = {"hello", "cwd", NULL};
		char buf[sizeof(SPAWN_CWD)];

		zassert_ok(chdir(SPAWN_CWD));
		zassert_ok(posix_spawn(&pid, SPAWN_IMAGE, NULL, NULL, cwd_argv, envp));
		zassert_equal(waitpid(pid, &status, 0), pid);
		zassert_true(WIFEXITED(status));
		zassert_equal(WEXITSTATUS(status), 44);
		zassert_equal_ptr(getcwd(buf, sizeof(buf)), buf);
		zassert_str_equal(buf, SPAWN_CWD);
		zassert_ok(chdir("/"));
	}

	/* a descriptor marked close-on-exec does not reach the image; one without the mark does */
	{
		int marked = eventfd(0, 0);
		int kept = eventfd(0, 0);
		char marked_arg[12];
		char kept_arg[12];
		char *const fds_argv[] = {"hello", "fds", marked_arg, kept_arg, NULL};

		zassert_true((marked >= 0) && (kept >= 0));
		zexpect_ok(fcntl(marked, F_SETFD, FD_CLOEXEC));
		snprintf(marked_arg, sizeof(marked_arg), "%d", marked);
		snprintf(kept_arg, sizeof(kept_arg), "%d", kept);
		zexpect_ok(posix_spawn(&pid, SPAWN_IMAGE, NULL, NULL, fds_argv, envp));
		zexpect_equal(waitpid(pid, &status, 0), pid);
		zexpect_true(WIFEXITED(status) && (WEXITSTATUS(status) == 45));
		zassert_ok(close(marked));
		zassert_ok(close(kept));
	}

	/* a loadable object that is not an executable image */
	zassert_equal(posix_spawn(&pid, SPAWN_NOEXEC_IMAGE, NULL, NULL, argv, envp), ENOEXEC);
	zassert_equal(posix_spawn(&pid, "/RAM:/nonesuch.llext", NULL, NULL, argv, envp), ENOENT);

	/* a #! script runs its interpreter with the line's argument, the script's path and its arguments */
	{
		char *const script_argv[] = {"script", "y", NULL};

		zassert_ok(posix_spawn(&pid, SPAWN_SCRIPT, NULL, NULL, script_argv, envp));
		zassert_equal(waitpid(pid, &status, 0), pid);
		zassert_true(WIFEXITED(status));
		zassert_equal(WEXITSTATUS(status), 47);
	}
	/* a script whose interpreter is missing; a file that is neither an image nor a script */
	zassert_equal(posix_spawn(&pid, SPAWN_SCRIPT_NOINTERP, NULL, NULL, argv, envp), ENOENT);
	zassert_equal(posix_spawn(&pid, SPAWN_TEXT, NULL, NULL, argv, envp), ENOEXEC);
}
#else
#define spawn_suite_setup NULL
static inline void posix_spawn_image(void)
{
}
static inline void posix_spawnp_path(void)
{
}
#endif /* CONFIG_POSIX_EXEC_LLEXT */

/* prelinked images are entered as entry(argv, envp, argc) with process-owned copies */
static void child_exit_entry(void *p1, void *p2, void *p3)
{
	char **argv = p1;
	char **envp = p2;
	int argc = (int)(uintptr_t)p3;
	bool ok = (argc == 1) && (strcmp(argv[0], spawn_argv[0]) == 0) && (argv[1] == NULL) &&
		  (envp[0] == NULL) && (argv != (char **)spawn_argv) &&
		  (!IS_ENABLED(CONFIG_USERSPACE) || k_is_user_context());

	_exit(ok ? 7 : 1);
}

static void child_pgrp_entry(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	_exit(getpgid(0) == getpid() ? 0 : 1);
}

static void child_sigmask_entry(void *p1, void *p2, void *p3)
{
	sigset_t cur;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	sigemptyset(&cur);
	(void)sigprocmask(SIG_SETMASK, NULL, &cur);
	_exit(((sigismember(&cur, SIGUSR2) == 1) && (sigismember(&cur, SIGUSR1) == 0)) ? 0 : 1);
}

IMAGE_REGISTRY_ENTRY_DEFINE(img_exit, "/bin/child", child_exit_entry);
IMAGE_REGISTRY_ENTRY_DEFINE(img_pgrp, "/bin/pgrp", child_pgrp_entry);
IMAGE_REGISTRY_ENTRY_DEFINE(img_sigmask, "/bin/sigmask", child_sigmask_entry);

/* the image starts with no signal blocked */
static void child_mask_clear_entry(void *p1, void *p2, void *p3)
{
	sigset_t cur;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	sigemptyset(&cur);
	(void)sigprocmask(SIG_SETMASK, NULL, &cur);
	_exit(((sigismember(&cur, SIGUSR1) == 0) && (sigismember(&cur, SIGTERM) == 0)) ? 0 : 1);
}

IMAGE_REGISTRY_ENTRY_DEFINE(img_mask_clear, "/bin/clear", child_mask_clear_entry);

/* without a SETSIGMASK attribute the image inherits the caller's mask; a kernel thread blocks
 * every signal, which a user-mode image cannot start with: it starts with none blocked
 */
static void posix_spawn_mask_from_kernel(void)
{
	pid_t pid = -1;
	int status = -1;

	if (!IS_ENABLED(CONFIG_USERSPACE) || k_is_user_context()) {
		return;
	}
	zassert_ok(posix_spawn(&pid, "/bin/clear", NULL, NULL, spawn_argv, spawn_envp));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 0, "an image a kernel thread spawned had signals blocked");
}

static ZTEST_BMEM volatile pid_t spawn_chld_pid;

static void spawn_chld_handler(int sig, siginfo_t *info, void *ucontext)
{
	ARG_UNUSED(sig);
	ARG_UNUSED(ucontext);

	spawn_chld_pid = info->si_pid;
}

/* two processes of the suite's own, the inner created by the outer: only the outer's process was
 * granted access to the inner's leader. The inner accepts SIGCHLD and sleeps while its child
 * exits, so the kernel's notifier, which belongs to no process of the chain, reports the exit.
 */
static void child_parent_entry(void *p1, void *p2, void *p3)
{
	struct sigaction act = {.sa_sigaction = spawn_chld_handler, .sa_flags = SA_SIGINFO};
	char **argv = p1;
	sigset_t set;
	pid_t pid = -1;
	int status = -1;

	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	if (strcmp(argv[1], "outer") == 0) {
		char *const inner[] = {"parent", "inner", NULL};

		if (posix_spawn(&pid, "/bin/parent", NULL, NULL, inner, spawn_envp) != 0) {
			_exit(4);
		}
		if (waitpid(pid, &status, 0) != pid) {
			_exit(5);
		}
		_exit(WIFEXITED(status) ? WEXITSTATUS(status) : 6);
	}

	sigemptyset(&set);
	sigaddset(&set, SIGCHLD);
	(void)sigaction(SIGCHLD, &act, NULL);
	(void)sigprocmask(SIG_UNBLOCK, &set, NULL);
	spawn_chld_pid = 0;
	status = posix_spawn(&pid, "/bin/child", NULL, NULL, spawn_argv, spawn_envp);
	if (status != 0) {
		_exit(status);
	}
	k_msleep(100);
	if (waitpid(pid, &status, 0) != pid) {
		_exit(3);
	}
	_exit((spawn_chld_pid == pid) ? 0 : 1);
}

IMAGE_REGISTRY_ENTRY_DEFINE(img_parent, "/bin/parent", child_parent_entry);

static void posix_spawn_sigchld(void)
{
	char *const outer[] = {"parent", "outer", NULL};
	pid_t pid = -1;
	int status = -1;

	zassert_ok(posix_spawn(&pid, "/bin/parent", NULL, NULL, outer, spawn_envp));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 0, "SIGCHLD for a spawned process's child was lost (%d)",
		      WEXITSTATUS(status));
}

/* the caller runs in user mode under CONFIG_TEST_USERSPACE: spawn is a user API */
ZTEST_USER(posix_spawn, test_posix_spawn)
{
	pid_t pid = -1;
	int status = -1;

	/* unknown paths name nothing */
	zassert_equal(posix_spawn(&pid, "/bin/nonesuch", NULL, NULL, spawn_argv, spawn_envp),
		      ENOENT);
	zassert_equal(posix_spawn(&pid, NULL, NULL, NULL, spawn_argv, spawn_envp), ENOENT);

	posix_spawn_mask_from_kernel();
	posix_spawn_sigchld();

	/* registry-resolved spawn with a pool-drawn leader; reap by pid */
	for (int i = 0; i < 3; i++) {
		pid = -1;
		zassert_ok(posix_spawn(&pid, "/bin/child", NULL, NULL, spawn_argv, spawn_envp));
		zassert_true(pid > 0);
		zassert_equal(waitpid(pid, &status, 0), pid);
		zassert_true(WIFEXITED(status));
		zassert_equal(WEXITSTATUS(status), 7);
	}

	/* file actions act on the child's descriptor table, never the caller's */
	posix_spawn_file_actions_t fa;
	eventfd_t val = 0;
	int efd = eventfd(0, 0);

	zassert_true(efd >= 0, "eventfd failed: %d", errno);
	zassert_ok(posix_spawn_file_actions_init(&fa));
	zassert_ok(posix_spawn_file_actions_addclose(&fa, efd));
	zassert_ok(posix_spawn(&pid, "/bin/child", &fa, NULL, spawn_argv, spawn_envp));
	zassert_ok(posix_spawn_file_actions_destroy(&fa));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status) && (WEXITSTATUS(status) == 7));

	/* the addclose hit only the child's copy of the descriptor */
	zassert_ok(eventfd_write(efd, 9));
	zassert_ok(eventfd_read(efd, &val));
	zassert_equal(val, 9);
	zassert_ok(close(efd));

	posix_spawn_image();
}

ZTEST(posix_spawn, test_posix_spawnp)
{
	pid_t pid = -1;
	int status = -1;

	/* with a slash the name is taken as given: a registry image here */
	zassert_ok(posix_spawnp(&pid, "/bin/child", NULL, NULL, spawn_argv, spawn_envp));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status) && (WEXITSTATUS(status) == 7));
	/* a bare name is not a registry name: it is searched along PATH */
	zassert_equal(posix_spawnp(&pid, "child", NULL, NULL, spawn_argv, spawn_envp), ENOENT);

	posix_spawnp_path();
}

ZTEST(posix_spawn, test_posix_spawnattr_init)
{
	posix_spawnattr_t attr;
	short flags = 0x7f;

	zassert_equal(posix_spawnattr_init(NULL), EINVAL);
	zassert_ok(posix_spawnattr_init(&attr));
	zassert_ok(posix_spawnattr_getflags(&attr, &flags));
	zassert_equal(flags, 0);
	zassert_ok(posix_spawnattr_destroy(&attr));
}

ZTEST(posix_spawn, test_posix_spawnattr_destroy)
{
	posix_spawnattr_t attr;

	zassert_equal(posix_spawnattr_destroy(NULL), EINVAL);
	zassert_ok(posix_spawnattr_init(&attr));
	zassert_ok(posix_spawnattr_destroy(&attr));
}

ZTEST(posix_spawn, test_posix_spawnattr_getflags)
{
	posix_spawnattr_t attr;
	short flags = -1;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_getflags(NULL, &flags), EINVAL);
	zassert_equal(posix_spawnattr_getflags(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_getflags(&attr, &flags));
	zassert_equal(flags, 0);
}

ZTEST(posix_spawn, test_posix_spawnattr_setflags)
{
	posix_spawnattr_t attr;
	short flags = 0;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_setflags(NULL, 0), EINVAL);
	zassert_ok(posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP));
	zassert_ok(posix_spawnattr_getflags(&attr, &flags));
	zassert_equal(flags, POSIX_SPAWN_SETPGROUP);
}

ZTEST(posix_spawn, test_posix_spawnattr_getpgroup)
{
	posix_spawnattr_t attr;
	pid_t pgroup = -1;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_getpgroup(NULL, &pgroup), EINVAL);
	zassert_equal(posix_spawnattr_getpgroup(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_getpgroup(&attr, &pgroup));
	zassert_equal(pgroup, 0);
}

ZTEST(posix_spawn, test_posix_spawnattr_setpgroup)
{
	posix_spawnattr_t attr;
	pid_t pgroup = -1;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_setpgroup(NULL, 0), EINVAL);
	zassert_ok(posix_spawnattr_setpgroup(&attr, 2));
	zassert_ok(posix_spawnattr_getpgroup(&attr, &pgroup));
	zassert_equal(pgroup, 2);

	/* end-to-end: SETPGROUP with pgroup 0 makes the child a group leader */
	posix_spawnattr_t sattr;
	pid_t pid = -1;
	int status = -1;

	zassert_ok(posix_spawnattr_init(&sattr));
	zassert_ok(posix_spawnattr_setflags(&sattr, POSIX_SPAWN_SETPGROUP));
	zassert_ok(posix_spawnattr_setpgroup(&sattr, 0));
	zassert_ok(posix_spawn(&pid, "/bin/pgrp", NULL, &sattr, spawn_argv, spawn_envp));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 0, "child was not its own group leader");
}

ZTEST(posix_spawn, test_posix_spawnattr_getschedparam)
{
	posix_spawnattr_t attr;
	struct sched_param param;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_getschedparam(NULL, &param), EINVAL);
	zassert_equal(posix_spawnattr_getschedparam(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_getschedparam(&attr, &param));
}

ZTEST(posix_spawn, test_posix_spawnattr_setschedparam)
{
	posix_spawnattr_t attr;
	struct sched_param param = {.sched_priority = 3};
	struct sched_param out = {0};

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_setschedparam(NULL, &param), EINVAL);
	zassert_equal(posix_spawnattr_setschedparam(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_setschedparam(&attr, &param));
	zassert_ok(posix_spawnattr_getschedparam(&attr, &out));
	zassert_equal(out.sched_priority, 3);
}

ZTEST(posix_spawn, test_posix_spawnattr_getschedpolicy)
{
	posix_spawnattr_t attr;
	int policy = -1;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_getschedpolicy(NULL, &policy), EINVAL);
	zassert_equal(posix_spawnattr_getschedpolicy(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_getschedpolicy(&attr, &policy));
	zassert_equal(policy, 0);
}

ZTEST(posix_spawn, test_posix_spawnattr_setschedpolicy)
{
	posix_spawnattr_t attr;
	int policy = -1;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_setschedpolicy(NULL, 0), EINVAL);
	zassert_ok(posix_spawnattr_setschedpolicy(&attr, SCHED_RR));
	zassert_ok(posix_spawnattr_getschedpolicy(&attr, &policy));
	zassert_equal(policy, SCHED_RR);
}

ZTEST(posix_spawn, test_posix_spawnattr_getsigdefault)
{
	posix_spawnattr_t attr;
	sigset_t set;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_getsigdefault(NULL, &set), EINVAL);
	zassert_equal(posix_spawnattr_getsigdefault(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_getsigdefault(&attr, &set));
	zassert_false(sigismember(&set, SIGUSR1));
}

ZTEST(posix_spawn, test_posix_spawnattr_setsigdefault)
{
	posix_spawnattr_t attr;
	sigset_t set, out;

	zassert_ok(posix_spawnattr_init(&attr));
	sigemptyset(&set);
	sigaddset(&set, SIGUSR1);
	zassert_equal(posix_spawnattr_setsigdefault(NULL, &set), EINVAL);
	zassert_equal(posix_spawnattr_setsigdefault(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_setsigdefault(&attr, &set));
	zassert_ok(posix_spawnattr_getsigdefault(&attr, &out));
	zassert_true(sigismember(&out, SIGUSR1));
}

ZTEST(posix_spawn, test_posix_spawnattr_getsigmask)
{
	posix_spawnattr_t attr;
	sigset_t set;

	zassert_ok(posix_spawnattr_init(&attr));
	zassert_equal(posix_spawnattr_getsigmask(NULL, &set), EINVAL);
	zassert_equal(posix_spawnattr_getsigmask(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_getsigmask(&attr, &set));
	zassert_false(sigismember(&set, SIGUSR2));
}

ZTEST(posix_spawn, test_posix_spawnattr_setsigmask)
{
	posix_spawnattr_t attr;
	sigset_t set, out;

	zassert_ok(posix_spawnattr_init(&attr));
	sigemptyset(&set);
	sigaddset(&set, SIGUSR2);
	zassert_equal(posix_spawnattr_setsigmask(NULL, &set), EINVAL);
	zassert_equal(posix_spawnattr_setsigmask(&attr, NULL), EINVAL);
	zassert_ok(posix_spawnattr_setsigmask(&attr, &set));
	zassert_ok(posix_spawnattr_getsigmask(&attr, &out));
	zassert_true(sigismember(&out, SIGUSR2));

	/* end-to-end: SETSIGMASK seeds the child's initial signal mask */
	pid_t pid = -1;
	int status = -1;

	zassert_ok(posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK));
	zassert_ok(posix_spawn(&pid, "/bin/sigmask", NULL, &attr, spawn_argv, spawn_envp));
	zassert_equal(waitpid(pid, &status, 0), pid);
	zassert_true(WIFEXITED(status));
	zassert_equal(WEXITSTATUS(status), 0, "child mask did not match the spawn attr");
}

ZTEST(posix_spawn, test_posix_spawn_file_actions_init)
{
	posix_spawn_file_actions_t fa;

	zassert_equal(posix_spawn_file_actions_init(NULL), EINVAL);
	zassert_ok(posix_spawn_file_actions_init(&fa));
	zassert_equal(fa.num, 0);
	zassert_ok(posix_spawn_file_actions_destroy(&fa));
}

ZTEST(posix_spawn, test_posix_spawn_file_actions_destroy)
{
	posix_spawn_file_actions_t fa;

	zassert_equal(posix_spawn_file_actions_destroy(NULL), EINVAL);
	zassert_ok(posix_spawn_file_actions_init(&fa));
	zassert_ok(posix_spawn_file_actions_addclose(&fa, 3));
	zassert_ok(posix_spawn_file_actions_destroy(&fa));
	zassert_equal(fa.num, 0);
}

ZTEST(posix_spawn, test_posix_spawn_file_actions_addopen)
{
	posix_spawn_file_actions_t fa;

	zassert_ok(posix_spawn_file_actions_init(&fa));
	zassert_equal(posix_spawn_file_actions_addopen(NULL, 3, "/x", 0, 0), EINVAL);
	zassert_equal(posix_spawn_file_actions_addopen(&fa, 3, NULL, 0, 0), EINVAL);
	zassert_equal(posix_spawn_file_actions_addopen(&fa, -1, "/x", 0, 0), EBADF);
	zassert_ok(posix_spawn_file_actions_addopen(&fa, 3, "/x", O_RDONLY, 0));
	zassert_equal(fa.num, 1);
	zassert_equal(fa.actions[0].fildes, 3);
	zassert_ok(strcmp(fa.actions[0].path, "/x"));
	zassert_ok(posix_spawn_file_actions_destroy(&fa));
}

ZTEST(posix_spawn, test_posix_spawn_file_actions_addclose)
{
	posix_spawn_file_actions_t fa;

	zassert_ok(posix_spawn_file_actions_init(&fa));
	zassert_equal(posix_spawn_file_actions_addclose(NULL, 3), EINVAL);
	zassert_equal(posix_spawn_file_actions_addclose(&fa, -1), EBADF);
	/* growth across the initial capacity */
	for (int i = 0; i < 9; i++) {
		zassert_ok(posix_spawn_file_actions_addclose(&fa, 10 + i));
	}
	zassert_equal(fa.num, 9);
	zassert_equal(fa.actions[8].fildes, 18);
	zassert_ok(posix_spawn_file_actions_destroy(&fa));
}

ZTEST(posix_spawn, test_posix_spawn_file_actions_adddup2)
{
	posix_spawn_file_actions_t fa;

	zassert_ok(posix_spawn_file_actions_init(&fa));
	zassert_equal(posix_spawn_file_actions_adddup2(NULL, 3, 4), EINVAL);
	zassert_equal(posix_spawn_file_actions_adddup2(&fa, -1, 4), EBADF);
	zassert_equal(posix_spawn_file_actions_adddup2(&fa, 3, -1), EBADF);
	zassert_ok(posix_spawn_file_actions_adddup2(&fa, 3, 4));
	zassert_equal(fa.num, 1);
	zassert_equal(fa.actions[0].newfildes, 4);
	zassert_ok(posix_spawn_file_actions_destroy(&fa));
}

ZTEST_SUITE(posix_spawn, NULL, spawn_suite_setup, NULL, NULL, NULL);
