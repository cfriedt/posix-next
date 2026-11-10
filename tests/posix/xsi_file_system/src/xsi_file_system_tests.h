/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef POSIX_TESTS_XSI_FILE_SYSTEM_TESTS_H_
#define POSIX_TESTS_XSI_FILE_SYSTEM_TESTS_H_

#include <dirent.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

#include <zephyr/sys/zvfs_fs.h>
#include <zephyr/ztest.h>

#include "../../shared/linux_compat_test.h"

/*
 * The XSI File System option group stands alone: the fixture is built with the Zephyr file
 * system API in kernel mode, and the tests observe through ZVFS system calls, which every
 * POSIX file function bottoms out in, so the suite builds with the other groups off.
 */
#define FS_TMPDIR     "/tmp"
#define TEST_ROOT     FS_TMPDIR "/pxsifs"
/* TEST_ROOT, relative to FS_TMPDIR */
#define TEST_REL_ROOT "pxsifs"
#define TEST_FILE     TEST_ROOT "/file.txt"
#define TEST_DIR      TEST_ROOT "/dir"
#define TEST_SUB      TEST_DIR "/sub.txt"
#define TEST_DEEP     TEST_DIR "/deep"
#define TEST_LEAF     TEST_DEEP "/leaf.txt"
#define TEST_EMPTY    TEST_ROOT "/empty"
#define TEST_LINK     TEST_ROOT "/link"
#define TEST_DANGLING TEST_ROOT "/dangling"
#define TEST_NOENT    TEST_ROOT "/nope"
#define TEST_SCRATCH  TEST_ROOT "/scratch"
#define TEST_CONTENT  "The quick brown fox jumps over the lazy dog!"

/* objects nftw() finds below TEST_ROOT, the root included */
#define TEST_TREE_OBJECTS 9

/*
 * The suite observes the file system beside the group under test: through ZVFS on Zephyr,
 * where POSIX_FILE_SYSTEM is deliberately off, and through the host libc on native_sim.
 * A directory stream yields its entries' names, "." and ".." left out.
 */
#ifdef CONFIG_NATIVE_LIBC
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static inline int tfs_open(const char *path)
{
	return open(path, O_RDWR);
}
static inline int tfs_create(const char *path)
{
	return open(path, O_RDWR | O_CREAT | O_EXCL, 0600);
}
static inline off_t tfs_seek(int fd, off_t offset)
{
	return lseek(fd, offset, SEEK_SET);
}
static inline ssize_t tfs_write(int fd, const void *buf, size_t count)
{
	return write(fd, buf, count);
}
static inline int tfs_close(int fd)
{
	return close(fd);
}
static inline int tfs_unlink(const char *path)
{
	return unlink(path);
}
static inline int tfs_chdir(const char *path)
{
	return chdir(path);
}
static inline int tfs_getcwd(char *buf, size_t size)
{
	return (getcwd(buf, size) == NULL) ? -1 : 0;
}
static inline int tfs_exists(const char *path)
{
	return access(path, F_OK);
}
/* 0: not there; otherwise the type, and the size when asked */
static inline int tfs_stat(const char *path, bool *fifo, bool *regular, off_t *size)
{
	struct stat st;

	if (stat(path, &st) < 0) {
		return -1;
	}
	*fifo = S_ISFIFO(st.st_mode);
	*regular = S_ISREG(st.st_mode);
	if (size != NULL) {
		*size = st.st_size;
	}
	return 0;
}
static inline DIR *tfs_opendir(const char *path)
{
	return opendir(path);
}
static inline const char *tfs_readdir(DIR *d)
{
	struct dirent *e;

	while (((e = readdir(d)) != NULL) &&
	       ((strcmp(e->d_name, ".") == 0) || (strcmp(e->d_name, "..") == 0))) {
	}
	return (e == NULL) ? NULL : e->d_name;
}
static inline int tfs_rewinddir(DIR *d)
{
	rewinddir(d);
	return 0;
}
static inline int tfs_closedir(DIR *d)
{
	return closedir(d);
}
#else
static inline int tfs_open(const char *path)
{
	return zvfs_open(path, ZVFS_O_RDWR, 0);
}
static inline int tfs_create(const char *path)
{
	return zvfs_open(path, ZVFS_O_RDWR | ZVFS_O_CREAT | ZVFS_O_EXCL, 0600);
}
static inline off_t tfs_seek(int fd, off_t offset)
{
	return zvfs_lseek(fd, offset, ZVFS_SEEK_SET);
}
static inline ssize_t tfs_write(int fd, const void *buf, size_t count)
{
	return zvfs_write(fd, buf, count);
}
static inline int tfs_close(int fd)
{
	return zvfs_close(fd);
}
static inline int tfs_unlink(const char *path)
{
	return zvfs_unlink(path);
}
static inline int tfs_chdir(const char *path)
{
	return zvfs_chdir(path);
}
static inline int tfs_getcwd(char *buf, size_t size)
{
	return zvfs_getcwd(buf, size);
}
static inline int tfs_exists(const char *path)
{
	return zvfs_access(path, ZVFS_F_OK);
}
static inline int tfs_stat(const char *path, bool *fifo, bool *regular, off_t *size)
{
	struct zvfs_stat st;

	if (zvfs_stat(path, &st) < 0) {
		return -1;
	}
	*fifo = (st.mode & ZVFS_MODE_IFMT) == ZVFS_MODE_IFIFO;
	*regular = (st.mode & ZVFS_MODE_IFMT) == ZVFS_MODE_IFREG;
	if (size != NULL) {
		*size = st.size;
	}
	return 0;
}
static inline DIR *tfs_opendir(const char *path)
{
	return zvfs_opendir(path);
}
static inline const char *tfs_readdir(DIR *d)
{
	return (zvfs_readdir(d->fd, &d->ent) == 0) ? d->ent.d_name : NULL;
}
static inline int tfs_rewinddir(DIR *d)
{
	return zvfs_rewinddir(d->fd);
}
static inline int tfs_closedir(DIR *d)
{
	return zvfs_close(d->fd);
}
#endif /* CONFIG_NATIVE_LIBC */

#endif /* POSIX_TESTS_XSI_FILE_SYSTEM_TESTS_H_ */
