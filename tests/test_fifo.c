#undef NDEBUG // Keep test assertions enabled in every build.
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "fifo.h"

static void pinit_ops(void) {
	const size_t capacity = 4U;
	const size_t removed = 2U;
	fifo_t fifo;
	size_t value;

	// # INVALID DIMENSIONS AND SIZE OVERFLOW #

	printf("[HEADERPHANT] (fifo): Checking invalid sizes and in-place initialization...");

	fifo_pinit(&fifo, 0U, capacity);
	assert(fifo.err == FIFO_ERR_IVARG);
	fifo_destroy(&fifo, false);

	fifo_pinit(&fifo, sizeof(value), 0U);
	assert(fifo.err == FIFO_ERR_IVARG);
	fifo_destroy(&fifo, false);

	fifo_pinit(&fifo, sizeof(value), SIZE_MAX / sizeof(value) + 1U);
	assert(fifo.err == FIFO_ERR_IVARG);
	fifo_destroy(&fifo, false);

	fifo_pinit(&fifo, sizeof(value), capacity);
	assert(fifo.err == FIFO_ERR_OK && fifo.n == capacity && fifo.len == 0U);

	printf("PASS\n");

	// # EXPLICIT GROWTH OF A PARTIALLY FULL WRAPPED QUEUE #

	printf("[HEADERPHANT] (fifo): Growing a wrapped queue before it fills...");

	for (size_t i = 0U; i < capacity; i++) {
		fifo_push(&fifo, &i);
		assert(fifo.err == FIFO_ERR_OK);
	}
	for (size_t i = 0U; i < removed; i++) {
		fifo_pop(&fifo, &value);
		assert(fifo.err == FIFO_ERR_OK && value == i);
	}
	fifo_push(&fifo, &capacity);
	assert(fifo.err == FIFO_ERR_OK);

	fifo_realloc(&fifo);
	assert(fifo.err == FIFO_ERR_OK && fifo.n == capacity * 2U);
	assert(fifo.len == capacity - removed + 1U);

	value = capacity + 1U;
	fifo_push(&fifo, &value);
	assert(fifo.err == FIFO_ERR_OK);
	for (size_t i = removed; i <= capacity + 1U; i++) {
		fifo_pop(&fifo, &value);
		assert(fifo.err == FIFO_ERR_OK && value == i);
	}
	assert(fifo.len == 0U);

	fifo_destroy(&fifo, false);
	printf("PASS\n");
}

static bool int_ops(void) {
	bool ret = false;

	static const char prefix[] = "[HEADERPHANT] (fifo): ";

	const size_t capacity = 4U;
	const size_t removed = capacity / 2U;
	const size_t target_size = capacity + removed + 1U;

	fifo_t *const fifo = fifo_init(sizeof(size_t), capacity);
	size_t value, input;

	printf("%s===BEGIN FIFO_INT_OPS===\n", prefix);

	if (fifo == NULL || fifo->err != FIFO_ERR_OK) {
		goto FIFO_INT_OPS_TEARDOWN;
	}

	// # FILL AND PARTIALLY DRAIN THE QUEUE #

	printf("%sFilling the queue and removing its first elements...", prefix);

	for (size_t i = 0U; i < capacity; i++) {
		fifo_push(fifo, &i);
		if (fifo->err != FIFO_ERR_OK) {
			goto FIFO_INT_OPS_TEARDOWN;
		}
	}

	for (size_t i = 0U; i < removed; i++) {
		fifo_pop(fifo, &value);
		if (fifo->err != FIFO_ERR_OK) {
			goto FIFO_INT_OPS_TEARDOWN;
		}

		assert(memcmp(&value, &i, sizeof(value)) == 0);
	}

	printf("PASS\n");

	// # GROWTH AFTER WRAPAROUND #

	printf("%sWrapping and growing beyond capacity...", prefix);

	for (size_t i = capacity; i < target_size; i++) {
		fifo_push(fifo, &i);
		if (fifo->err != FIFO_ERR_OK) {
			goto FIFO_INT_OPS_TEARDOWN;
		}
	}

	assert(fifo->len == target_size - removed);
	assert(fifo->n > capacity);

	printf("PASS\n");

	// # FIFO ORDER AFTER GROWTH #

	printf("%sChecking FIFO order after growth...", prefix);

	for (size_t i = removed; i < target_size; i++) {
		fifo_pop(fifo, &value);
		if (fifo->err != FIFO_ERR_OK) {
			goto FIFO_INT_OPS_TEARDOWN;
		}

		assert(memcmp(&value, &i, sizeof(value)) == 0);
	}

	assert(fifo->len == 0U);

	// # POP FROM AN EMPTY QUEUE #

	fifo_pop(fifo, &value);
	assert(fifo->err == FIFO_ERR_EMPTY);

	printf("PASS\n");

	// # REUSE ACROSS HEAD AND TAIL WRAPAROUND #

	printf("%sChecking reuse across head and tail wrap...", prefix);

	for (size_t i = 0U; i < fifo->n; i++) {
		input = target_size + i;
		fifo_push(fifo, &input);
		if (fifo->err != FIFO_ERR_OK) {
			goto FIFO_INT_OPS_TEARDOWN;
		}

		fifo_pop(fifo, &value);
		if (fifo->err != FIFO_ERR_OK) {
			goto FIFO_INT_OPS_TEARDOWN;
		}

		assert(memcmp(&value, &input, sizeof(value)) == 0);
	}

	printf("PASS\n");

	ret = true;

FIFO_INT_OPS_TEARDOWN:
	fifo_destroy(fifo, true);
	return ret;
}

int main(void) {
	fifo_destroy(NULL, false);
	fifo_destroy(NULL, true);
	pinit_ops();

	if (!int_ops()) {
		fprintf(stderr, "MAIN: FIFO integer test failed.\n");
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
