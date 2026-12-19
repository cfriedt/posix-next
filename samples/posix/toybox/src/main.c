/*
 * Copyright (c) 2026, Friedt Professional Engineering Services, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <zephyr/fs/fs.h>
#include <zephyr/kernel.h>
#include <zephyr/kernel/mm.h>
#include <zephyr/sys/zvfs_fs.h>

#define TOYBOX_PATH "/bin/toybox"
#define FAULT_PATH "/bin/fault"
#define LDD_PATH "/bin/ldd"

static struct fs_mount_t root_mnt = {
	.type = FS_EXT2,
	.mnt_point = "/",
	.storage_dev = (void *)"RAM",
};

static const uint8_t toybox_image[] __aligned(8) = {
#include "toybox.inc"
};

/* a command of our own: a process that takes a CPU fault */
static const uint8_t fault_image[] __aligned(8) = {
#include "fault_ext.inc"
};

/* and one that lists the shared objects a program needs */
static const uint8_t ldd_image[] __aligned(8) = {
#include "ldd_ext.inc"
};

#ifdef CONFIG_SAMPLE_TOYBOX_DYNAMIC
/* the dynamic linker in user mode, the program interpreter of both */
#define LDSO_PATH CONFIG_TOYBOX_IMAGE_INTERP
static const uint8_t ldso_image[] __aligned(8) = {
#include "ld_so.inc"
};
#else
#define LDSO_PATH ""
static const uint8_t ldso_image[1];
#endif

#ifdef CONFIG_LLEXT_LIBC_SHARED
/* the C library and the POSIX layer, shared objects the image and the commands need */
#define LIBC_PATH    "/lib/libc.so"
#define LIBPOSIX_PATH "/lib/libposix.so"
static const uint8_t libc_so_image[] __aligned(8) = {
#include "libc_so.inc"
};
static const uint8_t libposix_so_image[] __aligned(8) = {
#include "libposix_so.inc"
};

/* every thread's stack carries the thread-local block, the idle thread's as well */
BUILD_ASSERT(CONFIG_IDLE_STACK_SIZE >= 2 * CONFIG_THREAD_LOCAL_STORAGE_SLOTS * sizeof(uintptr_t),
	     "CONFIG_IDLE_STACK_SIZE leaves the idle thread no room beside its thread-local block");
#else
#define LIBC_PATH    ""
#define LIBPOSIX_PATH ""
static const uint8_t libc_so_image[1];
static const uint8_t libposix_so_image[1];
#endif

/* the commands the image provides: each is a /bin symlink to the binary */
static const char *const toybox_commands[] = {
#include "toybox_commands.inc"
};

#ifdef CONFIG_SAMPLE_TOYBOX_PROC_CONFIG
/* the build's configuration, gzip-compressed as Linux keeps it in /proc/config.gz */
static const unsigned char config_gz[] = {
#include "config_gz.inc"
};
#else
static const unsigned char config_gz[1];
#endif

/* the environment every spawned process starts with: a prompt naming user, host and directory */
static char *const spawn_env[] = {"PATH=/bin", "HOME=/root", "USER=root", "TERM=vt100",
				  "PS1=\\[\\e[1;32m\\]\\u@\\h\\[\\e[0m\\]:\\[\\e[1;34m\\]\\w\\[\\e[0m\\]\\$ ", NULL};

static int write_file(const char *path, const void *data, size_t len)
{
	struct fs_file_t f;
	int ret;

	fs_file_t_init(&f);
	ret = fs_open(&f, path, FS_O_CREATE | FS_O_WRITE);
	if (ret < 0) {
		printf("creating %s failed: %d\n", path, ret);
		return ret;
	}
	/* one fs block at a time: a single 100 KiB+ fs_write() to ext2 has
	 * been seen to corrupt the file's first blocks
	 */
	for (size_t off = 0; off < len;) {
		ssize_t n = fs_write(&f, (const uint8_t *)data + off, MIN(1024, len - off));

		if (n <= 0) {
			printf("writing %s at %zu failed: %zd\n", path, off, n);
			ret = -1;
			break;
		}
		off += n;
	}
	(void)fs_close(&f);

	return (ret < 0) ? ret : 0;
}

static int spawn_wait(const char *path, char *const argv[])
{
	pid_t pid;
	int status = 0;
	int ret;

	ret = posix_spawn(&pid, path, NULL, NULL, argv, spawn_env);
	if (ret != 0) {
		printf("posix_spawn() failed: %d\n", ret);
		return -1;
	}

	if (waitpid(pid, &status, 0) < 0) {
		printf("waitpid() failed: %d\n", errno);
		return -1;
	}

	if (WIFEXITED(status) && (WEXITSTATUS(status) != 0)) {
		printf("exit status: %d\n", WEXITSTATUS(status));
	} else if (WIFSIGNALED(status)) {
		printf("killed by signal %d\n", WTERMSIG(status));
	}

	return status;
}

/* echo the command line the way a shell would, then run it */
static int run(const char *path, char *const argv[])
{
	printf("\n$ %s", argv[0]);
	for (int i = 1; argv[i] != NULL; i++) {
		printf(" %s", argv[i]);
	}
	printf("\n");

	return spawn_wait(path, argv);
}

/* toybox dispatches on argv[0]: "toybox CMD ..." or the command name itself */
#define RUN(...)          run(TOYBOX_PATH, (char *const[]){"toybox", __VA_ARGS__, NULL})
#define RUN_AS(name, ...) run("/bin/" name, (char *const[]){name, __VA_ARGS__, NULL})

/* the scripted tour: what the command set and the shell can do */
static void tour(void)
{
	/* no arguments: list the available commands */
	run(TOYBOX_PATH, (char *const[]){"toybox", NULL});
	RUN("uname", "-a");
	RUN("echo", "hello", "world");
	RUN("cat", "/etc/motd");
	RUN("mkdir", "/tmp/scratch");
	RUN("pwd");
	RUN("ls", "--color", "-l", "/etc");
	RUN("printf", "hex of %d is %x\\n", "42", "42");
	RUN("seq", "3");
	RUN("wc", "/etc/motd");
	RUN("awk", "BEGIN { printf \"awk says %d\\n\", 6 * 7 }");

	/* symbolic links on ext2: create, read back, follow */
	RUN("ln", "-s", "motd", "/etc/motd.lnk");
	RUN("readlink", "/etc/motd.lnk");
	RUN("cat", "/etc/motd.lnk");

	/* a command run under its own name */
	RUN_AS("ls", "--color", "-l", "/bin/ls", "/bin/sh");
	RUN("sh", "-c", "ls --color /bin | wc -l");

	/* toysh: builtins, variables, globbing and control flow run in the
	 * shell process itself; external commands are forked where the platform
	 * has fork() and spawned elsewhere. Subshells and command substitution
	 * need fork().
	 */
	static const char init_sh[] = "echo toysh: hello from $0\n"
				      "uname -m\n"
				      "for f in /etc/*; do echo saw $f; done\n"
				      "ls --color /etc | cat\n"
				      "printf 'hex of 42 is %x\\n' 42\n"
				      "x=zephyr\n"
				      "case $x in z*) echo case matched $x ;; esac\n";

	if (write_file("/etc/init.sh", init_sh, strlen(init_sh)) == 0) {
		RUN("sh", "-c", "echo hello from toysh | cat");
		RUN("sh", "/etc/init.sh");
	}

	/* commands that run another: forked where the platform has fork(), spawned elsewhere */
	RUN("time", "-p", "echo", "timed");
	RUN("find", "/etc", "-name", "init.sh", "-exec", "echo", "found", "{}", ";");
	/* the mounted file systems, read from the mount table through <mntent.h> */
	RUN("df");
	/* tail -f follows a file by polling it: a line appended after it started comes out */
	RUN("sh", "-c", "echo follow me > /tmp/scratch/log; tail -f /tmp/scratch/log & sleep 1; "
	    "echo followed line >> /tmp/scratch/log; sleep 1; kill $!; echo tail -f stopped");

	RUN("ping", "-4", "-c", "1", "127.0.0.1");
	RUN("ping6", "-c", "1", "::1");
#ifdef CONFIG_PROCESS_VM
	/* subshells and command substitution fork() the shell */
	RUN("sh", "-c", "(echo subshell works); echo cmdsub $(echo works)");
	/* every substitution's subshell is collected: the loop outlives the process pools */
	RUN("sh", "-c",
	    "i=0; while [ $i -lt 20 ]; do x=$(echo $i); [ \"$x\" = \"$i\" ] || break; "
	    "i=$((i+1)); done; echo cmdsub loop $i");
#ifdef CONFIG_SAMPLE_TOYBOX_PROC_CONFIG
	/* a reader that leaves early ends the writer: its next write fails with EPIPE */
	RUN("sh", "-c", "zcat /proc/config.gz | head -n 5 > /tmp/scratch/config; "
	    "echo captured $(wc -l < /tmp/scratch/config) lines from /proc/config.gz");
#endif
	/* a block in a pipeline is a subshell: its loop runs there, beside three more children */
	RUN("sh", "-c", "for i in 1 2 3; do echo piped loop $i; done | cat | cat | tail -n 1");
#endif
#ifdef CONFIG_USERSPACE
	/* a user-mode process that faults is killed by the signal; the shell
	 * that ran it reports the death and goes on. In kernel mode the fault
	 * is the kernel's.
	 */
	run(FAULT_PATH, (char *const[]){"fault", NULL});
	RUN("sh", "-c", "fault; echo fault exited with $?");
#endif
#ifdef CONFIG_NET_CONFIG_SETTINGS
	/* a real interface is configured: reach past the loopback */
	RUN("ping", "-4", "-c", "1", CONFIG_NET_CONFIG_MY_IPV4_GW);
#ifdef CONFIG_NET_CONFIG_NEED_IPV6
	RUN("ping6", "-c", "1", "fec0::2");
#endif
#ifdef CONFIG_DNS_RESOLVER
	/* a name, through the resolver; the echo and the time need the host's internet */
	RUN("ping", "-4", "-c", "1", "www.google.com");
	RUN("sntp", "pool.ntp.org");
#endif
#endif

	printf("\ntoybox sample complete\n");
	printf("\nstarting an interactive shell\n");
}

#define MEASURE_RUNS 50

/*
 * What running a command costs: the first exec of the image reads it, the
 * next ones find its pages; what the runs leave mapped is the difference in
 * free frames, measured each time with the last process reaped.
 */
static void measure(void)
{
	const char *shape = IS_ENABLED(CONFIG_SAMPLE_TOYBOX_DYNAMIC)   ? "dynamic"
			    : IS_ENABLED(CONFIG_TOYBOX_IMAGE_SHARED) ? "static"
								     : "relocatable";
	size_t free_before = k_mem_free_get();
	size_t free_first = 0;
	uint32_t us[MEASURE_RUNS];
	uint32_t total = 0;
	uint32_t min = UINT32_MAX;
	uint32_t max = 0;

	printf("\nmeasure: image %s, %d runs of /bin/true\n", shape, MEASURE_RUNS);
	for (int i = 0; i < MEASURE_RUNS; i++) {
		uint32_t start = k_cycle_get_32();

		if (spawn_wait("/bin/true", (char *const[]){"true", NULL}) != 0) {
			printf("measure: run %d failed\n", i + 1);
			return;
		}
		us[i] = k_cyc_to_us_floor32(k_cycle_get_32() - start);
		if (i == 0) {
			free_first = k_mem_free_get();
		} else {
			total += us[i];
			min = MIN(min, us[i]);
			max = MAX(max, us[i]);
		}
	}
	printf("measure: first %u us, then %u us mean (%u min, %u max)\n", us[0],
	       total / (MEASURE_RUNS - 1), min, max);
	printf("measure: free frames %zu KiB before, %zu KiB after the first run, %zu KiB after %d "
	       "runs\n",
	       free_before / 1024, free_first / 1024, k_mem_free_get() / 1024, MEASURE_RUNS);
	printf("measure: done\n");
}

/*
 * The interactive shell leads a process group of its own, the console's foreground group:
 * Ctrl-C interrupts and Ctrl-\\ quits the command it runs.
 */
static void run_shell(void)
{
	char *const argv[] = {"toybox", "sh", NULL};
	posix_spawnattr_t attr;
	pid_t pid;
	int status;

	if ((posix_spawnattr_init(&attr) != 0) ||
	    (posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP) != 0) ||
	    (posix_spawnattr_setpgroup(&attr, 0) != 0) ||
	    (posix_spawn(&pid, TOYBOX_PATH, NULL, &attr, argv, spawn_env) != 0)) {
		printf("starting the shell failed\n");
		return;
	}
	(void)posix_spawnattr_destroy(&attr);
	if (tcsetpgrp(STDIN_FILENO, pid) != 0) {
		printf("tcsetpgrp() failed: %d\n", errno);
	}
	if (waitpid(pid, &status, 0) < 0) {
		printf("waitpid() failed: %d\n", errno);
	}
}

int main(void)
{
#ifdef CONFIG_USERSPACE
	/* what toybox's processes touch of the system's shared state: directory streams
	 * and the user and group databases
	 */
	extern struct k_mem_partition zvfs_dir_partition;
	extern struct k_mem_partition posix_system_database_partition;

	(void)k_mem_domain_add_partition(&k_mem_domain_default, &zvfs_dir_partition);
	(void)k_mem_domain_add_partition(&k_mem_domain_default, &posix_system_database_partition);
#endif /* CONFIG_USERSPACE */
	static const char passwd[] = "root:x:0:0:root:/root:/bin/sh\n";
	static const char group[] = "root:x:0:\n";
	static const char motd[] = "Hello from toybox on Zephyr!\n";
	static const char hostname[] = "zephyr\n";
	static const char hosts[] = "127.0.0.1 localhost\n::1 localhost ip6-localhost\n";
	static const char resolv_conf[] = "nameserver 8.8.8.8\nnameserver 2001:4860:4860::8888\n";
	const struct timespec built = {.tv_sec = SAMPLE_BUILD_TIME};
	int ret;

	/* the clock starts at the time the image was built, which the files made here take */
	(void)clock_settime(CLOCK_REALTIME, &built);

	ret = fs_mkfs(FS_EXT2, (uintptr_t)"RAM", NULL, 0);
	if (ret < 0) {
		printf("mkfs failed: %d\n", ret);
		return ret;
	}

	ret = fs_mount(&root_mnt);
	if (ret < 0) {
		printf("mount failed: %d\n", ret);
		return ret;
	}

	(void)fs_mkdir("/bin");
	(void)fs_mkdir("/dev");
	(void)fs_mkdir("/etc");
	(void)fs_mkdir("/root");
	(void)fs_mkdir("/tmp");

	if (write_file("/etc/passwd", passwd, strlen(passwd)) < 0 ||
	    write_file("/etc/group", group, strlen(group)) < 0 ||
	    write_file("/etc/motd", motd, strlen(motd)) < 0 ||
	    write_file("/etc/hostname", hostname, strlen(hostname)) < 0 ||
	    write_file("/etc/hosts", hosts, strlen(hosts)) < 0 ||
	    write_file("/etc/resolv.conf", resolv_conf, strlen(resolv_conf)) < 0 ||
	    write_file(TOYBOX_PATH, toybox_image, sizeof(toybox_image)) < 0 ||
	    write_file(FAULT_PATH, fault_image, sizeof(fault_image)) < 0 ||
	    write_file(LDD_PATH, ldd_image, sizeof(ldd_image)) < 0) {
		return -1;
	}
	if (IS_ENABLED(CONFIG_SAMPLE_TOYBOX_PROC_CONFIG)) {
		/* zcat /proc/config.gz prints the configuration the image was built with */
		(void)fs_mkdir("/proc");
		if (write_file("/proc/config.gz", config_gz, sizeof(config_gz)) < 0) {
			return -1;
		}
	}
	if (IS_ENABLED(CONFIG_SAMPLE_TOYBOX_DYNAMIC)) {
		/* the executables name it: the kernel starts them in it */
		(void)fs_mkdir("/lib");
		if (write_file(LDSO_PATH, ldso_image, sizeof(ldso_image)) < 0 ||
		    chmod(LDSO_PATH, 0755) != 0) {
			return -1;
		}
	}
	if (IS_ENABLED(CONFIG_LLEXT_LIBC_SHARED)) {
		(void)fs_mkdir("/lib");
		if (write_file(LIBC_PATH, libc_so_image, sizeof(libc_so_image)) < 0 ||
		    write_file(LIBPOSIX_PATH, libposix_so_image, sizeof(libposix_so_image)) < 0) {
			return -1;
		}
	}
	/* a file created by the file system API has no execute permission */
	if (chmod(TOYBOX_PATH, 0755) != 0 || chmod(FAULT_PATH, 0755) != 0 ||
	    chmod(LDD_PATH, 0755) != 0) {
		printf("chmod failed: %d\n", errno);
		return -1;
	}

	/* the usual install: each command is a /bin symlink to the binary,
	 * exec follows the link, and toybox dispatches on argv[0]
	 */
	for (size_t i = 0; i < ARRAY_SIZE(toybox_commands); i++) {
		char link[32];

		snprintf(link, sizeof(link), "/bin/%s", toybox_commands[i]);
		ret = fs_symlink("toybox", link);
		if (ret < 0) {
			printf("linking %s failed: %d\n", link, ret);
			return ret;
		}
	}
	printf("%zu commands linked in /bin\n", ARRAY_SIZE(toybox_commands));

	/* null, zero, full, tty and console: an open of a node reaches its device */
	if (zvfs_mkdevs("/dev") != 0) {
		printf("making the device nodes failed: %d\n", errno);
		return -1;
	}

	if (IS_ENABLED(CONFIG_SAMPLE_TOYBOX_MEASURE)) {
		measure();
	}
	if (IS_ENABLED(CONFIG_SAMPLE_TOYBOX_TOUR)) {
		tour();
	}

	/* and finally: a shell on the console. Ctrl-D or 'exit' leaves it. */
	run_shell();
	printf("goodbye\n");

	return 0;
}
