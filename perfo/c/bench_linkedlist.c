#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "linkedlist.h"

enum { BENCH_KEY_SIZES = 4U, BENCH_KEY_BYTES = 1U << (BENCH_KEY_SIZES - 1U) };

typedef struct {
	uint8_t key[BENCH_KEY_BYTES];
	size_t key_s;
	uint64_t value;
} entry_t;

static bool find(linkedlist_t *const list, const entry_t *const query, const uint64_t **const out) {
	*out = (const uint64_t *)linkedlist_search(list, query->key, query->key_s);
	return list->err == (*out == NULL
		? LL_ERR_NOFND
		: LL_ERR_OK);
}

static bool fill(linkedlist_t *const list, entry_t *const entries, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		linkedlist_insert(list, entries[i].key, entries[i].key_s, &entries[i].value, sizeof(entries[i].value));
		if (list->err != LL_ERR_OK) {
			return false;
		}
	}

	return true;
}

static bool bench_insert(linkedlist_t *const list, entry_t *const entries,
	const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	if (!fill(list, entries, count)) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_search(linkedlist_t *const list, const entry_t *const entries, const uint64_t **const out,
	const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		if (!find(list, &entries[i], &out[i]) || out[i] == NULL) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool drain(linkedlist_t *const list, const entry_t *const entries, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		linkedlist_remove(list, entries[i].key, entries[i].key_s);
		if (list->err != LL_ERR_OK) {
			return false;
		}
	}

	return true;
}

static bool bench_remove(linkedlist_t *const list, const entry_t *const entries, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	if (!drain(list, entries, count)) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return list->len == 0U;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	const bool insert = strcmp(op, "insert") == 0;
	const bool search = strcmp(op, "search") == 0;
	const bool remove = strcmp(op, "remove") == 0;

	entry_t *const entries = (entry_t *)calloc(count, sizeof(*entries));
	entry_t *const queries = (entry_t *)calloc(capacity, sizeof(*queries));
	const uint64_t **const out = (const uint64_t **)calloc(capacity, sizeof(*out));

	entry_t *batch;
	linkedlist_t *list = NULL;

	if ((!insert && !search && !remove) || count % capacity != 0U) {
		goto LIST_BENCH_TEARDOWN;
	}

	if (entries == NULL || queries == NULL || out == NULL) {
		goto LIST_BENCH_TEARDOWN;
	}

	// # FOUR KEY LENGTHS PER LEADING BYTE #

	for (size_t i = 0U; i < count; i++) {
		entries[i].key[0] = (uint8_t)((i % capacity) / BENCH_KEY_SIZES);
		entries[i].key_s = 1U << (i % BENCH_KEY_SIZES);
		entries[i].value = (uint64_t)i + 1U;
	}

	// # SEPARATE QUERY KEYS FOR EACH BATCH #

	for (size_t base = 0U; base < count; base += capacity) {
		batch = entries + base;
		memcpy(queries, batch, capacity * sizeof(*queries));
		bench_zero(out, capacity * sizeof(*out));

		list = linkedlist_init(capacity);
		if (list == NULL || list->err != LL_ERR_OK) {
			goto LIST_BENCH_TEARDOWN;
		}

		if (!fill(list, batch, capacity) || list->len != capacity) {
			goto LIST_BENCH_TEARDOWN;
		}

		// # INSERT INTO A WARM EMPTY LIST #

		if (insert && (!drain(list, queries, capacity) || list->len != 0U ||
				!bench_insert(list, batch, capacity, elapsed))) {
			goto LIST_BENCH_TEARDOWN;
		}

		if (list->len != capacity) {
			goto LIST_BENCH_TEARDOWN;
		}

		// # REMOVE OR SEARCH IN INSERTION ORDER #

		if (remove && !bench_remove(list, queries, capacity, elapsed)) {
			goto LIST_BENCH_TEARDOWN;
		}

		if (search) {
			if (!bench_search(list, queries, out, capacity, elapsed)) {
				goto LIST_BENCH_TEARDOWN;
			}
		} else {
			for (size_t i = 0U; i < capacity; i++) {
				if (!find(list, &queries[i], &out[i])) {
					goto LIST_BENCH_TEARDOWN;
				}
			}
		}

		// # MISSING KEYS AFTER REMOVAL OR ORIGINAL VALUES #

		for (size_t i = 0U; i < capacity; i++) {
			if (remove
				? out[i] != NULL
				: out[i] == NULL || *out[i] != batch[i].value) {
				goto LIST_BENCH_TEARDOWN;
			}

			*checksum += batch[i].value;
		}

		linkedlist_destroy(list, true);
		list = NULL;
	}

	ret = true;

LIST_BENCH_TEARDOWN:
	linkedlist_destroy(list, true);
	free(out);
	free(queries);
	free(entries);
	return ret;
}
