#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "vector.h"

static void pinit_ops(void) {
	static const char word[] = "word";
	const size_t capacity = 3U;
	vector_t vec;
	const void *value;

	// # ZERO DIMENSIONS AND BYTE COUNT OVERFLOW #

	printf("[HEADERPHANT] (vector): Checking invalid sizes and in-place initialization...");

	vector_pinit(&vec, 0U, capacity);
	assert(vec.err == VECTOR_ERR_IVARG);
	vector_destroy(&vec, false);

	vector_pinit(&vec, sizeof(word), 0U);
	assert(vec.err == VECTOR_ERR_IVARG);
	vector_destroy(&vec, false);

	vector_pinit(&vec, sizeof(word), SIZE_MAX / sizeof(word) + 1U);
	assert(vec.err == VECTOR_ERR_NOSPC);
	vector_destroy(&vec, false);

	// # NON-POWER-OF-TWO CAPACITY AFTER FAILED INITIALIZATION #

	vector_pinit(&vec, sizeof(word), capacity);
	assert(vec.err == VECTOR_ERR_OK);
	assert(vec.len == 0U && vec.n == capacity);
	assert(vec.elem_s == sizeof(word) && vec.total_s == capacity * sizeof(word));

	vector_push_back(&vec, word);
	assert(vec.err == VECTOR_ERR_OK && vec.len == 1U);
	value = vector_get(&vec, 0U);
	assert(value != NULL && memcmp(value, word, sizeof(word)) == 0);

	vector_destroy(&vec, false);
	printf("PASS\n");
}

static bool int_ops_no_grow(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (vector): ";

	const size_t vec_size = 256U;
	const size_t set = vec_size;

	vector_t *const vec = vector_init(sizeof(size_t), vec_size);
	size_t expected;
	const void *value;

	printf("%s===BEGIN VECTOR_INT_OPS_NO_GROW===\n", prefix);

	if (vec == NULL || vec->err != VECTOR_ERR_OK) {
		goto VECTOR_INT_OPS_NO_GROW_TEARDOWN;
	}

	// # INITIAL CAPACITY #

	printf("%sChecking post-init size...", prefix);
	assert(vec->n == vec_size);

	printf("PASS\n");

	// # POP FROM AN EMPTY VECTOR #

	printf("%sChecking empty pop...", prefix);

	vector_pop_back(vec);
	assert(vec->err == VECTOR_ERR_EMPTY);

	assert(vec->len == 0U);

	printf("PASS\n");

	// # INVALID READ AND WRITE ON AN EMPTY VECTOR #

	printf("%sChecking rejection of invalid indexes...", prefix);

	value = vector_get(vec, 0U);
	assert(value == NULL);
	assert(vec->err == VECTOR_ERR_IVARG);

	vector_set(vec, 0U, &set);
	assert(vec->err == VECTOR_ERR_IVARG);

	printf("PASS\n");

	// # FILL TO CAPACITY WITHOUT GROWTH #

	printf("%sAdding elements...\n", prefix);

	for (size_t i = 0U; i < vec_size; i++) {
		vector_push_back(vec, &i);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_INT_OPS_NO_GROW_TEARDOWN;
		}
	}

	// # REPLACE THE MIDDLE INTEGER #

	printf("%sReplacing the middle value...", prefix);

	vector_set(vec, vec_size / 2U, &set);
	if (vec->err != VECTOR_ERR_OK) {
		goto VECTOR_INT_OPS_NO_GROW_TEARDOWN;
	}

	printf("PASS\n");

	// # LENGTH AND CAPACITY AFTER REPLACEMENT #

	printf("%sChecking post-add length and capacity...", prefix);
	assert(vec->len == vec_size);
	assert(vec->n == vec_size);

	printf("PASS\n");

	// # READ BACK ALL INTEGERS INCLUDING THE REPLACEMENT #

	printf("%sChecking post-add element values...", prefix);

	for (size_t i = 0U; i < vec_size; i++) {
		expected = (i == vec_size / 2U) ? set : i;
		value = vector_get(vec, i);
		assert(value != NULL);
		assert(memcmp(value, &expected, sizeof(expected)) == 0);
	}

	printf("PASS\n");

	ret = true;

VECTOR_INT_OPS_NO_GROW_TEARDOWN:
	vector_destroy(vec, true);
	return ret;
}

static bool int_ops_grow(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (vector): ";

	const size_t vec_init_size = 32U;
	const size_t vec_target_size = 65535U;
	const size_t replacement = 42U;

	vector_t *const vec = vector_init(sizeof(size_t), vec_init_size);
	size_t expected;
	const void *value;

	printf("%s===BEGIN VECTOR_OPS_GROW===\n", prefix);

	if (vec == NULL || vec->err != VECTOR_ERR_OK) {
		goto VECTOR_INT_OPS_GROW_TEARDOWN;
	}

	// # CAPACITY GROWTH UNDER REPEATED APPENDS #

	printf("%sAdding elements beyond initial capacity...\n", prefix);

	for (size_t i = 0U; i < vec_target_size; i++) {
		vector_push_back(vec, &i);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_INT_OPS_GROW_TEARDOWN;
		}
	}

	printf("%sChecking post-add size grew...", prefix);
	assert(vec->n >= vec_target_size);

	printf("PASS\n");

	// # LENGTH AFTER GROWTH #

	printf("%sChecking post-add length...", prefix);
	assert(vec->len == vec_target_size);

	printf("PASS\n");

	// # POP INTEGERS IN REVERSE INSERTION ORDER #

	printf("%sRemoving elements and checking their values...", prefix);

	for (size_t i = vec_target_size; i > 0U; i--) {
		expected = i - 1U;
		value = vector_get(vec, expected);

		assert(value != NULL);
		assert(memcmp(value, &expected, sizeof(expected)) == 0);

		vector_pop_back(vec);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_INT_OPS_GROW_TEARDOWN;
		}
	}

	printf("PASS\n");

	// # CAPACITY SHRINKS AFTER REMOVAL #

	printf("%sChecking post-remove size shrunk...", prefix);
	assert(vec->n < vec_target_size);

	printf("PASS\n");

	// # ZERO LENGTH AFTER THE LAST POP #

	printf("%sChecking post-remove length...", prefix);
	assert(vec->len == 0U);

	printf("PASS\n");

	// # REJECT LOOKUP AFTER THE LAST POP #

	printf("%sChecking post-remove elements...", prefix);

	value = vector_get(vec, 0U);
	assert(value == NULL);
	assert(vec->err == VECTOR_ERR_IVARG);

	printf("PASS\n");

	// # BACKING STORAGE SIZE AFTER SHRINK #

	printf("%sChecking backing size after shrink...", prefix);
	assert(vec->total_s == vec->n * vec->elem_s);

	printf("PASS\n");

	// # REUSE THE INTEGER VECTOR AFTER SHRINK #

	printf("%sChecking reuse after shrink...", prefix);

	vector_push_back(vec, &replacement);
	if (vec->err != VECTOR_ERR_OK) {
		goto VECTOR_INT_OPS_GROW_TEARDOWN;
	}

	assert(vec->len == 1U);

	value = vector_get(vec, 0U);
	assert(value != NULL);
	assert(memcmp(value, &replacement, sizeof(replacement)) == 0);

	printf("PASS\n");

	ret = true;

VECTOR_INT_OPS_GROW_TEARDOWN:
	vector_destroy(vec, true);
	return ret;
}

static bool string_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (vector): ";

	static const char words[][sizeof("zero")] = {
		"zero", "one!", "two!", "tri!", "four", "five", "six!"
	};
	static const char set[] = "done";

	const size_t vec_init_size = 3U;
	const size_t word_count = sizeof(words) / sizeof(words[0]);
	const size_t elem_s = sizeof(words[0]);

	vector_t *const vec = vector_init(elem_s, vec_init_size);
	const char *expected;
	const void *value;

	printf("%s===BEGIN VECTOR_STRING_OPS===\n", prefix);

	if (vec == NULL || vec->err != VECTOR_ERR_OK) {
		goto VECTOR_STRING_OPS_TEARDOWN;
	}

	// # APPEND STRINGS BEYOND INITIAL CAPACITY #

	printf("%sAdding strings beyond initial capacity...\n", prefix);

	for (size_t i = 0U; i < word_count; i++) {
		vector_push_back(vec, words[i]);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_STRING_OPS_TEARDOWN;
		}
	}

	// # REPLACE THE MIDDLE STRING #

	printf("%sReplacing the middle string...", prefix);

	vector_set(vec, word_count / 2U, set);
	if (vec->err != VECTOR_ERR_OK) {
		goto VECTOR_STRING_OPS_TEARDOWN;
	}

	printf("PASS\n");

	// # STRING COUNT AFTER REPLACEMENT #

	printf("%sChecking post-add length...", prefix);
	assert(vec->len == word_count);

	printf("PASS\n");

	// # POP STRINGS IN REVERSE INSERTION ORDER #

	printf("%sRemoving strings and checking their values...", prefix);

	for (size_t i = word_count; i > 0U; i--) {
		expected = (i - 1U == word_count / 2U) ? set : words[i - 1U];
		value = vector_get(vec, i - 1U);
		assert(value != NULL);
		assert(memcmp(value, expected, elem_s) == 0);

		vector_pop_back(vec);
		if (vec->err != VECTOR_ERR_OK) {
			goto VECTOR_STRING_OPS_TEARDOWN;
		}

		assert(vec->total_s == vec->n * elem_s);
	}

	printf("PASS\n");

	// # REUSE THE STRING VECTOR AFTER SHRINK #

	printf("%sChecking reuse after shrink...", prefix);
	assert(vec->len == 0U);

	vector_push_back(vec, words[0]);
	if (vec->err != VECTOR_ERR_OK) {
		goto VECTOR_STRING_OPS_TEARDOWN;
	}

	assert(vec->len == 1U);

	value = vector_get(vec, 0U);
	assert(value != NULL);
	assert(memcmp(value, words[0], elem_s) == 0);

	printf("PASS\n");

	ret = true;

VECTOR_STRING_OPS_TEARDOWN:
	vector_destroy(vec, true);
	return ret;
}

int main(void) {
	enum { VECTOR_TEST_NO_GROW = 1, VECTOR_TEST_GROW, VECTOR_TEST_STRINGS };

	vector_destroy(NULL, false);
	vector_destroy(NULL, true);
	pinit_ops();

	if (!int_ops_no_grow()) {
		fprintf(stderr, "MAIN: no-grow test failed.\n");
		return VECTOR_TEST_NO_GROW;
	}

	if (!int_ops_grow()) {
		fprintf(stderr, "MAIN: grow test failed.\n");
		return VECTOR_TEST_GROW;
	}

	if (!string_ops()) {
		fprintf(stderr, "MAIN: string test failed.\n");
		return VECTOR_TEST_STRINGS;
	}

	return EXIT_SUCCESS;
}
