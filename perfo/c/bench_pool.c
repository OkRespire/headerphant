#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "pool.h"

static bool acquire(pool_t *const pool, uint64_t **const slots, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		slots[i] = (uint64_t *)pool_alloc(pool);
		if (pool->err != POOL_ERR_OK || slots[i] == NULL) {
			return false;
		}
	}

	return true;
}

static bool release_slots(pool_t *const pool, uint64_t *const *const slots, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		pool_free(pool, slots[i]);
		if (pool->err != POOL_ERR_OK) {
			return false;
		}
	}

	return true;
}

static bool bench_release(pool_t *const pool, uint64_t **const slots, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	if (!release_slots(pool, slots, count)) {
		return false;
	}

	*elapsed += bench_elapsed(start);

	return acquire(pool, slots, count);
}

static bool bench_reuse(pool_t *const pool, uint64_t **const slots, const size_t count,
	uint64_t *const elapsed) {
	uint64_t start;

	if (!release_slots(pool, slots, count)) {
		return false;
	}

	start = bench_start();

	if (!acquire(pool, slots, count)) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false, ok;

	const bool release = strcmp(op, "release") == 0;

	uint64_t **const slots = (uint64_t **)calloc(capacity, sizeof(*slots));
	pool_t *pool = NULL;

	if (slots == NULL) {
		return false;
	}

	if ((!release && strcmp(op, "reuse") != 0) || count % capacity != 0U) {
		goto POOL_BENCH_TEARDOWN;
	}

	// # FRESH POOL FOR EACH BATCH #

	for (size_t base = 0U; base < count; base += capacity) {
		pool = pool_init(capacity, sizeof(**slots));
		if (pool == NULL || pool->err != POOL_ERR_OK) {
			goto POOL_BENCH_TEARDOWN;
		}

		// # WARM EVERY SLOT BEFORE TIMING #

		if (!acquire(pool, slots, capacity)) {
			goto POOL_BENCH_TEARDOWN;
		}

		for (size_t i = 0U; i < capacity; i++) {
			*slots[i] = (uint64_t)i;
		}

		if (!release_slots(pool, slots, capacity) || !acquire(pool, slots, capacity)) {
			goto POOL_BENCH_TEARDOWN;
		}

		// # RELEASE LIVE SLOTS OR REUSE RELEASED SLOTS #

		if (release) {
			ok = bench_release(pool, slots, capacity, elapsed);
		} else {
			ok = bench_reuse(pool, slots, capacity, elapsed);
		}

		if (!ok) {
			goto POOL_BENCH_TEARDOWN;
		}

		// # DISTINCT WRITABLE SLOTS AFTER REACQUISITION #

		for (size_t i = 0U; i < capacity; i++) {
			*slots[i] = (uint64_t)i;
		}

		for (size_t i = 0U; i < capacity; i++) {
			if (*slots[i] != (uint64_t)i) {
				goto POOL_BENCH_TEARDOWN;
			}

			*checksum += 1U;
		}

		pool_destroy(pool, true);
		pool = NULL;
	}

	ret = true;

POOL_BENCH_TEARDOWN:
	pool_destroy(pool, true);
	free(slots);
	return ret;
}
