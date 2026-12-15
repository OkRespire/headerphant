#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "linkedlist.h"

static void pinit_ops(void) {
	const size_t capacity = 3U;
	static char key[] = "same";
	static int first = 1, second = 2;
	linkedlist_t ll;
	const void *value;

	// # REINITIALIZATION AFTER ZERO CAPACITY #

	printf("[HEADERPHANT] (linkedlist): Checking in-place initialization and explicit growth...");

	linkedlist_pinit(&ll, 0U);
	assert(ll.err == LL_ERR_IVARG);
	linkedlist_destroy(&ll, false);

	linkedlist_pinit(&ll, capacity);
	assert(ll.err == LL_ERR_OK && ll.n == capacity && ll.len == 0U);

	// # GROWTH PRESERVES DUPLICATE KEY ORDER AND VALUE POINTERS #

	linkedlist_insert(&ll, key, sizeof(key), &first, sizeof(first));
	assert(ll.err == LL_ERR_OK);
	linkedlist_insert(&ll, key, sizeof(key), &second, sizeof(second));
	assert(ll.err == LL_ERR_OK);

	linkedlist_realloc(&ll);
	assert(ll.err == LL_ERR_OK && ll.n == capacity * 2U && ll.len == 2U);
	value = linkedlist_search(&ll, key, sizeof(key));
	assert(ll.err == LL_ERR_OK && value == &first);

	linkedlist_remove(&ll, key, sizeof(key));
	assert(ll.err == LL_ERR_OK && ll.len == 1U);
	value = linkedlist_search(&ll, key, sizeof(key));
	assert(ll.err == LL_ERR_OK && value == &second);

	linkedlist_destroy(&ll, false);
	printf("PASS\n");
}

static bool int_ops_no_grow(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (linkedlist): ";

	enum { LINKEDLIST_SIZE = 256U };
	static size_t keys[LINKEDLIST_SIZE], data[LINKEDLIST_SIZE];
	const size_t middle = LINKEDLIST_SIZE / 2U;
	const size_t missing = LINKEDLIST_SIZE;

	linkedlist_t *const ll = linkedlist_init(LINKEDLIST_SIZE);
	const void *value;
	size_t remaining;

	printf("%s===BEGIN LINKEDLIST_INT_OPS_NO_GROW===\n", prefix);

	if (ll == NULL || ll->err != LL_ERR_OK) {
		goto LINKEDLIST_INT_OPS_NO_GROW_TEARDOWN;
	}

	// # INITIAL CAPACITY AND LENGTH #

	printf("%sChecking post-init size and length...", prefix);
	assert(ll->n == LINKEDLIST_SIZE);
	assert(ll->len == 0U);

	printf("PASS\n");

	// # SEARCH AND REMOVE ON AN EMPTY LIST #

	printf("%sChecking missing keys...", prefix);

	value = linkedlist_search(ll, &missing, sizeof(missing));
	assert(value == NULL);
	assert(ll->err == LL_ERR_NOFND);

	linkedlist_remove(ll, &missing, sizeof(missing));
	assert(ll->err == LL_ERR_EMPTY);

	printf("PASS\n");

	// # FILL TO CAPACITY WITHOUT GROWTH #

	printf("%sAdding elements...\n", prefix);

	for (size_t i = 0U; i < LINKEDLIST_SIZE; i++) {
		keys[i] = i;
		data[i] = LINKEDLIST_SIZE - i;

		linkedlist_insert(ll, &keys[i], sizeof(keys[i]), &data[i], sizeof(data[i]));
		if (ll->err != LL_ERR_OK) {
			goto LINKEDLIST_INT_OPS_NO_GROW_TEARDOWN;
		}
	}

	printf("%sChecking post-add length and capacity...", prefix);
	assert(ll->len == LINKEDLIST_SIZE);
	assert(ll->n == LINKEDLIST_SIZE);

	printf("PASS\n");

	// # LOOK UP EVERY INSERTED VALUE #

	printf("%sChecking element values...", prefix);

	for (size_t i = 0U; i < LINKEDLIST_SIZE; i++) {
		value = linkedlist_search(ll, &keys[i], sizeof(keys[i]));
		assert(value != NULL);
		assert(memcmp(value, &data[i], sizeof(data[i])) == 0);
	}

	printf("PASS\n");

	// # REMOVE THE MIDDLE NODE #

	printf("%sRemoving the middle element...", prefix);

	linkedlist_remove(ll, &keys[middle], sizeof(keys[middle]));
	if (ll->err != LL_ERR_OK) {
		goto LINKEDLIST_INT_OPS_NO_GROW_TEARDOWN;
	}

	remaining = LINKEDLIST_SIZE - 1U;
	assert(ll->len == remaining);

	value = linkedlist_search(ll, &keys[middle], sizeof(keys[middle]));
	assert(value == NULL);
	assert(ll->err == LL_ERR_NOFND);

	printf("PASS\n");

	// # REMOVE THE REMAINING NODES FROM THE TAIL #

	printf("%sRemoving remaining elements from the tail...", prefix);

	for (size_t i = LINKEDLIST_SIZE; i > 0U; i--) {
		if (i - 1U == middle) {
			continue;
		}

		linkedlist_remove(ll, &keys[i - 1U], sizeof(keys[i - 1U]));
		if (ll->err != LL_ERR_OK) {
			goto LINKEDLIST_INT_OPS_NO_GROW_TEARDOWN;
		}

		remaining--;
		assert(ll->len == remaining);

		value = linkedlist_search(ll, &keys[i - 1U], sizeof(keys[i - 1U]));
		assert(value == NULL);
		assert(ll->err == LL_ERR_NOFND);
	}

	printf("PASS\n");

	// # REUSE AN EMPTIED LIST #

	printf("%sChecking reuse after emptying...", prefix);

	linkedlist_insert(ll, &keys[middle], sizeof(keys[middle]), &data[middle], sizeof(data[middle]));
	if (ll->err != LL_ERR_OK) {
		goto LINKEDLIST_INT_OPS_NO_GROW_TEARDOWN;
	}

	assert(ll->len == 1U);
	assert(ll->n == LINKEDLIST_SIZE);

	value = linkedlist_search(ll, &keys[middle], sizeof(keys[middle]));
	assert(value != NULL);
	assert(memcmp(value, &data[middle], sizeof(data[middle])) == 0);

	printf("PASS\n");

	ret = true;

LINKEDLIST_INT_OPS_NO_GROW_TEARDOWN:
	linkedlist_destroy(ll, true);
	return ret;
}

static bool int_ops_grow(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (linkedlist): ";

	static size_t keys[] = {0U, 1U, 2U, 3U, 4U, 5U};
	static size_t data[] = {6U, 5U, 4U, 3U, 2U, 1U};
	const size_t ll_init_size = 2U;
	const size_t fill_size = ll_init_size * 2U;
	const size_t target_size = sizeof(keys) / sizeof(keys[0]);

	linkedlist_t *const ll = linkedlist_init(ll_init_size);
	const void *value;

	printf("%s===BEGIN LINKEDLIST_INT_OPS_GROW===\n", prefix);

	if (ll == NULL || ll->err != LL_ERR_OK) {
		goto LINKEDLIST_INT_OPS_GROW_TEARDOWN;
	}

	// # GROW BEYOND INITIAL CAPACITY #

	printf("%sAdding elements beyond initial capacity...\n", prefix);

	for (size_t i = 0U; i < fill_size; i++) {
		linkedlist_insert(ll, &keys[i], sizeof(keys[i]), &data[i], sizeof(data[i]));
		if (ll->err != LL_ERR_OK) {
			goto LINKEDLIST_INT_OPS_GROW_TEARDOWN;
		}
	}

	// # REMOVE THE HEAD AFTER GROWTH #

	printf("%sRemoving the head before reusing its node...", prefix);

	linkedlist_remove(ll, &keys[0], sizeof(keys[0]));
	if (ll->err != LL_ERR_OK) {
		goto LINKEDLIST_INT_OPS_GROW_TEARDOWN;
	}

	printf("PASS\n");

	// # REUSE THE FREED NODE BEFORE GROWING AGAIN #

	printf("%sReusing a node and growing again...\n", prefix);

	for (size_t i = fill_size; i < target_size; i++) {
		linkedlist_insert(ll, &keys[i], sizeof(keys[i]), &data[i], sizeof(data[i]));
		if (ll->err != LL_ERR_OK) {
			goto LINKEDLIST_INT_OPS_GROW_TEARDOWN;
		}
	}

	printf("%sChecking length and capacity after growth...", prefix);
	assert(ll->len == target_size - 1U);
	assert(ll->n > fill_size);

	printf("PASS\n");

	// # DELETED AND SURVIVING KEYS AFTER GROWTH #

	printf("%sChecking surviving values after growth...", prefix);

	value = linkedlist_search(ll, &keys[0], sizeof(keys[0]));
	assert(value == NULL);
	assert(ll->err == LL_ERR_NOFND);

	for (size_t i = 1U; i < target_size; i++) {
		value = linkedlist_search(ll, &keys[i], sizeof(keys[i]));
		assert(value != NULL);
		assert(memcmp(value, &data[i], sizeof(data[i])) == 0);
	}

	printf("PASS\n");

	// # REINSERT THE REMOVED KEY USING THE REBUILT FREE LIST #

	printf("%sChecking the rebuilt free-node queue...", prefix);

	linkedlist_insert(ll, &keys[0], sizeof(keys[0]), &data[0], sizeof(data[0]));
	if (ll->err != LL_ERR_OK) {
		goto LINKEDLIST_INT_OPS_GROW_TEARDOWN;
	}

	assert(ll->len == target_size);

	value = linkedlist_search(ll, &keys[0], sizeof(keys[0]));
	assert(value != NULL);
	assert(memcmp(value, &data[0], sizeof(data[0])) == 0);

	printf("PASS\n");

	// # REMOVE ALL NODES AFTER GROWTH #

	printf("%sRemoving elements after growth...", prefix);

	for (size_t i = 0U; i < target_size; i++) {
		linkedlist_remove(ll, &keys[i], sizeof(keys[i]));
		if (ll->err != LL_ERR_OK) {
			goto LINKEDLIST_INT_OPS_GROW_TEARDOWN;
		}

		assert(ll->len == target_size - i - 1U);

		value = linkedlist_search(ll, &keys[i], sizeof(keys[i]));
		assert(value == NULL);
		assert(ll->err == LL_ERR_NOFND);
	}

	printf("PASS\n");

	ret = true;

LINKEDLIST_INT_OPS_GROW_TEARDOWN:
	linkedlist_destroy(ll, true);
	return ret;
}

int main(void) {
	enum { LINKEDLIST_TEST_NO_GROW = 1, LINKEDLIST_TEST_GROW };

	linkedlist_destroy(NULL, false);
	linkedlist_destroy(NULL, true);
	pinit_ops();

	if (!int_ops_no_grow()) {
		fprintf(stderr, "MAIN: linked-list no-grow test failed.\n");
		return LINKEDLIST_TEST_NO_GROW;
	}

	if (!int_ops_grow()) {
		fprintf(stderr, "MAIN: linked-list grow test failed.\n");
		return LINKEDLIST_TEST_GROW;
	}

	return EXIT_SUCCESS;
}
