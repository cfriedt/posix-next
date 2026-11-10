/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <regex.h>
#include <string.h>

#include <zephyr/ztest.h>

static void regerror_reports_size(void)
{
	int err;
	size_t needed;
	regex_t re;
	char buf[128];

	err = regcomp(&re, "(abc", REG_EXTENDED);
	zassert_equal(err, REG_EPAREN);

	/* with errbuf_size 0, the return value is the size needed */
	needed = regerror(err, &re, NULL, 0);
	zassert_true(needed > 1);
	zassert_true(needed <= sizeof(buf));

	zassert_equal(regerror(err, &re, buf, sizeof(buf)), needed);
	zassert_equal(strlen(buf) + 1, needed);
}

static void regerror_truncates(void)
{
	regex_t re;
	char small[4];

	zassert_ok(regcomp(&re, "abc", 0));

	/* a too-small buffer yields a null-terminated truncated message */
	zassert_true(regerror(REG_NOMATCH, &re, small, sizeof(small)) > sizeof(small));
	zassert_equal(strlen(small), sizeof(small) - 1);
	regfree(&re);
}

static void regerror_messages(void)
{
	char buf[128];
	char prev[128] = "";

	/* every error code has its own message, independent of the regex_t */
	for (int code = REG_NOMATCH; code <= REG_BADRPT; code++) {
		zassert_equal(regerror(code, NULL, buf, sizeof(buf)), strlen(buf) + 1);
		zassert_true(strlen(buf) > 0, "code %d has no message", code);
		zassert_true(strcmp(buf, prev) != 0, "code %d repeats the message of %d", code,
			     code - 1);
		strcpy(prev, buf);
	}
}

#ifndef CONFIG_NATIVE_LIBC
static void regerror_extensions(void)
{
	regex_t re;
	char buf[64];

	/* REG_ITOA converts a code to its name, REG_ATOI a name to its code */
	zassert_equal(regerror(REG_ITOA | REG_EPAREN, NULL, buf, sizeof(buf)), strlen(buf) + 1);
	zassert_str_equal(buf, "REG_EPAREN");
	zassert_equal(regerror(REG_ITOA | 0xc8, NULL, buf, sizeof(buf)), strlen(buf) + 1);
	zassert_str_equal(buf, "REG_0xc8");

	re.re_endp = "REG_EBRACK";
	zassert_equal(regerror(REG_ATOI, &re, buf, sizeof(buf)), 2);
	zassert_str_equal(buf, "7");
	re.re_endp = "REG_BOGUS";
	zassert_equal(regerror(REG_ATOI, &re, buf, sizeof(buf)), 2);
	zassert_str_equal(buf, "0");

	/* an unknown code has a message too */
	zassert_equal(regerror(0xc8, NULL, buf, sizeof(buf)), strlen(buf) + 1);
	zassert_not_null(strstr(buf, "unknown"));
}
#endif /* CONFIG_NATIVE_LIBC */

ZTEST(posix_regexp, test_regerror)
{
	regerror_reports_size();
	regerror_truncates();
	regerror_messages();
#ifndef CONFIG_NATIVE_LIBC
	regerror_extensions();
#endif
}
