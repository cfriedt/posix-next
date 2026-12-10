/*
 * Copyright The Zephyr Project Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include <zephyr/sys/util.h>
#include <zephyr/ztest.h>

#include "../../shared/linux_compat_test.h"

#ifdef CONFIG_NATIVE_LIBC
#define LIBDIR DL_LIB_DIR
#else
#include <zephyr/fs/fs.h>
#include <zephyr/sys/zvfs.h>
#include <zephyr/sys/zvfs_fs.h>

#define LIBDIR "/tmp/lib"
#define ENVDIR "/tmp/env"

static const uint8_t libdltest_so[] __aligned(8) = {
#include "libdltest.inc"
};
static const uint8_t libdluser_so[] __aligned(8) = {
#include "libdluser.inc"
};
static const uint8_t libdlnext_so[] __aligned(8) = {
#include "libdlnext.inc"
};
static const uint8_t libdltls_so[] __aligned(8) = {
#include "libdltls.inc"
};

static struct fs_mount_t fs_mnt = {
	.type = FS_TMPFS,
	.mnt_point = "/tmp",
};
#endif

#define LIBDLTEST LIBDIR "/libdltest.so"
#define LIBDLTLS  LIBDIR "/libdltls.so"
#define LIBDLUSER LIBDIR "/libdluser.so"
#define LIBDLNEXT LIBDIR "/libdlnext.so"

/* the message's arguments are evaluated whatever the outcome: the error is read on failure only */
static void *open_ok(const char *file, int mode)
{
	void *handle = dlopen(file, mode);

	if (handle == NULL) {
		zassert_not_null(handle, "dlopen(%s, %#x): %s", file, mode, dlerror());
	}

	return handle;
}

static void *sym_ok(void *handle, const char *name)
{
	void *addr = dlsym(handle, name);

	if (addr == NULL) {
		zassert_not_null(addr, "dlsym(%s): %s", name, dlerror());
	}

	return addr;
}

/* an error is pending and names @a what; reading it clears it */
static void expect_error(const char *what)
{
	const char *msg = dlerror();

	zassert_not_null(msg, "no error for %s", what);
	zassert_not_null(strstr(msg, what), "'%s' does not name %s", msg, what);
	zassert_is_null(dlerror(), "the error was not cleared by reading it");
}

static ZTEST_BMEM int fini_seen;

static void fini_hook(int marker)
{
	fini_seen = marker;
}

/* the program itself: a handle on the global scope */
static void dlopen_self(void)
{
	void *self = open_ok(NULL, RTLD_NOW);

	zassert_not_null(sym_ok(self, "dlopen"));
	zassert_ok(dlclose(self));
}

/* a file that is not there, a file that is not an object */
static void dlopen_refused(void)
{
	zassert_is_null(dlopen(LIBDIR "/nope.so", RTLD_NOW));
	expect_error("nope.so");
	zassert_is_null(dlopen(LIBDIR "/text.txt", RTLD_NOW));
	expect_error("text.txt");
}

/* one object however often it is opened; lazy and now alike */
static void dlopen_once(void)
{
	void *test = open_ok(LIBDLTEST, RTLD_NOW);
	void *again = open_ok(LIBDLTEST, RTLD_LAZY);

	zassert_equal(again, test, "a second open gave another handle");
	zassert_ok(dlclose(again));
	zassert_ok(dlclose(test));
}

/* a needed object comes with the one that needs it */
static void dlopen_needed(void)
{
	void *user = open_ok(LIBDLUSER, RTLD_NOW);
	int (*dl_twice)(int) = sym_ok(user, "dl_twice");
	int *dl_counter = sym_ok(user, "dl_counter");

	zassert_equal(dl_twice(3), 6);
	zassert_equal(*dl_counter, 1, "libdluser's libdltest is not the one in its closure");
	zassert_ok(dlclose(user));
}

/* local by default; global on request, and from then on */
static void dlopen_scope(void)
{
	void *test = open_ok(LIBDLTEST, RTLD_NOW);

	zassert_is_null(dlsym(RTLD_DEFAULT, "dl_add"), "a local object is in the global scope");
	expect_error("dl_add");
	zassert_equal(open_ok(LIBDLTEST, RTLD_NOW | RTLD_GLOBAL), test);
	zassert_equal(sym_ok(RTLD_DEFAULT, "dl_add"), sym_ok(test, "dl_add"));
	zassert_ok(dlclose(test));
	zassert_ok(dlclose(test));
}

/* constructors run at the first open */
static void dlopen_init(void)
{
	void *test = open_ok(LIBDLTEST, RTLD_NOW);
	int (*dl_init_marker)(void) = sym_ok(test, "dl_init_marker");

	zassert_equal(dl_init_marker(), 1, "the constructor did not run");
	zassert_ok(dlclose(test));
}

#ifndef CONFIG_NATIVE_LIBC
/* a name without a slash: the kernel's directories, LD_LIBRARY_PATH's before them */
static void dlopen_search(void)
{
	void *test = open_ok("libdltest.so", RTLD_NOW);

	zassert_equal(open_ok(LIBDLTEST, RTLD_NOW), test, "the search found another object");
	zassert_ok(dlclose(test));
	zassert_ok(dlclose(test));
#ifdef CONFIG_POSIX_DYNAMIC_LINKING_LD_LIBRARY_PATH
	zassert_is_null(dlopen("libdlenv.so", RTLD_NOW), "an object off the search path opened");
	expect_error("libdlenv.so");
	zassert_ok(setenv("LD_LIBRARY_PATH", "/tmp/nowhere:" ENVDIR, 1));
	test = open_ok("libdlenv.so", RTLD_NOW);
	zassert_ok(unsetenv("LD_LIBRARY_PATH"));
	zassert_ok(dlclose(test));
#endif
}
#endif

/* shared between the user-mode test and the thread it makes: a thread's stack is its own */
static ZTEST_BMEM int (*dl_tls_bump_fn)(void);
static ZTEST_BMEM int dl_tls_seen;

static void *dlopen_tls_thread(void *arg)
{
	ARG_UNUSED(arg);
	/* its own copy, with the image */
	dl_tls_seen = dl_tls_bump_fn();

	return NULL;
}

/* an object's thread-local variable: the image in every thread, a copy per thread */
static void dlopen_tls(void)
{
	void *tls = open_ok(LIBDLTLS, RTLD_NOW);
	int *(*addr)(void) = dlsym(tls, "dl_tls_addr");
	pthread_t thread;
	int ret;

	dl_tls_bump_fn = dlsym(tls, "dl_tls_bump");
	zassert_not_null(addr);
	zassert_not_null(dl_tls_bump_fn);
	zassert_equal(*addr(), 7, "the image: %d", *addr());
	zassert_equal(dl_tls_bump_fn(), 8);
	dl_tls_seen = 0;
	ret = pthread_create(&thread, NULL, dlopen_tls_thread, NULL);
	zassert_ok(ret, "pthread_create: %d", ret);
	zassert_ok(pthread_join(thread, NULL));
	zassert_equal(dl_tls_seen, 8, "the new thread saw %d", dl_tls_seen);
	zassert_equal(*addr(), 8, "the new thread's bump reached this one");
	zassert_ok(dlclose(tls));
}

ZTEST_USER(posix_dynamic_linking, test_dlopen)
{
	dlopen_self();
	dlopen_refused();
	dlopen_once();
	dlopen_needed();
	dlopen_scope();
	dlopen_init();
	dlopen_tls();
	IF_NOT_NATIVE_LIBC(dlopen_search();)
}

/* a handle: the object and the objects it needs */
static void dlsym_handle(void)
{
	void *test = open_ok(LIBDLTEST, RTLD_NOW);
	void *user = open_ok(LIBDLUSER, RTLD_NOW);
	int (*dl_add)(int, int) = sym_ok(test, "dl_add");
	const char *(*dl_who)(void) = sym_ok(test, "dl_who");

	zassert_equal(dl_add(2, 3), 5);
	zassert_str_equal(dl_who(), "libdltest");
	zassert_equal(sym_ok(user, "dl_add"), (void *)dl_add, "libdluser's libdltest is another");
	zassert_is_null(dlsym(test, "dl_twice"), "a handle names what needs it");
	expect_error("dl_twice");
	zassert_is_null(dlsym(test, "no_such_symbol"));
	expect_error("no_such_symbol");
	zassert_ok(dlclose(user));
	zassert_ok(dlclose(test));
}

/*
 * The global scope, and the objects after the caller's. The host's loader
 * differs here: its RTLD_NEXT searches the scope of the caller's loader, so
 * from an object the program opened it finds nothing, and the position of an
 * object reopened global in its global list is its own business.
 */
static void dlsym_scope(void)
{
	void *next = open_ok(LIBDLNEXT, RTLD_NOW | RTLD_GLOBAL);
	void *test = open_ok(LIBDLTEST, RTLD_NOW | RTLD_GLOBAL);
	void *(*dl_who_next)(void) = sym_ok(next, "dl_who_next");
	const char *(*dl_who)(void);

	zassert_not_null(sym_ok(RTLD_DEFAULT, "dlerror"));
	zassert_not_null(sym_ok(RTLD_DEFAULT, "dl_who"));
	IF_NOT_NATIVE_LIBC(zassert_equal(sym_ok(RTLD_DEFAULT, "dl_who"), sym_ok(next, "dl_who"),
					 "the global scope is not in load order");)
	/* from libdlnext, the next dl_who is libdltest's, loaded after it */
	dl_who = dl_who_next();
	if (!IS_ENABLED(CONFIG_NATIVE_LIBC)) {
		if (dl_who == NULL) {
			zassert_not_null(dl_who, "RTLD_NEXT found nothing: %s", dlerror());
		}
		zassert_equal((void *)dl_who, sym_ok(test, "dl_who"));
		zassert_str_equal(dl_who(), "libdltest");
	}
	zassert_ok(dlclose(test));
	zassert_ok(dlclose(next));
}

#ifndef CONFIG_NATIVE_LIBC
/* a handle that is not one; the host's loader dereferences a stale handle */
static void dlsym_stale(void)
{
	void *test = open_ok(LIBDLTEST, RTLD_NOW);

	zassert_ok(dlclose(test));
	zassert_is_null(dlsym(test, "dl_add"));
	expect_error("handle");
	zassert_is_null(dlsym((void *)0x1000, "dl_add"));
	expect_error("handle");
}
#endif

ZTEST_USER(posix_dynamic_linking, test_dlsym)
{
	dlsym_handle();
	dlsym_scope();
	IF_NOT_NATIVE_LIBC(dlsym_stale();)
}

/* every open is a reference; the last close unloads, destructors first */
static void dlclose_last(void)
{
	void *test = open_ok(LIBDLTEST, RTLD_NOW);
	int *dl_counter = sym_ok(test, "dl_counter");

	zassert_equal(open_ok(LIBDLTEST, RTLD_NOW), test);
	*dl_counter = 5;
	*(void (**)(int))sym_ok(test, "dl_fini_hook") = fini_hook;
	fini_seen = 0;
	zassert_ok(dlclose(test));
	zassert_equal(fini_seen, 0, "the destructor ran before the last close");
	zassert_equal(*(int *)sym_ok(test, "dl_counter"), 5);
	zassert_ok(dlclose(test));
	zassert_equal(fini_seen, 1, "the destructor did not run, or before the constructor");
	/* the object comes back as new */
	test = open_ok(LIBDLTEST, RTLD_NOW);
	zassert_equal(*(int *)sym_ok(test, "dl_counter"), 0, "a reopened object kept its data");
	zassert_ok(dlclose(test));
}

/* the needed objects of the last reference go too */
static void dlclose_needed(void)
{
	void *user = open_ok(LIBDLUSER, RTLD_NOW);

	*(void (**)(int))sym_ok(user, "dl_fini_hook") = fini_hook;
	fini_seen = 0;
	zassert_ok(dlclose(user));
	zassert_equal(fini_seen, 1, "libdltest did not go with libdluser");
}

#ifndef CONFIG_NATIVE_LIBC
/* a handle that is not one; the host's loader dereferences a stale handle */
static void dlclose_stale(void)
{
	void *test = open_ok(LIBDLTEST, RTLD_NOW);

	zassert_ok(dlclose(test));
	zassert_not_equal(dlclose(test), 0);
	expect_error("handle");
	zassert_not_equal(dlclose((void *)0x1000), 0);
	expect_error("handle");
}
#endif

ZTEST_USER(posix_dynamic_linking, test_dlclose)
{
	dlclose_last();
	dlclose_needed();
	IF_NOT_NATIVE_LIBC(dlclose_stale();)
}

ZTEST_USER(posix_dynamic_linking, test_dlerror)
{
	void *test;

	(void)dlerror();
	zassert_is_null(dlerror(), "an error with nothing failed");
	/* a failure's text, once */
	zassert_is_null(dlopen(LIBDIR "/nope.so", RTLD_NOW));
	expect_error("nope.so");
	/* the newest failure wins */
	zassert_is_null(dlopen(LIBDIR "/nope.so", RTLD_NOW));
	test = open_ok(LIBDLTEST, RTLD_NOW);
	zassert_is_null(dlsym(test, "no_such_symbol"));
	expect_error("no_such_symbol");
	/* a success leaves a pending error, as POSIX has it; the host's loader clears it */
	zassert_is_null(dlopen(LIBDIR "/nope.so", RTLD_NOW));
	zassert_equal(open_ok(LIBDLTEST, RTLD_NOW), test);
	IF_NOT_NATIVE_LIBC(expect_error("nope.so");)
	(void)dlerror();
	zassert_ok(dlclose(test));
	zassert_ok(dlclose(test));
}

#ifndef CONFIG_NATIVE_LIBC
static void write_file(const char *path, const void *data, size_t len)
{
	int fd = zvfs_open(path, ZVFS_O_WRONLY | ZVFS_O_CREAT | ZVFS_O_TRUNC, 0600);

	zassert_true(fd >= 0, "creating %s failed", path);
	zassert_equal(zvfs_write(fd, data, len), (ssize_t)len, "writing %s failed", path);
	zassert_ok(zvfs_close(fd));
}
#endif

static void *suite_setup(void)
{
#ifndef CONFIG_NATIVE_LIBC
	zassert_ok(fs_mount(&fs_mnt));
	zassert_ok(fs_mkdir(LIBDIR));
	write_file(LIBDLTEST, libdltest_so, sizeof(libdltest_so));
	write_file(LIBDLUSER, libdluser_so, sizeof(libdluser_so));
	write_file(LIBDLNEXT, libdlnext_so, sizeof(libdlnext_so));
	write_file(LIBDLTLS, libdltls_so, sizeof(libdltls_so));
	write_file(LIBDIR "/text.txt", "not an object\n", 14);
	/* the same object under another name, off the kernel's search path */
	zassert_ok(fs_mkdir(ENVDIR));
	write_file(ENVDIR "/libdlenv.so", libdltest_so, sizeof(libdltest_so));
#endif

	return NULL;
}

static void suite_teardown(void *arg)
{
	ARG_UNUSED(arg);
#ifndef CONFIG_NATIVE_LIBC
	(void)fs_unmount(&fs_mnt);
#endif
}

ZTEST_SUITE(posix_dynamic_linking, NULL, suite_setup, NULL, NULL, suite_teardown);
