#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "stringz.h"

typedef struct {
	size_t left, right;
	const char *expected;
} cat_case_t;

typedef struct {
	const char *text, *needle;
} search_case_t;

typedef struct {
	size_t from;
	const char *const *fields;
	size_t count;
} token_case_t;

static bool init_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (stringz): ";

	static char text[] = "hello";
	static const uint8_t bytes[] = {'a', '\0', 'b'};
	const size_t len = sizeof(text) - 1U;

	string_t *str;
	const char *actual;
	size_t size;
	char value;

	printf("%s===BEGIN STRING_INIT_OPS===\n", prefix);

	// # INITIALIZATION COPIES THE INPUT #

	printf("%sChecking that initialization copies the input...", prefix);

	str = string_init(text);
	if (str == NULL || str->err != STRING_ERR_OK) {
		goto STRING_INIT_OPS_TEARDOWN;
	}

	text[0] = 'j';
	size = string_len(str);
	actual = string_cstr(str);
	assert(size == len);
	assert(strcmp(actual, "hello") == 0);
	text[0] = 'h';

	printf("PASS\n");

	// # READ AT AND BEYOND THE STRING BOUNDS #

	printf("%sChecking get and set at the string bounds...", prefix);

	value = string_get(str, 0U);
	assert(value == 'h');
	value = string_get(str, len - 1U);
	assert(value == 'o');

	value = string_get(str, len);
	assert(value == '\0');
	value = string_get(str, len + 1U);
	assert(value == '\0');

	// # ONLY IN-BOUNDS WRITES CHANGE THE STRING #

	string_set(str, 'H', 0U);
	string_set(str, '!', len);
	string_set(str, '!', len + 1U);

	size = string_len(str);
	actual = string_cstr(str);
	assert(size == len);
	assert(strcmp(actual, "Hello") == 0);

	printf("PASS\n");

	string_destroy(str, true);
	str = NULL;

	// # EMPTY STRING INITIALIZATION #

	printf("%sChecking initialization with an empty string...", prefix);

	str = string_init("");
	if (str == NULL || str->err != STRING_ERR_OK) {
		goto STRING_INIT_OPS_TEARDOWN;
	}

	size = string_len(str);
	value = string_get(str, 0U);
	actual = string_cstr(str);
	assert(size == 0U);
	assert(value == '\0');
	assert(strcmp(actual, "") == 0);

	printf("PASS\n");

	string_destroy(str, true);
	str = NULL;

	// # BINARY INITIALIZATION PRESERVES EMBEDDED NULLS #

	printf("%sChecking initialization from bytes with an embedded null...\n", prefix);

	str = string_from_mem(bytes, sizeof(bytes));
	if (str == NULL || str->err != STRING_ERR_OK) {
		goto STRING_INIT_OPS_TEARDOWN;
	}

	size = string_len(str);
	actual = string_cstr(str);
	assert(size == sizeof(bytes));
	assert(memcmp(actual, bytes, sizeof(bytes)) == 0);
	assert(actual[sizeof(bytes)] == '\0');

	printf("PASS\n");

	ret = true;

STRING_INIT_OPS_TEARDOWN:
	string_destroy(str, true);
	return ret;
}

static bool copy_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (stringz): ";

	static const char *const replacements[] = {"a", "ab", "", "longer"};
	static const char expected[] = "abc";
	static const uint8_t bytes[] = {'a', 'b', 'c', '\0', 'd'};

	string_t *const dest = string_init("");
	string_t *src = NULL, *dup = NULL;

	const char *actual;
	size_t len;
	char value;

	printf("%s===BEGIN STRING_COPY_OPS===\n", prefix);

	if (dest == NULL || dest->err != STRING_ERR_OK) {
		goto STRING_COPY_OPS_TEARDOWN;
	}

	// # REPLACEMENT ACROSS GROWTH, SHRINK AND REUSE #

	printf("%sChecking replacement across growth, shrink and reuse...", prefix);

	for (size_t i = 0U; i < sizeof(replacements) / sizeof(replacements[0]); i++) {
		string_from_cstr(dest, replacements[i]);
		if (dest->err != STRING_ERR_OK) {
			goto STRING_COPY_OPS_TEARDOWN;
		}

		len = string_len(dest);
		actual = string_cstr(dest);
		assert(len == strlen(replacements[i]));
		assert(strcmp(actual, replacements[i]) == 0);
	}

	printf("PASS\n");

	// # SELF-COPY AND OVERLAPPING SUFFIX #

	printf("%sChecking replacement from the destination buffer...", prefix);

	string_from_cstr(dest, "abcdef");
	if (dest->err != STRING_ERR_OK) {
		goto STRING_COPY_OPS_TEARDOWN;
	}

	string_cpy(dest, dest);
	assert(dest->err == STRING_ERR_OK);
	actual = string_cstr(dest);
	assert(strcmp(actual, "abcdef") == 0);

	string_from_cstr(dest, actual + 1U);
	assert(dest->err == STRING_ERR_OK);
	len = string_len(dest);
	actual = string_cstr(dest);
	assert(len == sizeof("bcdef") - 1U);
	assert(strcmp(actual, "bcdef") == 0);

	printf("PASS\n");

	// # COPY STOPS AT THE FIRST NULL #

	printf("%sChecking that copy stops at the first null...\n", prefix);

	src = string_from_mem(bytes, sizeof(bytes));
	if (src == NULL || src->err != STRING_ERR_OK) {
		goto STRING_COPY_OPS_TEARDOWN;
	}

	string_cpy(dest, src);
	if (dest->err != STRING_ERR_OK) {
		goto STRING_COPY_OPS_TEARDOWN;
	}

	len = string_len(dest);
	actual = string_cstr(dest);
	assert(len == sizeof(expected) - 1U);
	assert(strcmp(actual, expected) == 0);

	// # DUPLICATION STOPS AT THE FIRST NULL #

	dup = string_dup(src);
	if (dup == NULL || dup->err != STRING_ERR_OK) {
		goto STRING_COPY_OPS_TEARDOWN;
	}
	assert(dup != src);
	len = string_len(dup);
	actual = string_cstr(dup);
	assert(len == sizeof(expected) - 1U && strcmp(actual, expected) == 0);

	// # COPIES ARE INDEPENDENT OF THE SOURCE #

	string_set(src, 'x', 0U);
	value = string_get(dest, 0U);
	assert(value == 'a');
	value = string_get(dup, 0U);
	assert(value == 'a');

	printf("PASS\n");

	// # REINITIALIZE IN PLACE FROM A DUPLICATE AND RELEASE THE SOURCE #

	printf("%sChecking in-place initialization from a temporary string...", prefix);

	string_destroy(dest, false);
	actual = string_cstr(dup);
	string_pinit(dest, actual);
	string_destroy(dup, true);
	dup = NULL;
	if (dest->err != STRING_ERR_OK) {
		goto STRING_COPY_OPS_TEARDOWN;
	}
	len = string_len(dest);
	actual = string_cstr(dest);
	assert(len == sizeof(expected) - 1U && strcmp(actual, expected) == 0);

	printf("PASS\n");

	ret = true;

STRING_COPY_OPS_TEARDOWN:
	string_destroy(dup, true);
	string_destroy(src, true);
	string_destroy(dest, true);
	return ret;
}

static bool cat_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (stringz): ";

	enum { STRING_EMPTY, STRING_LEFT, STRING_RIGHT, STRING_OPERANDS };
	static const char *const inputs[STRING_OPERANDS] = {
		[STRING_EMPTY] = "", [STRING_LEFT] = "ab", [STRING_RIGHT] = "cd"
	};
	static const cat_case_t cases[] = {
		{ .left = STRING_LEFT, .right = STRING_RIGHT, .expected = "abcd" },
		{ .left = STRING_EMPTY, .right = STRING_RIGHT, .expected = "cd" },
		{ .left = STRING_LEFT, .right = STRING_EMPTY, .expected = "ab" },
		{ .left = STRING_EMPTY, .right = STRING_EMPTY, .expected = "" }
	};

	string_t *words[STRING_OPERANDS] = {NULL};
	string_t *cat = NULL;
	size_t len;
	const char *actual;

	printf("%s===BEGIN STRING_CAT_OPS===\n", prefix);

	for (size_t i = 0U; i < STRING_OPERANDS; i++) {
		words[i] = string_init(inputs[i]);
		if (words[i] == NULL || words[i]->err != STRING_ERR_OK) {
			goto STRING_CAT_OPS_TEARDOWN;
		}
	}

	// # CONCATENATE EMPTY AND NONEMPTY STRINGS #

	printf("%sChecking concatenation with nonempty and empty operands...", prefix);

	for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++) {
		cat = string_cat(words[cases[i].left], words[cases[i].right]);
		if (cat == NULL || cat->err != STRING_ERR_OK) {
			goto STRING_CAT_OPS_TEARDOWN;
		}

		len = string_len(cat);
		actual = string_cstr(cat);
		assert(len == strlen(cases[i].expected));
		assert(strcmp(actual, cases[i].expected) == 0);

		string_destroy(cat, true);
		cat = NULL;
	}

	// # CONCATENATION PRESERVES BOTH OPERANDS #

	for (size_t i = 0U; i < STRING_OPERANDS; i++) {
		actual = string_cstr(words[i]);
		assert(strcmp(actual, inputs[i]) == 0);
	}

	printf("PASS\n");

	// # JOIN WITH NO INPUT STRINGS #

	printf("%sChecking an empty join with a nonempty separator...", prefix);

	cat = string_join(NULL, 0U, words[STRING_LEFT]);
	if (cat == NULL || cat->err != STRING_ERR_OK) {
		goto STRING_CAT_OPS_TEARDOWN;
	}

	len = string_len(cat);
	actual = string_cstr(cat);
	assert(len == 0U);
	assert(actual[0] == '\0');

	printf("PASS\n");

	ret = true;

STRING_CAT_OPS_TEARDOWN:
	string_destroy(cat, true);
	string_array_destroy(words, STRING_OPERANDS, true, false);
	return ret;
}

static bool search_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (stringz): ";

	static const char text[] = "abcabc";
	const size_t first = 0U;
	const size_t last = sizeof("abc") - 1U;
	const size_t end = sizeof(text) - 1U;

	static const search_case_t overlaps[] = {
		{ .text = "aabc", .needle = "abc" },
		{ .text = "aaab", .needle = "aab" }
	};

	string_t *const str = string_init(text);
	string_t *const needle = string_init("abc");
	string_t *const other = string_init("abd");
	string_t *overlap = NULL, *pattern = NULL;

	size_t index;
	int cmp;

	printf("%s===BEGIN STRING_SEARCH_OPS===\n", prefix);

	if (str == NULL || needle == NULL || other == NULL) {
		goto STRING_SEARCH_OPS_TEARDOWN;
	}

	if (str->err != STRING_ERR_OK || needle->err != STRING_ERR_OK || other->err != STRING_ERR_OK) {
		goto STRING_SEARCH_OPS_TEARDOWN;
	}

	// # FORWARD AND REVERSE CHARACTER SEARCH OFFSETS #

	printf("%sChecking character searches and start offsets...", prefix);

	index = string_chr(str, 'a', 0U);
	assert(str->err == STRING_ERR_OK && index == first);
	index = string_chr(str, 'a', first + 1U);
	assert(str->err == STRING_ERR_OK && index == last);

	index = string_rchr(str, 'a', 0U);
	assert(str->err == STRING_ERR_OK && index == last);
	index = string_rchr(str, 'a', last + 1U);
	assert(str->err == STRING_ERR_NOTFOUND && index == 0U);

	// # MISSING CHARACTER AND SEARCH AT THE END #

	index = string_chr(str, 'x', 0U);
	assert(str->err == STRING_ERR_NOTFOUND && index == 0U);

	index = string_chr(str, 'a', end);
	assert(str->err == STRING_ERR_NOTFOUND && index == 0U);
	index = string_rchr(str, 'a', end);
	assert(str->err == STRING_ERR_NOTFOUND && index == 0U);

	// # A MATCH AT ZERO CLEARS A PREVIOUS MISS #

	index = string_chr(str, 'a', 0U);
	assert(str->err == STRING_ERR_OK && index == 0U);
	index = string_rchr(needle, 'x', 0U);
	assert(needle->err == STRING_ERR_NOTFOUND && index == 0U);
	index = string_rchr(needle, 'a', 0U);
	assert(needle->err == STRING_ERR_OK && index == 0U);

	// # CHARACTER SEARCH PAST THE END #

	index = string_chr(str, 'a', end + 1U);
	assert(str->err == STRING_ERR_IVARG && index == 0U);

	index = string_rchr(str, 'a', end + 1U);
	assert(str->err == STRING_ERR_IVARG && index == 0U);

	printf("PASS\n");

	// # FIRST AND SECOND SUBSTRING MATCHES #

	printf("%sChecking substring searches and start offsets...", prefix);

	index = string_string(str, needle, 0U);
	assert(str->err == STRING_ERR_OK && index == first);

	index = string_string(str, needle, first + 1U);
	assert(str->err == STRING_ERR_OK && index == last);

	// # NO SUBSTRING MATCH AT OR AFTER THE OFFSET #

	index = string_string(str, other, 0U);
	assert(str->err == STRING_ERR_NOTFOUND && index == 0U);

	index = string_string(str, needle, last + 1U);
	assert(str->err == STRING_ERR_NOTFOUND && index == 0U);

	index = string_string(str, needle, end);
	assert(str->err == STRING_ERR_NOTFOUND && index == 0U);

	// # SUBSTRING SEARCH PAST THE END #

	index = string_string(str, needle, end + 1U);
	assert(str->err == STRING_ERR_IVARG && index == 0U);

	printf("PASS\n");

	// # DISTINCT AND EQUAL STRING COMPARISONS #

	printf("%sChecking comparison of distinct and equal strings...", prefix);

	cmp = string_cmp(needle, other);
	assert(cmp < 0);
	cmp = string_cmp(other, needle);
	assert(cmp > 0);

	string_set(other, 'c', string_len(other) - 1U);
	cmp = string_cmp(needle, other);
	assert(cmp == 0);

	printf("PASS\n");

	// # PREFIX ORDERING #

	printf("%sChecking comparison when one string is a prefix...", prefix);

	cmp = string_cmp(needle, str);
	assert(cmp < 0);
	cmp = string_cmp(str, needle);
	assert(cmp > 0);

	printf("PASS\n");

	// # EMPTY SUBSTRING IS INVALID RATHER THAN ABSENT #

	string_from_cstr(other, "");
	if (other->err != STRING_ERR_OK) {
		goto STRING_SEARCH_OPS_TEARDOWN;
	}
	index = string_string(str, other, 0U);
	assert(str->err == STRING_ERR_IVARG && index == 0U);

	// # OVERLAPPING SUBSTRING MATCHES #

	for (size_t i = 0U; i < sizeof(overlaps) / sizeof(overlaps[0]); i++) {
		printf("%sChecking overlapping match of \"%s\" in \"%s\"...",
			prefix, overlaps[i].needle, overlaps[i].text);

		overlap = string_init(overlaps[i].text);
		pattern = string_init(overlaps[i].needle);
		if (overlap == NULL || pattern == NULL) {
			goto STRING_SEARCH_OPS_TEARDOWN;
		}

		if (overlap->err != STRING_ERR_OK || pattern->err != STRING_ERR_OK) {
			goto STRING_SEARCH_OPS_TEARDOWN;
		}

		index = string_string(overlap, pattern, 0U);
		assert(overlap->err == STRING_ERR_OK && index == 1U);
		index = string_string(overlap, pattern, 2U);
		assert(overlap->err == STRING_ERR_NOTFOUND && index == 0U);

		printf("PASS\n");

		string_destroy(pattern, true);
		pattern = NULL;
		string_destroy(overlap, true);
		overlap = NULL;
	}

	ret = true;

STRING_SEARCH_OPS_TEARDOWN:
	string_destroy(pattern, true);
	string_destroy(overlap, true);
	string_destroy(other, true);
	string_destroy(needle, true);
	string_destroy(str, true);
	return ret;
}

static bool cspn_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (stringz): ";
	static const uint8_t bytes[] = {'a', '\0', 0xff};
	static const uint8_t excluded[] = {0xff, '\0'};
	static const search_case_t cases[] = {
		{ .text = "B2\n", .needle = "\r\n" },
		{ .text = "M B2\r\n", .needle = "\r\n" },
		{ .text = "\r", .needle = "\r\n" },
		{ .text = "Q", .needle = "\r\n" },
		{ .text = "", .needle = "\r\n" },
		{ .text = "abc", .needle = "" },
		{ .text = "abc", .needle = "c" },
		{ .text = "abcabc", .needle = "ccb" }
	};

	string_t *const str = string_from_mem(bytes, sizeof(bytes));
	string_t *const reject = string_from_mem(excluded, sizeof(excluded));
	size_t span;

	printf("%s===BEGIN STRING_CSPN_OPS===\n", prefix);

	if (str == NULL || reject == NULL || str->err != STRING_ERR_OK || reject->err != STRING_ERR_OK) {
		goto STRING_CSPN_OPS_TEARDOWN;
	}

	// # EMBEDDED NULL AND HIGH BYTES IN THE REJECT SET #

	printf("%sChecking binary spans...", prefix);

	span = string_cspn(str, reject);
	assert(str->err == STRING_ERR_OK && span == 1U);
	string_set(reject, 'x', 1U);
	span = string_cspn(str, reject);
	assert(str->err == STRING_ERR_OK && span == 2U);

	printf("PASS\n");

	// # FULL SPAN CLEARS A PREVIOUS MISS #

	printf("%sChecking a full span past an embedded null...", prefix);

	string_set(reject, 'y', 0U);
	string_chr(str, 'x', 0U);
	assert(str->err == STRING_ERR_NOTFOUND);
	span = string_cspn(str, reject);
	assert(str->err == STRING_ERR_OK && span == sizeof(bytes));

	printf("PASS\n");

	// # FIRST REJECTED BYTE REGARDLESS OF SET ORDER OR DUPLICATES #

	printf("%sChecking text spans against strcspn...", prefix);

	for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++) {
		string_from_cstr(str, cases[i].text);
		string_from_cstr(reject, cases[i].needle);
		if (str->err != STRING_ERR_OK || reject->err != STRING_ERR_OK) {
			goto STRING_CSPN_OPS_TEARDOWN;
		}

		span = string_cspn(str, reject);
		assert(str->err == STRING_ERR_OK && span == strcspn(cases[i].text, cases[i].needle));
	}

	printf("PASS\n");
	ret = true;

STRING_CSPN_OPS_TEARDOWN:
	string_destroy(reject, true);
	string_destroy(str, true);
	return ret;
}

static bool cmp_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (stringz): ";

	static const char *const inputs[] = {"z", "aa", "a", ""};
	enum { STRING_WORDS = sizeof(inputs) / sizeof(inputs[0]) };

	string_t *words[STRING_WORDS] = {NULL};
	int cmp;

	printf("%s===BEGIN STRING_CMP_OPS===\n", prefix);

	for (size_t i = 0U; i < STRING_WORDS; i++) {
		words[i] = string_init(inputs[i]);
		if (words[i] == NULL || words[i]->err != STRING_ERR_OK) {
			goto STRING_CMP_OPS_TEARDOWN;
		}
	}

	for (size_t i = 1U; i < STRING_WORDS; i++) {
		printf("%sChecking ordering of \"%s\" and \"%s\"...",
			prefix, string_cstr(words[i - 1U]), string_cstr(words[i]));

		cmp = string_cmp(words[i - 1U], words[i]);
		assert(cmp > 0);
		cmp = string_cmp(words[i], words[i - 1U]);
		assert(cmp < 0);

		printf("PASS\n");
	}

	ret = true;

STRING_CMP_OPS_TEARDOWN:
	string_array_destroy(words, STRING_WORDS, true, false);
	return ret;
}

static bool token_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (stringz): ";

	static const char text[] = "pre#a##bc#";
	static const uint8_t bytes[] = {'a', '\0', 'b'};
	static const char concatenated[] = "a\0bb";
	static const char separated[] = "aa\0bb";

	static const char *const expected[] = {"pre", "a", "", "bc", ""};
	static const char *const last[] = {"", ""};
	static const char *const multi[] = {"", "ab", "", ""};
	enum { STRING_TOKEN_COUNT = sizeof(expected) / sizeof(expected[0]) };

	static const token_case_t cases[] = {
		{ .from = 0U, .fields = expected, .count = STRING_TOKEN_COUNT },
		{ .from = sizeof("pre#") - 1U, .fields = expected + 1U, .count = STRING_TOKEN_COUNT - 1U },
		{ .from = sizeof(text) - 2U, .fields = last, .count = sizeof(last) / sizeof(last[0]) },
		{ .from = sizeof(text) - 1U, .fields = last, .count = 1U }
	};

	string_t *const binary = string_from_mem(bytes, sizeof(bytes));
	string_t *const str = string_init(text);
	string_t *const delim = string_init("aa");

	string_t *tokens = NULL, *joined = NULL;
	string_t dest = {0};
	const char *actual;
	size_t len = 0U, size;

	printf("%s===BEGIN STRING_TOKEN_OPS===\n", prefix);

	if (binary == NULL || binary->err != STRING_ERR_OK || str == NULL || str->err != STRING_ERR_OK) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}

	// # REPEATED DELIMITERS AND TOKEN START OFFSETS #

	printf("%sChecking tokens with repeated delimiters and start offsets...\n", prefix);

	for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++) {
		tokens = string_ctoken(str, '#', cases[i].from, &len);
		if (tokens == NULL) {
			goto STRING_TOKEN_OPS_TEARDOWN;
		}

		assert(len == cases[i].count);

		for (size_t j = 0U; j < len; j++) {
			assert(tokens[j].err == STRING_ERR_OK);
			size = string_len(&tokens[j]);
			actual = string_cstr(&tokens[j]);
			assert(size == strlen(cases[i].fields[j]));
			assert(strcmp(actual, cases[i].fields[j]) == 0);
		}

		string_fields_destroy(tokens, len, true);
		tokens = NULL;
	}

	printf("PASS\n");

	// # MISSING DELIMITER RETURNS THE ENTIRE STRING #

	printf("%sChecking tokenization with no matching delimiter...", prefix);

	tokens = string_ctoken(str, '!', 0U, &len);
	if (tokens == NULL) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}

	assert(len == 1U);
	assert(str->err == STRING_ERR_OK);
	actual = string_cstr(&tokens[0]);
	assert(strcmp(actual, text) == 0);

	string_fields_destroy(tokens, len, true);
	tokens = NULL;

	printf("PASS\n");

	// # EMBEDDED NULL AS DELIMITER #

	printf("%sChecking an embedded null delimiter...", prefix);

	tokens = string_ctoken(binary, '\0', 0U, &len);
	if (tokens == NULL) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}

	assert(len == 2U);

	actual = string_cstr(&tokens[0]);
	assert(strcmp(actual, "a") == 0);

	actual = string_cstr(&tokens[1]);
	assert(strcmp(actual, "b") == 0);

	printf("PASS\n");

	// # EMBEDDED NULL IN AN OPERAND AND A SEPARATOR #

	printf("%sChecking binary concat and join in caller-provided storage...", prefix);

	string_pcat(&dest, binary, &tokens[1]);
	if (dest.err != STRING_ERR_OK) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}
	size = string_len(&dest);
	actual = string_cstr(&dest);
	assert(size == sizeof(concatenated) - 1U);
	assert(memcmp(actual, concatenated, sizeof(concatenated)) == 0);
	string_destroy(&dest, false);

	string_pjoin(&dest, tokens, len, binary);
	if (dest.err != STRING_ERR_OK) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}
	size = string_len(&dest);
	actual = string_cstr(&dest);
	assert(size == sizeof(separated) - 1U);
	assert(memcmp(actual, separated, sizeof(separated)) == 0);

	string_fields_destroy(tokens, len, true);
	tokens = NULL;

	printf("PASS\n");

	// # TOKEN START PAST THE END #

	printf("%sChecking rejection of a start past the end...", prefix);

	tokens = string_ctoken(str, '#', sizeof(text), &len);
	assert(tokens == NULL);
	assert(str->err == STRING_ERR_IVARG);
	assert(len == 0U);

	printf("PASS\n");

	// # NON-OVERLAPPING MULTIBYTE DELIMITERS #

	printf("%sChecking consecutive multibyte delimiters from an offset...", prefix);

	string_from_cstr(str, "xaaabaaaa");
	if (str->err != STRING_ERR_OK || delim == NULL || delim->err != STRING_ERR_OK) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}

	tokens = string_stoken(str, delim, 1U, &len);
	if (tokens == NULL) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}

	assert(str->err == STRING_ERR_OK && len == sizeof(multi) / sizeof(multi[0]));
	for (size_t i = 0U; i < len; i++) {
		actual = string_cstr(&tokens[i]);
		assert(strcmp(actual, multi[i]) == 0);
	}

	printf("PASS\n");

	// # JOIN SPLIT FIELDS AFTER REPLACING THE SOURCE #

	printf("%sChecking independent fields and rejoining empty fields...", prefix);

	string_from_cstr(str, "changed");
	if (str->err != STRING_ERR_OK) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}

	joined = string_join(tokens, len, delim);
	if (joined == NULL || joined->err != STRING_ERR_OK) {
		goto STRING_TOKEN_OPS_TEARDOWN;
	}

	actual = string_cstr(joined);
	assert(strcmp(actual, "aaabaaaa") == 0);

	printf("PASS\n");

	ret = true;

STRING_TOKEN_OPS_TEARDOWN:
	string_destroy(&dest, false);
	string_destroy(joined, true);
	string_fields_destroy(tokens, len, true);
	string_destroy(delim, true);
	string_destroy(binary, true);
	string_destroy(str, true);
	return ret;
}

int main(void) {
	string_destroy(NULL, false);
	string_destroy(NULL, true);
	string_fields_destroy(NULL, 1U, false);
	string_fields_destroy(NULL, 1U, true);
	string_array_destroy(NULL, 1U, false, false);
	string_array_destroy(NULL, 1U, false, true);
	string_array_destroy(NULL, 1U, true, false);
	string_array_destroy(NULL, 1U, true, true);

	if (!init_ops()) {
		fprintf(stderr, "MAIN: string initialization test failed.\n");
		return EXIT_FAILURE;
	}

	if (!cat_ops()) {
		fprintf(stderr, "MAIN: string concatenation test failed.\n");
		return EXIT_FAILURE;
	}

	if (!token_ops()) {
		fprintf(stderr, "MAIN: string tokenization test failed.\n");
		return EXIT_FAILURE;
	}

	if (!search_ops()) {
		fprintf(stderr, "MAIN: string search and comparison test failed.\n");
		return EXIT_FAILURE;
	}

	if (!cspn_ops()) {
		fprintf(stderr, "MAIN: string span test failed.\n");
		return EXIT_FAILURE;
	}

	if (!copy_ops()) {
		fprintf(stderr, "MAIN: string copy test failed.\n");
		return EXIT_FAILURE;
	}

	if (!cmp_ops()) {
		fprintf(stderr, "MAIN: string comparison test failed.\n");
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
