#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "arena.h"

static bool alloc_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (arena): ";

	static const char first[] = "ab";
	static const char second[] = "cdef";
	static const char third[] = "g";

	const size_t used = sizeof(first) + sizeof(second) + sizeof(third);
	const size_t capacity = used + 1U;

	arena_t *const are = arena_init(capacity);
	char *a, *b, *c;
	const void *reuse;

	printf("%s===BEGIN ARENA_ALLOC_OPS===\n", prefix);

	if (are == NULL || are->err != ARENA_ERR_OK) {
		goto ARENA_ALLOC_OPS_TEARDOWN;
	}

	// # INITIAL CAPACITY AND USAGE #

	printf("%sChecking initial capacity and usage...", prefix);
	assert(are->n == capacity);
	assert(are->len == 0U);

	printf("PASS\n");

	// # NONOVERLAPPING ALLOCATIONS #

	printf("%sChecking that allocations do not overlap...", prefix);

	a = (char *)arena_alloc(are, sizeof(first));
	if (are->err != ARENA_ERR_OK) {
		goto ARENA_ALLOC_OPS_TEARDOWN;
	}

	assert(a != NULL);
	memcpy(a, first, sizeof(first));

	b = (char *)arena_alloc(are, sizeof(second));
	if (are->err != ARENA_ERR_OK) {
		goto ARENA_ALLOC_OPS_TEARDOWN;
	}

	assert(b != NULL);
	memcpy(b, second, sizeof(second));

	c = (char *)arena_alloc(are, sizeof(third));
	if (are->err != ARENA_ERR_OK) {
		goto ARENA_ALLOC_OPS_TEARDOWN;
	}

	assert(c != NULL);
	assert(are->n == capacity);
	memcpy(c, third, sizeof(third));

	assert(are->len == used);
	assert(memcmp(a, first, sizeof(first)) == 0);
	assert(memcmp(b, second, sizeof(second)) == 0);
	assert(memcmp(c, third, sizeof(third)) == 0);

	printf("PASS\n");

	// # RESET REUSES THE FIRST ADDRESS #

	printf("%sChecking reset, reuse and an exact fit...", prefix);

	arena_reset(are);
	assert(are->err == ARENA_ERR_OK);
	assert(are->len == 0U);
	assert(are->n == capacity);

	reuse = arena_alloc(are, sizeof(first));
	if (are->err != ARENA_ERR_OK) {
		goto ARENA_ALLOC_OPS_TEARDOWN;
	}

	assert(reuse == a);
	assert(are->len == sizeof(first));

	// # EXACT FIT IN REMAINING SPACE #

	reuse = arena_alloc(are, capacity - sizeof(first));
	if (are->err != ARENA_ERR_OK) {
		goto ARENA_ALLOC_OPS_TEARDOWN;
	}

	assert(reuse != NULL);
	assert(are->len == capacity);
	assert(are->n == capacity);

	printf("PASS\n");

	ret = true;

ARENA_ALLOC_OPS_TEARDOWN:
	arena_destroy(are, true);
	return ret;
}

static bool capacity_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (arena): ";

	const size_t capacity = 8U;
	const size_t used = 3U;
	const size_t remaining = capacity - used;
	const unsigned char fill = 'x';

	arena_t *const are = arena_init(capacity);
	unsigned char *first;
	const void *alloc;

	printf("%s===BEGIN ARENA_CAPACITY_OPS===\n", prefix);

	if (are == NULL || are->err != ARENA_ERR_OK) {
		goto ARENA_CAPACITY_OPS_TEARDOWN;
	}

	// # ONE BYTE BEYOND REMAINING CAPACITY #

	printf("%sChecking that requests beyond capacity leave allocations intact...", prefix);

	first = (unsigned char *)arena_alloc(are, used);
	if (are->err != ARENA_ERR_OK) {
		goto ARENA_CAPACITY_OPS_TEARDOWN;
	}

	assert(first != NULL);
	memset(first, fill, used);

	alloc = arena_alloc(are, remaining + 1U);
	assert(alloc == NULL);
	assert(are->err == ARENA_ERR_ALLOC);
	assert(are->n == capacity);
	assert(are->len == used);

	// # SIZE_MAX REQUEST PRESERVES EXISTING DATA #

	alloc = arena_alloc(are, SIZE_MAX);
	assert(alloc == NULL);
	assert(are->err == ARENA_ERR_ALLOC);
	assert(are->n == capacity);
	assert(are->len == used);
	assert(first[used - 1U] == fill);

	printf("PASS\n");

	// # REMAINING SPACE AFTER FAILED ALLOCATIONS #

	printf("%sChecking that a failed request leaves space available...", prefix);

	alloc = arena_alloc(are, remaining);
	assert(alloc != NULL);
	assert(are->err == ARENA_ERR_OK);
	assert(are->len == capacity);

	// # ALLOCATION FROM A FULL ARENA #

	alloc = arena_alloc(are, 1U);
	assert(alloc == NULL);
	assert(are->err == ARENA_ERR_ALLOC);
	assert(are->len == capacity);

	// # RESET AFTER EXHAUSTION #

	arena_reset(are);
	assert(are->err == ARENA_ERR_OK);
	assert(are->len == 0U);
	assert(are->n == capacity);

	printf("PASS\n");

	// # REINITIALIZE THE SAME ARENA WITH A SMALLER CAPACITY #

	printf("%sChecking in-place initialization after destruction...", prefix);

	arena_destroy(are, false);
	arena_pinit(are, remaining);
	if (are->err != ARENA_ERR_OK) {
		goto ARENA_CAPACITY_OPS_TEARDOWN;
	}
	assert(are->n == remaining && are->len == 0U);

	alloc = arena_alloc(are, capacity);
	assert(alloc == NULL && are->err == ARENA_ERR_ALLOC);
	alloc = arena_alloc(are, remaining);
	assert(alloc != NULL && are->err == ARENA_ERR_OK);
	assert(are->len == remaining);

	printf("PASS\n");

	ret = true;

ARENA_CAPACITY_OPS_TEARDOWN:
	arena_destroy(are, true);
	return ret;
}

int main(void) {
	arena_destroy(NULL, false);
	arena_destroy(NULL, true);

	if (!alloc_ops()) {
		fprintf(stderr, "MAIN: Arena allocation test failed.\n");
		return EXIT_FAILURE;
	}

	if (!capacity_ops()) {
		fprintf(stderr, "MAIN: Arena capacity test failed.\n");
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
