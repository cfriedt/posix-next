/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <regex.h>
#include <string.h>

#include <zephyr/ztest.h>

static void regcomp_basic(void)
{
	regex_t re;

	zassert_ok(regcomp(&re, "a.c", 0));
	zassert_equal(re.re_nsub, 0);
	regfree(&re);

	/* BRE subexpressions are counted in re_nsub */
	zassert_ok(regcomp(&re, "\\(a*\\)b\\(c\\)", 0));
	zassert_equal(re.re_nsub, 2);
	regfree(&re);

	/* anchors are special only at the ends of a BRE; '*' is ordinary at the start */
	zassert_ok(regcomp(&re, "^*a^b$c$", 0));
	zassert_ok(regexec(&re, "*a^b$c", 0, NULL, 0));
	zassert_equal(regexec(&re, "a^b$c", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* an anchored subexpression; '\{' and '\}' are the BRE interval delimiters */
	zassert_ok(regcomp(&re, "\\(^a\\)b\\{1,2\\}$", 0));
	zassert_equal(re.re_nsub, 1);
	zassert_ok(regexec(&re, "abb", 0, NULL, 0));
	zassert_equal(regexec(&re, "abbb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* a back-reference duplicates the subexpression it refers to */
	zassert_ok(regcomp(&re, "\\([ab]*\\)c\\1", 0));
	zassert_equal(re.re_nsub, 1);
	regfree(&re);

	/* '.' excludes newline under REG_NEWLINE */
	zassert_ok(regcomp(&re, "a.b", REG_NEWLINE));
	zassert_equal(regexec(&re, "a\nb", 0, NULL, 0), REG_NOMATCH);
	zassert_ok(regexec(&re, "a-b", 0, NULL, 0));
	regfree(&re);
}

static void regcomp_extended(void)
{
	regex_t re;

	zassert_ok(regcomp(&re, "(a|b)+c?", REG_EXTENDED));
	zassert_equal(re.re_nsub, 1);
	regfree(&re);

	zassert_ok(regcomp(&re, "^[[:alpha:]_][[:alnum:]_]*$", REG_EXTENDED));
	regfree(&re);

	/* nested groups and alternatives are counted left to right */
	zassert_ok(regcomp(&re, "((a)|(b))(c|(d|e))", REG_EXTENDED));
	zassert_equal(re.re_nsub, 5);
	regfree(&re);

	/* '.' with and without REG_NEWLINE; escaped special characters are ordinary */
	zassert_ok(regcomp(&re, "a.\\.\\|\\(b", REG_EXTENDED));
	zassert_ok(regexec(&re, "a\n.|(b", 0, NULL, 0));
	regfree(&re);
	zassert_ok(regcomp(&re, "a.b", REG_EXTENDED | REG_NEWLINE));
	zassert_equal(regexec(&re, "a\nb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* every shape of interval expression */
	zassert_ok(regcomp(&re, "^a{0}b{0,1}c{0,2}d{0,}e{1}f{1,3}g{1,}h{2}i{2,3}j{2,}$",
			   REG_EXTENDED));
	zassert_ok(regexec(&re, "efghhiijj", 0, NULL, 0));
	zassert_ok(regexec(&re, "bccddefffgggghhiiijjjj", 0, NULL, 0));
	zassert_equal(regexec(&re, "aefghhiijj", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* a repetition before a literal, with '.', a list or a nested alternative after it */
	zassert_ok(regcomp(&re, "a+bc.d", REG_EXTENDED));
	zassert_ok(regexec(&re, "aabcxd", 0, NULL, 0));
	regfree(&re);
	zassert_ok(regcomp(&re, "a+bc[xy]d", REG_EXTENDED));
	zassert_ok(regexec(&re, "abcyd", 0, NULL, 0));
	regfree(&re);
	zassert_ok(regcomp(&re, "(a|b(c+|d))e", REG_EXTENDED));
	zassert_ok(regexec(&re, "bcce", 0, NULL, 0));
	zassert_ok(regexec(&re, "ae", 0, NULL, 0));
	zassert_equal(regexec(&re, "be", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* an interval applies to the preceding group, duplicating its subexpression */
	zassert_ok(regcomp(&re, "^(ab){2}$", REG_EXTENDED));
	zassert_equal(re.re_nsub, 1);
	zassert_ok(regexec(&re, "abab", 0, NULL, 0));
	zassert_equal(regexec(&re, "ab", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);
}

static void regcomp_bracket(void)
{
	regex_t re;

	/* ']' first and '-' first or last are ordinary */
	zassert_ok(regcomp(&re, "^[]a][-b][c-]$", REG_EXTENDED));
	zassert_ok(regexec(&re, "]--", 0, NULL, 0));
	zassert_ok(regexec(&re, "abc", 0, NULL, 0));
	zassert_equal(regexec(&re, "a-]", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* a range may end in '-' */
	zassert_ok(regcomp(&re, "^[!--]$", REG_EXTENDED));
	zassert_ok(regexec(&re, "-", 0, NULL, 0));
	zassert_ok(regexec(&re, "+", 0, NULL, 0));
	zassert_equal(regexec(&re, ".", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* non-matching lists, with and without REG_NEWLINE */
	zassert_ok(regcomp(&re, "a[^bc]", REG_EXTENDED));
	zassert_ok(regexec(&re, "a\n", 0, NULL, 0));
	zassert_equal(regexec(&re, "ab", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);
	zassert_ok(regcomp(&re, "a[^bc]", REG_EXTENDED | REG_NEWLINE));
	zassert_equal(regexec(&re, "a\n", 0, NULL, 0), REG_NOMATCH);
	zassert_ok(regexec(&re, "ad", 0, NULL, 0));
	regfree(&re);

	/* a single-character list is the character itself */
	zassert_ok(regcomp(&re, "[a][.]", REG_EXTENDED));
	zassert_ok(regexec(&re, "a.", 0, NULL, 0));
	zassert_equal(regexec(&re, "ab", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* every character class */
	zassert_ok(regcomp(&re,
			   "^[[:alnum:]][[:alpha:]][[:blank:]][[:cntrl:]][[:digit:]][[:graph:]]"
			   "[[:lower:]][[:print:]][[:punct:]][[:space:]][[:upper:]][[:xdigit:]]$",
			   REG_EXTENDED));
	zassert_ok(regexec(&re, "0a\t\0017!a !\nZf", 0, NULL, 0));
	zassert_equal(regexec(&re, "0a\t\0017!a !\nzf", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* equivalence classes and collating symbols */
	zassert_ok(regcomp(&re, "^[[=a=]][[.b.]][[.-.]]$", REG_EXTENDED));
	zassert_ok(regexec(&re, "ab-", 0, NULL, 0));
	zassert_equal(regexec(&re, "abc", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* two lists with the same checksum but different members stay distinct */
	zassert_ok(regcomp(&re, "^[ad][bc]$", REG_EXTENDED));
	zassert_ok(regexec(&re, "ab", 0, NULL, 0));
	zassert_equal(regexec(&re, "ba", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* more lists than fit the first column of set storage */
	zassert_ok(regcomp(&re, "^[ab][cd][ef][gh][ij][kl][mn][op][qr][st]$", REG_EXTENDED));
	zassert_ok(regexec(&re, "bdfhjlnprt", 0, NULL, 0));
	zassert_ok(regexec(&re, "acegikmoqs", 0, NULL, 0));
	zassert_equal(regexec(&re, "acegikmoqa", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* REG_ICASE applies to lists and ranges */
	zassert_ok(regcomp(&re, "^[a-c][X]$", REG_EXTENDED | REG_ICASE));
	zassert_ok(regexec(&re, "Bx", 0, NULL, 0));
	zassert_equal(regexec(&re, "dx", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);
}

static void regcomp_nosub(void)
{
	regex_t re;

	zassert_ok(regcomp(&re, "(abc)", REG_EXTENDED | REG_NOSUB));
	zassert_ok(regexec(&re, "xxabcxx", 0, NULL, 0));
	regfree(&re);
}

#ifndef CONFIG_NATIVE_LIBC
/* extensions of this implementation: literal patterns, bounded patterns, word boundaries */
static void regcomp_extensions(void)
{
	regex_t re;
	const char *pattern = "a.*b|c";

	/* REG_NOSPEC: the pattern is a literal string */
	zassert_ok(regcomp(&re, pattern, REG_NOSPEC));
	zassert_equal(re.re_nsub, 0);
	zassert_ok(regexec(&re, "xa.*b|cx", 0, NULL, 0));
	zassert_equal(regexec(&re, "axxxb", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);
	zassert_equal(regcomp(&re, "", REG_NOSPEC), REG_EMPTY);
	zassert_equal(regcomp(&re, pattern, REG_NOSPEC | REG_EXTENDED), REG_INVARG);

	/* REG_PEND: the pattern ends at re_endp rather than at a NUL */
	re.re_endp = pattern + 4;
	zassert_ok(regcomp(&re, pattern, REG_EXTENDED | REG_PEND));
	zassert_ok(regexec(&re, "a..b", 0, NULL, 0));
	zassert_equal(regexec(&re, "c", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);
	re.re_endp = pattern;
	zassert_equal(regcomp(&re, pattern + 1, REG_EXTENDED | REG_PEND), REG_INVARG);

	/* [[:<:]] and [[:>:]] match the start and end of a word */
	zassert_ok(regcomp(&re, "[[:<:]]the[[:>:]]", 0));
	zassert_ok(regexec(&re, "in the end", 0, NULL, 0));
	zassert_equal(regexec(&re, "a theme", 0, NULL, 0), REG_NOMATCH);
	zassert_equal(regexec(&re, "bathe", 0, NULL, 0), REG_NOMATCH);
	regfree(&re);

	/* named collating elements and equivalence classes */
	zassert_ok(regcomp(&re, "^[[.hyphen.]][[=tab=]][[.space.]]$", REG_EXTENDED));
	zassert_ok(regexec(&re, "-\t ", 0, NULL, 0));
	regfree(&re);

	/* an empty subexpression matches the empty string */
	zassert_ok(regcomp(&re, "\\(\\)\\1", 0));
	zassert_equal(re.re_nsub, 1);
	zassert_ok(regexec(&re, "x", 0, NULL, 0));
	regfree(&re);

	/* an unused '{' is ordinary in an ERE */
	zassert_ok(regcomp(&re, "a{b{", REG_EXTENDED));
	zassert_ok(regexec(&re, "a{b{", 0, NULL, 0));
	regfree(&re);
}
#endif /* CONFIG_NATIVE_LIBC */

static void regcomp_errors(void)
{
	regex_t re;

	zassert_equal(regcomp(&re, "[abc", REG_EXTENDED), REG_EBRACK);
	zassert_equal(regcomp(&re, "[[:alpha:]", REG_EXTENDED), REG_EBRACK);
	zassert_equal(regcomp(&re, "[[=a", REG_EXTENDED), REG_EBRACK);
	zassert_equal(regcomp(&re, "[[.a", REG_EXTENDED), REG_EBRACK);
	zassert_equal(regcomp(&re, "(abc", REG_EXTENDED), REG_EPAREN);
	zassert_equal(regcomp(&re, "\\(abc", 0), REG_EPAREN);
	zassert_equal(regcomp(&re, "abc\\)", 0), REG_EPAREN);
	zassert_equal(regcomp(&re, "abc\\", 0), REG_EESCAPE);
	zassert_equal(regcomp(&re, "abc\\", REG_EXTENDED), REG_EESCAPE);
	zassert_equal(regcomp(&re, "\\(a\\)\\2", 0), REG_ESUBREG);
	zassert_equal(regcomp(&re, "a\\{2", 0), REG_EBRACE);
	zassert_equal(regcomp(&re, "a{2", REG_EXTENDED), REG_EBRACE);
	zassert_equal(regcomp(&re, "a\\{x\\}", 0), REG_BADBR);
	zassert_equal(regcomp(&re, "a\\{3,2\\}", 0), REG_BADBR);
	zassert_equal(regcomp(&re, "a\\{2x\\}", 0), REG_BADBR);
	zassert_equal(regcomp(&re, "a{3,2}", REG_EXTENDED), REG_BADBR);
	zassert_equal(regcomp(&re, "a{2x}", REG_EXTENDED), REG_BADBR);
	zassert_equal(regcomp(&re, "[z-a]", REG_EXTENDED), REG_ERANGE);
	zassert_equal(regcomp(&re, "[a-b-c]", REG_EXTENDED), REG_ERANGE);
	zassert_equal(regcomp(&re, "*a", REG_EXTENDED), REG_BADRPT);
	zassert_equal(regcomp(&re, "^*", REG_EXTENDED), REG_BADRPT);
	zassert_equal(regcomp(&re, "a|*b", REG_EXTENDED), REG_BADRPT);
	zassert_equal(regcomp(&re, "[[:foo:]]", REG_EXTENDED), REG_ECTYPE);
	zassert_equal(regcomp(&re, "[[=ab=]]", REG_EXTENDED), REG_ECOLLATE);
	zassert_equal(regcomp(&re, "[[.ab.]]", REG_EXTENDED), REG_ECOLLATE);

#ifndef CONFIG_NATIVE_LIBC
	/* syntax POSIX leaves undefined that this implementation rejects */
	zassert_equal(regcomp(&re, "", REG_EXTENDED), REG_EMPTY);
	zassert_equal(regcomp(&re, "", 0), REG_EMPTY);
	zassert_equal(regcomp(&re, "|a", REG_EXTENDED), REG_EMPTY);
	zassert_equal(regcomp(&re, "a||b", REG_EXTENDED), REG_EMPTY);
	zassert_equal(regcomp(&re, "a)", REG_EXTENDED), REG_EPAREN);
	zassert_equal(regcomp(&re, "a**", REG_EXTENDED), REG_BADRPT);
	zassert_equal(regcomp(&re, "a**", 0), REG_BADRPT);
	zassert_equal(regcomp(&re, "a*{1}", REG_EXTENDED), REG_BADRPT);
	zassert_equal(regcomp(&re, "{1}a", REG_EXTENDED), REG_BADRPT);
	zassert_equal(regcomp(&re, "\\{1\\}a", 0), REG_BADRPT);
	zassert_equal(regcomp(&re, "a{99999}", REG_EXTENDED), REG_BADBR);
	zassert_equal(regcomp(&re, "[[:]]", REG_EXTENDED), REG_ECTYPE);
	zassert_equal(regcomp(&re, "[[::]]", REG_EXTENDED), REG_ECTYPE);
	zassert_equal(regcomp(&re, "[[:alpha]]", REG_EXTENDED), REG_ECTYPE);
	zassert_equal(regcomp(&re, "[[=]]", REG_EXTENDED), REG_ECOLLATE);
	zassert_equal(regcomp(&re, "[[==]]", REG_EXTENDED), REG_ECOLLATE);
	zassert_equal(regcomp(&re, "[[.a]]", REG_EXTENDED), REG_EBRACK);
#endif
}

ZTEST(posix_regexp, test_regcomp)
{
	regcomp_basic();
	regcomp_extended();
	regcomp_bracket();
	regcomp_nosub();
#ifndef CONFIG_NATIVE_LIBC
	regcomp_extensions();
#endif
	regcomp_errors();
}
