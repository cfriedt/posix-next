/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/process.h>
#include <zephyr/sys/thread.h>
#include <zephyr/xz/extract.h>

#define GUEST_PATH "/bin/hello"

/* the root: pages mapped as it fills, nothing of it in the image */
static struct fs_mount_t root_mnt = {
	.type = FS_TMPFS,
	.mnt_point = "/",
};

/* the guest, stripped and compressed; inflated into the root at boot */
static const uint8_t guest_xz[] __aligned(8) = {
#include "hello.inc"
};

#ifdef CONFIG_KCL_LINUX_EXEC_DYNAMIC
#define GUEST_DYN_PATH "/bin/hello-dyn"

static const uint8_t guest_dyn_xz[] __aligned(8) = {
#include "hello-dyn.inc"
};
/* the host's loader and C library, at the paths a Linux program expects */
static const uint8_t ldso_xz[] __aligned(8) = {
#include "ld-linux-x86-64.so.2.inc"
};
static const uint8_t libc_xz[] __aligned(8) = {
#include "libc.so.6.inc"
};
#endif /* CONFIG_KCL_LINUX_EXEC_DYNAMIC */

#ifdef CONFIG_KCL_LINUX_EXEC_FIXED
#define GUEST_FIXED_PATH "/bin/hello-fixed"

static const uint8_t guest_fixed_xz[] __aligned(8) = {
#include "hello-fixed.inc"
};
#endif /* CONFIG_KCL_LINUX_EXEC_FIXED */

static int spawn(k_pid_t *child, const char *path, char *const argv[], char *const envp[])
{
	struct sys_clone_args args = {
		.flags = SYS_CLONE_PAUSED,
		.prio = k_thread_priority_get(k_current_get()),
		.options = K_USER,
		.argv = argv,
		.envp = envp,
	};
	int ret;

	ret = sys_clone(&args, child);
	if (ret < 0) {
		return ret;
	}
	/* a Linux executable is loaded into the paused leader like any image */
	ret = sys_exec_load(*child, path);
	if (ret < 0) {
		k_thread_abort(*child);
		(void)k_waitpid(*child, NULL, NULL, 0, K_FOREVER);
		return ret;
	}
	k_thread_start(*child);

	return 0;
}

#ifdef CONFIG_KCL_LINUX_EXEC_DYNAMIC
static int extract(const uint8_t *xz, size_t size, const char *path)
{
	long n = xz_extract(xz, size, path);

	if (n < 0) {
		printf("extracting %s failed: %ld\n", path, n);
		return (int)n;
	}
	printf("%s: %ld bytes\n", path, n);

	return 0;
}

/* the same program dynamically linked: its loader maps the C library itself */
static int dynamic_run(void)
{
	static char *const argv[] = {GUEST_DYN_PATH, "dynamic", NULL};
	static char *const envp[] = {"LANG=C", NULL};
	k_pid_t pid;
	int status = 0;
	int ret;

	(void)fs_mkdir("/lib");
	(void)fs_mkdir("/lib/x86_64-linux-gnu");
	(void)fs_mkdir("/lib64");
	ret = extract(ldso_xz, sizeof(ldso_xz), "/lib64/ld-linux-x86-64.so.2");
	if (ret == 0) {
		ret = extract(libc_xz, sizeof(libc_xz), "/lib/x86_64-linux-gnu/libc.so.6");
	}
	if (ret == 0) {
		ret = extract(guest_dyn_xz, sizeof(guest_dyn_xz), GUEST_DYN_PATH);
	}
	if (ret < 0) {
		return ret;
	}
	ret = spawn(&pid, GUEST_DYN_PATH, argv, envp);
	if (ret < 0) {
		printf("spawning %s failed: %d\n", GUEST_DYN_PATH, ret);
		return ret;
	}
	ret = k_waitpid(pid, NULL, &status, 0, K_FOREVER);
	if (ret < 0) {
		printf("waiting for %s failed: %d\n", GUEST_DYN_PATH, ret);
		return ret;
	}
	if (K_WIFEXITED(status)) {
		printf("%s exited with status %d\n", GUEST_DYN_PATH, K_WEXITSTATUS(status));
	} else if (K_WIFSIGNALED(status)) {
		printf("%s killed by signal %d\n", GUEST_DYN_PATH, K_WTERMSIG(status));
	}

	return 0;
}
#endif /* CONFIG_KCL_LINUX_EXEC_DYNAMIC */

#ifdef CONFIG_KCL_LINUX_EXEC_FIXED
/* the same program linked at a fixed address: two instances at once, at the same addresses */
static int fixed_pair(void)
{
	static char *const argv[] = {GUEST_FIXED_PATH, "fixed", NULL};
	static char *const envp[] = {"LANG=C", NULL};
	k_pid_t pid[2];
	int exited = 0;
	long n;
	int ret;

	n = xz_extract(guest_fixed_xz, sizeof(guest_fixed_xz), GUEST_FIXED_PATH);
	if (n < 0) {
		printf("extracting %s failed: %ld\n", GUEST_FIXED_PATH, n);
		return (int)n;
	}
	printf("running two of %s (%ld bytes)\n", GUEST_FIXED_PATH, n);
	for (int i = 0; i < 2; i++) {
		ret = spawn(&pid[i], GUEST_FIXED_PATH, argv, envp);
		if (ret < 0) {
			printf("spawning %s failed: %d\n", GUEST_FIXED_PATH, ret);
			return ret;
		}
	}
	for (int i = 0; i < 2; i++) {
		int status = 0;

		ret = k_waitpid(pid[i], NULL, &status, 0, K_FOREVER);
		if (ret < 0) {
			printf("waiting for %s failed: %d\n", GUEST_FIXED_PATH, ret);
			return ret;
		}
		if (K_WIFEXITED(status)) {
			printf("%s exited with status %d\n", GUEST_FIXED_PATH,
			       K_WEXITSTATUS(status));
		} else if (K_WIFSIGNALED(status)) {
			printf("%s killed by signal %d\n", GUEST_FIXED_PATH, K_WTERMSIG(status));
		}
		exited += K_WIFEXITED(status) && (K_WEXITSTATUS(status) == 42);
	}
	printf("%s: %d of 2 exited with status 42\n", GUEST_FIXED_PATH, exited);

	return 0;
}
#endif /* CONFIG_KCL_LINUX_EXEC_FIXED */

int main(void)
{
	static char *const argv[] = {GUEST_PATH, "from", "zephyr", NULL};
	static char *const envp[] = {"HOME=/", "LANG=C", NULL};
	int status = 0;
	k_pid_t pid;
	long n;
	int ret;

	ret = fs_mount(&root_mnt);
	if (ret < 0) {
		printf("mount failed: %d\n", ret);
		return ret;
	}
	(void)fs_mkdir("/bin");
	n = xz_extract(guest_xz, sizeof(guest_xz), GUEST_PATH);
	if (n < 0) {
		printf("extracting %s failed: %ld\n", GUEST_PATH, n);
		return (int)n;
	}
	printf("running %s (%zu bytes compressed, %ld bytes)\n", GUEST_PATH, sizeof(guest_xz), n);

	ret = spawn(&pid, GUEST_PATH, argv, envp);
	if (ret < 0) {
		printf("spawning %s failed: %d\n", GUEST_PATH, ret);
		return ret;
	}
	ret = k_waitpid(pid, NULL, &status, 0, K_FOREVER);
	if (ret < 0) {
		printf("waiting for %s failed: %d\n", GUEST_PATH, ret);
		return ret;
	}
	if (K_WIFEXITED(status)) {
		printf("%s exited with status %d\n", GUEST_PATH, K_WEXITSTATUS(status));
	} else if (K_WIFSIGNALED(status)) {
		printf("%s killed by signal %d\n", GUEST_PATH, K_WTERMSIG(status));
	}
#ifdef CONFIG_KCL_LINUX_EXEC_FIXED
	ret = fixed_pair();
	if (ret < 0) {
		return ret;
	}
#endif /* CONFIG_KCL_LINUX_EXEC_FIXED */
#ifdef CONFIG_KCL_LINUX_EXEC_DYNAMIC
	ret = dynamic_run();
	if (ret < 0) {
		return ret;
	}
#endif /* CONFIG_KCL_LINUX_EXEC_DYNAMIC */
	printf("kcl linux hello sample complete\n");

	return 0;
}
