#include <algorithm>
#include <cstring>
#include <list>
#include <memory>
#include <memory_resource>
#include <string_view>
#include <vector>

#include "bench.h"

enum { BENCH_KEY_SIZES = 4U, BENCH_KEY_BYTES = 1U << (BENCH_KEY_SIZES - 1U) };

struct entry_t {
	uint8_t key[BENCH_KEY_BYTES];
	size_t key_s;
	uint64_t value;
};

using list_t = std::pmr::list<const entry_t *>;

static auto find(const list_t &list, const entry_t &query) {
	return std::find_if(list.begin(), list.end(), [&query](const entry_t *const entry) {
		return entry->key_s == query.key_s && std::memcmp(entry->key, query.key, query.key_s) == 0;
	});
}

static void fill(list_t &list, const entry_t *const entries, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		list.push_back(&entries[i]);
	}
}

static uint64_t bench_insert(list_t &list, const entry_t *const entries, const size_t count) {
	const uint64_t start = bench_start();

	fill(list, entries, count);

	return bench_elapsed(start);
}

static bool bench_search(const list_t &list, const entry_t *const entries,
	std::vector<const uint64_t *> &out, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < out.size(); i++) {
		const auto it = find(list, entries[i]);
		if (it == list.end()) {
			return false;
		}

		out[i] = &(*it)->value;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool drain(list_t &list, const entry_t *const entries, const size_t count) {
	for (size_t i = 0U; i < count; i++) {
		const auto it = find(list, entries[i]);
		if (it == list.end()) {
			return false;
		}

		list.erase(it);
	}

	return true;
}

static bool bench_remove(list_t &list, const entry_t *const entries, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	if (!drain(list, entries, count)) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return list.empty();
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool insert = op == "insert";
	const bool search = op == "search";
	const bool remove = op == "remove";

	std::vector<entry_t> entries(count);
	std::vector<entry_t> queries(capacity);
	std::vector<const uint64_t *> out(capacity);

	if ((!insert && !search && !remove) || count % capacity != 0U) {
		return false;
	}

	// # FOUR KEY LENGTHS PER LEADING BYTE #

	for (size_t i = 0U; i < count; i++) {
		entries[i].key[0] = static_cast<uint8_t>((i % capacity) / BENCH_KEY_SIZES);
		entries[i].key_s = 1U << (i % BENCH_KEY_SIZES);
		entries[i].value = i + 1U;
	}

	// # SEPARATE QUERY KEYS FOR EACH BATCH #

	for (size_t base = 0U; base < count; base += capacity) {
		const entry_t *const batch = entries.data() + base;

		std::copy_n(batch, capacity, queries.begin());
		bench_zero(out.data(), capacity * sizeof(*out.data()));

		const auto nodes = std::make_unique<std::pmr::unsynchronized_pool_resource>();
		const auto list = std::make_unique<list_t>(nodes.get());

		fill(*list, batch, capacity);
		if (list->size() != capacity) {
			return false;
		}

		// # INSERT INTO A WARM EMPTY LIST #

		if (insert) {
			if (!drain(*list, queries.data(), capacity) || !list->empty()) {
				return false;
			}

			*elapsed += bench_insert(*list, batch, capacity);
		}

		if (list->size() != capacity) {
			return false;
		}

		// # REMOVE OR SEARCH IN INSERTION ORDER #

		if (remove && !bench_remove(*list, queries.data(), capacity, elapsed)) {
			return false;
		}

		if (search) {
			if (!bench_search(*list, queries.data(), out, elapsed)) {
				return false;
			}
		} else {
			for (size_t i = 0U; i < capacity; i++) {
				const auto it = find(*list, queries[i]);

				out[i] = it == list->end()
					? nullptr
					: &(*it)->value;
			}
		}

		// # MISSING KEYS AFTER REMOVAL OR ORIGINAL VALUES #

		for (size_t i = 0U; i < capacity; i++) {
			if (remove
				? out[i] != nullptr
				: !out[i] || *out[i] != batch[i].value) {
				return false;
			}

			*checksum += batch[i].value;
		}
	}

	return true;
}
