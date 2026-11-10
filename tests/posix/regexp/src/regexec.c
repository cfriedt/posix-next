/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <regex.h>
#include <string.h>

#include <zephyr/ztest.h>

#define UNSET (-7)

static void expect_match(const regmatch_t *m, regoff_t so, regoff_t eo)
{
	zassert_equal(m->rm_so, so, "rm_so %d, expected %d", (int)m->rm_so, (int)so);
	zassert_equal(m->rm_eo, eo, "rm_eo %d, expected %d", (int)m->rm_eo, (int)eo);
}

static void regexec_literal(void)
{
	regex_t re;
	regmatch_t pmatch[1];

	zassert_ok(regcomp(&re, "hello", 0));
	zassert_ok(regexec(&re, "say hello world", 0, NULL, 0));
	zassert_equal(regexec(&re, "goodbye", 0, NULL, 0), REG_NOMATCH);

	/* partial occurrences of the literal before the real one */
	zassert_ok(regexec(&re, "helloxhellhelohello", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 5);
	zassert_ok(regexec(&re, "xxxoxhellhelohello", 1, pmatch, 0));
	expect_match(&pmatch[0], 13, 18);
	zassert_equal(regexec(&re, "helhellxhell", 0, NULL, 0), REG_NOMATCH);
	zassert_ok(regexec(&re, "jello hello", 1, pmatch, 0));
	expect_match(&pmatch[0], 6, 11);
	regfree(&re);

	/* a literal of repeated characters */
	zassert_ok(regcomp(&re, "aaaa", 0));
	zassert_ok(regexec(&re, "baaaab", 1, pmatch, 0));
	expect_match(&pmatch[0], 1, 5);
	zassert_equal(regexec(&re, "aaabaaa", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* a short literal */
	zassert_ok(regcomp(&re, "ab", 0));
	zassert_ok(regexec(&re, "cab", 0, NULL, 0));
	zassert_equal(regexec(&re, "ba", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* the empty string matches an expression that can match nothing */
	zassert_ok(regcomp(&re, "x*", REG_EXTENDED));
	zassert_ok(regexec(&re, "", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 0);
	zassert_ok(regexec(&re, "yxx", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 0);
	regfree(&re);
}

static void regexec_subexpressions(void)
{
	regex_t re;
	regmatch_t pmatch[4];

	zassert_ok(regcomp(&re, "([a-z]+)([0-9]+)", REG_EXTENDED));
	zassert_ok(regexec(&re, "__abc123def", 3, pmatch, 0));

	/* leftmost-longest: the whole match and both captures */
	expect_match(&pmatch[0], 2, 8);
	expect_match(&pmatch[1], 2, 5);
	expect_match(&pmatch[2], 5, 8);
	regfree(&re);

	/* only nmatch elements are filled in; those beyond re_nsub are unset */
	zassert_ok(regcomp(&re, "(a)(b)?", REG_EXTENDED));
	zassert_ok(regexec(&re, "xa", ARRAY_SIZE(pmatch), pmatch, 0));
	expect_match(&pmatch[0], 1, 2);
	expect_match(&pmatch[1], 1, 2);
	expect_match(&pmatch[2], -1, -1);
	expect_match(&pmatch[3], -1, -1);
	pmatch[1].rm_so = UNSET;
	zassert_ok(regexec(&re, "ab", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 2);
	zassert_equal(pmatch[1].rm_so, UNSET);
	regfree(&re);

	/* literals, anchors and alternatives inside groups */
	zassert_ok(regcomp(&re, "^(ab)(c$)", REG_EXTENDED));
	zassert_ok(regexec(&re, "abc", 3, pmatch, 0));
	expect_match(&pmatch[1], 0, 2);
	expect_match(&pmatch[2], 2, 3);
	regfree(&re);

	zassert_ok(regcomp(&re, "(a|bc)(d)", REG_EXTENDED));
	zassert_ok(regexec(&re, "xbcd", 3, pmatch, 0));
	expect_match(&pmatch[0], 1, 4);
	expect_match(&pmatch[1], 1, 3);
	expect_match(&pmatch[2], 3, 4);
	zassert_ok(regexec(&re, "ad", 3, pmatch, 0));
	expect_match(&pmatch[1], 0, 1);
	regfree(&re);

	zassert_ok(regcomp(&re, "(a|b|c)(d)", REG_EXTENDED));
	zassert_ok(regexec(&re, "cd", 3, pmatch, 0));
	expect_match(&pmatch[1], 0, 1);
	expect_match(&pmatch[2], 1, 2);
	regfree(&re);

	zassert_ok(regcomp(&re, "(ab|a)(c|bcd)(d*)", REG_EXTENDED));
	zassert_ok(regexec(&re, "abcd", 4, pmatch, 0));
	expect_match(&pmatch[1], 0, 2);
	expect_match(&pmatch[2], 2, 3);
	expect_match(&pmatch[3], 3, 4);
	regfree(&re);

	/* a group that did not participate in the match is unset */
	zassert_ok(regcomp(&re, "(a)|(b)", REG_EXTENDED));
	zassert_ok(regexec(&re, "b", 3, pmatch, 0));
	expect_match(&pmatch[1], -1, -1);
	expect_match(&pmatch[2], 0, 1);
	regfree(&re);

	/* REG_NOSUB leaves pmatch alone */
	zassert_ok(regcomp(&re, "(a)", REG_EXTENDED | REG_NOSUB));
	pmatch[0].rm_so = UNSET;
	zassert_ok(regexec(&re, "a", 2, pmatch, 0));
	zassert_equal(pmatch[0].rm_so, UNSET);
	regfree(&re);
}

static void regexec_repetition(void)
{
	regex_t re;
	regmatch_t pmatch[3];

	/* an earlier group gives back characters so that a later one can match */
	zassert_ok(regcomp(&re, "(a*)(a)", REG_EXTENDED));
	zassert_ok(regexec(&re, "aa", 3, pmatch, 0));
	expect_match(&pmatch[1], 0, 1);
	expect_match(&pmatch[2], 1, 2);
	regfree(&re);

	zassert_ok(regcomp(&re, "(a+)(a)", REG_EXTENDED));
	zassert_ok(regexec(&re, "aaa", 3, pmatch, 0));
	expect_match(&pmatch[1], 0, 2);
	expect_match(&pmatch[2], 2, 3);
	regfree(&re);

	/* the match starts at the first position from which the whole expression matches */
	zassert_ok(regcomp(&re, "b*ab", REG_EXTENDED));
	zassert_ok(regexec(&re, "aab", 1, pmatch, 0));
	expect_match(&pmatch[0], 1, 3);
	regfree(&re);

	/* an alternative that can match nothing does not move the start past a real match */
	zassert_ok(regcomp(&re, "(a*|b)$", REG_EXTENDED));
	zassert_ok(regexec(&re, "aab", 2, pmatch, 0));
	expect_match(&pmatch[0], 2, 3);
	expect_match(&pmatch[1], 2, 3);
	zassert_ok(regexec(&re, "ba", 2, pmatch, 0));
	expect_match(&pmatch[0], 1, 2);
	regfree(&re);

	/* a repeated group reports its last iteration */
	zassert_ok(regcomp(&re, "(ab)*c", REG_EXTENDED));
	zassert_ok(regexec(&re, "ababc", 2, pmatch, 0));
	expect_match(&pmatch[0], 0, 5);
	expect_match(&pmatch[1], 2, 4);
	zassert_ok(regexec(&re, "c", 2, pmatch, 0));
	expect_match(&pmatch[1], -1, -1);
	regfree(&re);

	zassert_ok(regcomp(&re, "(a){2,3}(b)?", REG_EXTENDED));
	zassert_ok(regexec(&re, "aaaa", 3, pmatch, 0));
	expect_match(&pmatch[0], 0, 3);
	expect_match(&pmatch[1], 2, 3);
	expect_match(&pmatch[2], -1, -1);
	zassert_ok(regexec(&re, "aab", 3, pmatch, 0));
	expect_match(&pmatch[0], 0, 3);
	expect_match(&pmatch[1], 1, 2);
	expect_match(&pmatch[2], 2, 3);
	zassert_equal(regexec(&re, "ab", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* intervals in a BRE */
	zassert_ok(regcomp(&re, "^a\\{2,\\}b\\{0,1\\}$", 0));
	zassert_ok(regexec(&re, "aaaa", 0, NULL, 0));
	zassert_ok(regexec(&re, "aab", 0, NULL, 0));
	zassert_equal(regexec(&re, "ab", 0, NULL, 0), REG_NOMATCH);
	zassert_equal(regexec(&re, "aabb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);
}

static void regexec_icase(void)
{
	regex_t re;
	regmatch_t pmatch[2];

	zassert_ok(regcomp(&re, "hello", REG_ICASE));
	zassert_ok(regexec(&re, "HeLLo", 0, NULL, 0));
	regfree(&re);

	zassert_ok(regcomp(&re, "(w[o]r)ld", REG_EXTENDED | REG_ICASE));
	zassert_ok(regexec(&re, "hello WORLD", 2, pmatch, 0));
	expect_match(&pmatch[1], 6, 9);
	regfree(&re);
}

static void regexec_newline(void)
{
	regex_t re;
	regmatch_t pmatch[1];

	zassert_ok(regcomp(&re, "^b", REG_EXTENDED));
	zassert_equal(regexec(&re, "a\nb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	zassert_ok(regcomp(&re, "^b", REG_EXTENDED | REG_NEWLINE));
	zassert_ok(regexec(&re, "a\nb", 0, NULL, 0));
	regfree(&re);

	/* without REG_NEWLINE a newline is an ordinary character */
	zassert_ok(regcomp(&re, "a.$", REG_EXTENDED));
	zassert_ok(regexec(&re, "a\n", 0, NULL, 0));
	zassert_equal(regexec(&re, "a\nb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* with it, '$' matches before a newline and '^' after one */
	zassert_ok(regcomp(&re, "^b$", REG_EXTENDED | REG_NEWLINE));
	zassert_ok(regexec(&re, "a\nb\nc", 1, pmatch, 0));
	expect_match(&pmatch[0], 2, 3);
	zassert_ok(regexec(&re, "a\nb\nc", 0, NULL, REG_NOTBOL | REG_NOTEOL));
	zassert_equal(regexec(&re, "a\nbc", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);
}

static void regexec_anchoring_eflags(void)
{
	regex_t re;

	zassert_ok(regcomp(&re, "^abc", REG_EXTENDED));
	zassert_ok(regexec(&re, "abc", 0, NULL, 0));
	zassert_equal(regexec(&re, "abc", 0, NULL, REG_NOTBOL), REG_NOMATCH);
	regfree(&re);

	zassert_ok(regcomp(&re, "abc$", REG_EXTENDED));
	zassert_ok(regexec(&re, "abc", 0, NULL, 0));
	zassert_equal(regexec(&re, "abc", 0, NULL, REG_NOTEOL), REG_NOMATCH);
	regfree(&re);
}

static void regexec_startend(void)
{
	regex_t re;
	regmatch_t pmatch[1];
	const char *string = "bb-abbb-bb";

	zassert_ok(regcomp(&re, "b+", REG_EXTENDED));

	/* only the bounded substring is searched; offsets stay relative to string */
	pmatch[0].rm_so = 3;
	pmatch[0].rm_eo = 7;
	zassert_ok(regexec(&re, string, 1, pmatch, REG_STARTEND));
	expect_match(&pmatch[0], 4, 7);

	pmatch[0].rm_so = 2;
	pmatch[0].rm_eo = 4;
	zassert_equal(regexec(&re, string, 1, pmatch, REG_STARTEND), REG_NOMATCH);

	pmatch[0].rm_so = 3;
	pmatch[0].rm_eo = 3;
	zassert_equal(regexec(&re, string, 1, pmatch, REG_STARTEND), REG_NOMATCH);

#ifndef CONFIG_NATIVE_LIBC
	pmatch[0].rm_so = 4;
	pmatch[0].rm_eo = 3;
	zassert_equal(regexec(&re, string, 1, pmatch, REG_STARTEND), REG_INVARG);
#endif
	regfree(&re);
}

static void regexec_backreferences(void)
{
	regex_t re;
	regmatch_t pmatch[3];

	zassert_ok(regcomp(&re, "\\(a*\\)b\\1", 0));
	zassert_ok(regexec(&re, "xaabaay", 2, pmatch, 0));
	expect_match(&pmatch[0], 1, 6);
	expect_match(&pmatch[1], 1, 3);
	regfree(&re);

	/* a candidate whose back-reference fails is retried from a later start */
	zassert_ok(regcomp(&re, "\\(a\\)b\\1", 0));
	zassert_ok(regexec(&re, "abxaba", 2, pmatch, 0));
	expect_match(&pmatch[0], 3, 6);
	zassert_equal(regexec(&re, "abb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* and a shorter candidate from the same start is tried before giving up */
	zassert_ok(regcomp(&re, "^\\(a*\\)\\1", 0));
	zassert_ok(regexec(&re, "aaa", 2, pmatch, 0));
	expect_match(&pmatch[0], 0, 2);
	expect_match(&pmatch[1], 0, 1);
	regfree(&re);

	/* any character, bracket expressions and anchors around back-references */
	zassert_ok(regcomp(&re, "^\\(.\\)\\(.\\)\\2\\1$", 0));
	zassert_ok(regexec(&re, "abba", 0, NULL, 0));
	zassert_ok(regexec(&re, "aaaa", 0, NULL, 0));
	zassert_equal(regexec(&re, "abab", 0, NULL, 0), REG_NOMATCH);
	zassert_equal(regexec(&re, "abb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	zassert_ok(regcomp(&re, "\\(a*\\)\\1.", 0));
	zassert_ok(regexec(&re, "aa", 2, pmatch, 0));
	expect_match(&pmatch[0], 0, 1);
	expect_match(&pmatch[1], 0, 0);
	regfree(&re);

	zassert_ok(regcomp(&re, "\\(a*\\)*b\\1", 0));
	zassert_ok(regexec(&re, "aabaa", 2, pmatch, 0));
	expect_match(&pmatch[0], 0, 5);
	expect_match(&pmatch[1], 0, 2);
	regfree(&re);

	zassert_ok(regcomp(&re, "^\\([ab]*\\)\\1$", 0));
	zassert_ok(regexec(&re, "abab", 2, pmatch, 0));
	expect_match(&pmatch[1], 0, 2);
	zassert_ok(regexec(&re, "", 0, NULL, 0));
	zassert_equal(regexec(&re, "aba", 0, NULL, 0), REG_NOMATCH);
	zassert_equal(regexec(&re, "abab", 0, NULL, REG_NOTBOL), REG_NOMATCH);
	zassert_equal(regexec(&re, "abab", 0, NULL, REG_NOTEOL), REG_NOMATCH);
	regfree(&re);

	/* REG_NEWLINE anchors in a back-referencing match */
	zassert_ok(regcomp(&re, "^\\(a\\)\\1$", REG_NEWLINE));
	zassert_ok(regexec(&re, "x\naa\ny", 1, pmatch, 0));
	expect_match(&pmatch[0], 2, 4);
	zassert_equal(regexec(&re, "x\naaa\ny", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* a group matching the empty string under a repetition, referenced under another */
	zassert_ok(regcomp(&re, "^\\(b*\\)*a*\\1*.", 0));
	zassert_ok(regexec(&re, "bb", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 2);
	zassert_ok(regexec(&re, "aab", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 3);
	regfree(&re);

	/* a group that did not participate cannot be referenced */
	zassert_ok(regcomp(&re, "\\(a\\)\\{0,1\\}b\\1", 0));
	zassert_ok(regexec(&re, "aba", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 3);
	zassert_equal(regexec(&re, "b", 0, NULL, 0), REG_NOMATCH);
	zassert_equal(regexec(&re, "ba", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

#ifndef CONFIG_NATIVE_LIBC
	/* word boundaries around back-references */
	zassert_ok(regcomp(&re, "[[:<:]]\\(a\\)\\1[[:>:]]", 0));
	zassert_ok(regexec(&re, "x aa y", 1, pmatch, 0));
	expect_match(&pmatch[0], 2, 4);
	zassert_equal(regexec(&re, "aaa", 0, NULL, 0), REG_NOMATCH);
	zassert_equal(regexec(&re, "aa", 0, NULL, REG_NOTBOL), REG_NOMATCH);
	zassert_equal(regexec(&re, "aa", 0, NULL, REG_NOTEOL), REG_NOMATCH);
	regfree(&re);

	zassert_ok(regcomp(&re, "\\(a*\\)[[:>:]]\\1", 0));
	zassert_ok(regexec(&re, "aa", 2, pmatch, 0));
	expect_match(&pmatch[0], 2, 2);
	expect_match(&pmatch[1], 2, 2);
	regfree(&re);

	zassert_ok(regcomp(&re, "\\(a*\\)[[:<:]]\\1", 0));
	zassert_ok(regexec(&re, "aa", 2, pmatch, 0));
	expect_match(&pmatch[0], 0, 0);
	expect_match(&pmatch[1], 0, 0);
	regfree(&re);

	/* a newline is a word boundary under REG_NEWLINE */
	zassert_ok(regcomp(&re, "[[:<:]]\\(a\\)\\1", REG_NEWLINE));
	zassert_ok(regexec(&re, "x\naa", 2, pmatch, 0));
	expect_match(&pmatch[0], 2, 4);
	expect_match(&pmatch[1], 2, 3);
	regfree(&re);

	zassert_ok(regcomp(&re, "\\(a\\)\\1[[:>:]]", REG_NEWLINE));
	zassert_ok(regexec(&re, "aa\nx", 2, pmatch, 0));
	expect_match(&pmatch[0], 0, 2);
	expect_match(&pmatch[1], 0, 1);
	regfree(&re);
#endif
}

#ifndef CONFIG_NATIVE_LIBC
static void regexec_word_boundaries(void)
{
	regex_t re;
	regmatch_t pmatch[1];

	zassert_ok(regcomp(&re, "[[:<:]]a+[[:>:]]", REG_EXTENDED));
	zassert_ok(regexec(&re, "aa aaa", 1, pmatch, 0));
	expect_match(&pmatch[0], 0, 2);
	zassert_ok(regexec(&re, "xaa aaa", 1, pmatch, 0));
	expect_match(&pmatch[0], 4, 7);
	zassert_equal(regexec(&re, "xaa aaax", 0, NULL, 0), REG_NOMATCH);

	/* the ends of the string are word boundaries unless REG_NOTBOL / REG_NOTEOL */
	zassert_equal(regexec(&re, "aa", 0, NULL, REG_NOTBOL), REG_NOMATCH);
	zassert_equal(regexec(&re, "aa", 0, NULL, REG_NOTEOL), REG_NOMATCH);
	regfree(&re);

	/* so is a newline under REG_NEWLINE */
	zassert_ok(regcomp(&re, "[[:<:]]b[[:>:]]", REG_EXTENDED | REG_NEWLINE));
	zassert_ok(regexec(&re, "a\nb\nc", 1, pmatch, REG_NOTBOL | REG_NOTEOL));
	expect_match(&pmatch[0], 2, 3);
	regfree(&re);
}
#endif /* CONFIG_NATIVE_LIBC */

/* more states than fit a machine word, so the general state representation is used */
static void regexec_large(void)
{
	regex_t re;
	regmatch_t pmatch[3];
	static const char literal[] =
		"abcdefghijklmnopqrstuvwxyz0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ-+/=%&?!_";

	zassert_ok(regcomp(&re,
			   "^(alpha|beta|gamma|delta|epsilon|zeta|eta|theta|iota|kappa|lambda|mu)"
			   "(-[0-9]+)?$",
			   REG_EXTENDED));
	zassert_ok(regexec(&re, "theta-42", 3, pmatch, 0));
	expect_match(&pmatch[0], 0, 8);
	expect_match(&pmatch[1], 0, 5);
	expect_match(&pmatch[2], 5, 8);
	zassert_ok(regexec(&re, "mu", 3, pmatch, 0));
	expect_match(&pmatch[1], 0, 2);
	expect_match(&pmatch[2], -1, -1);
	zassert_equal(regexec(&re, "omega", 0, NULL, 0), REG_NOMATCH);
	zassert_equal(regexec(&re, "theta-", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	zassert_ok(regcomp(&re, literal, 0));
	zassert_ok(regexec(&re, literal, 1, pmatch, 0));
	expect_match(&pmatch[0], 0, strlen(literal));
	zassert_equal(regexec(&re, literal + 1, 0, NULL, 0), REG_NOMATCH);
	pmatch[0].rm_so = 1;
	pmatch[0].rm_eo = strlen(literal);
	zassert_equal(regexec(&re, literal, 1, pmatch, REG_STARTEND), REG_NOMATCH);
	regfree(&re);

	zassert_ok(regcomp(&re, literal, REG_NOSUB));
	pmatch[0].rm_so = UNSET;
	zassert_ok(regexec(&re, literal, 1, pmatch, 0));
	zassert_equal(pmatch[0].rm_so, UNSET);
	regfree(&re);

	zassert_ok(regcomp(&re, "^\\(abcdefghijklmnopqrstuvwxyz0123456789\\)-\\1$", 0));
	zassert_ok(regexec(&re,
			   "abcdefghijklmnopqrstuvwxyz0123456789-"
			   "abcdefghijklmnopqrstuvwxyz0123456789",
			   2, pmatch, 0));
	expect_match(&pmatch[0], 0, 73);
	expect_match(&pmatch[1], 0, 36);
	zassert_equal(regexec(&re,
			      "abcdefghijklmnopqrstuvwxyz0123456789-"
			      "abcdefghijklmnopqrstuvwxyz012345678",
			      0, NULL, 0),
		      REG_NOMATCH);
	regfree(&re);
}

#ifndef CONFIG_NATIVE_LIBC
static void regexec_uncompiled(void)
{
	regex_t re = {0};

	zassert_equal(regexec(&re, "a", 0, NULL, 0), REG_BADPAT);
}
#endif

ZTEST(posix_regexp, test_regexec)
{
	regexec_literal();
	regexec_subexpressions();
	regexec_repetition();
	regexec_icase();
	regexec_newline();
	regexec_anchoring_eflags();
	regexec_startend();
	regexec_backreferences();
#ifndef CONFIG_NATIVE_LIBC
	regexec_word_boundaries();
#endif
	regexec_large();
#ifndef CONFIG_NATIVE_LIBC
	regexec_uncompiled();
#endif
}
