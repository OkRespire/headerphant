#include <algorithm>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "bench.h"

using map_t = std::unordered_map<std::string, uint64_t>;

static bool bench_insert(map_t &map, const std::vector<std::string> &keys,
	const std::vector<uint64_t> &values, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < keys.size(); i++) {
		if (!map.emplace(keys[i], values[i]).second) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static uint64_t bench_get(const map_t &map, const std::vector<std::string> &queries,
	std::vector<uint64_t> &output) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < queries.size(); i++) {
		const auto item = map.find(queries[i]);

		output[i] = item == map.end()
			? 0U
			: item->second;
	}

	return bench_elapsed(start);
}

static bool bench_delete(map_t &map, const std::vector<std::string> &queries, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < queries.size(); i++) {
		if (map.erase(queries[i]) != 1U) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool insert = op == "insert";
	const bool get = op == "get";
	const bool miss = get && capacity != count;

	const char *const domain = miss
		? "example.net"
		: "example.com";

	std::vector<std::string> keys(count);
	std::vector<uint64_t> values(count);
	std::vector<std::string> queries(insert
		? 0U
		: count);
	std::vector<uint64_t> output(get
		? count
		: 0U);

	const auto map = std::make_unique<map_t>();
	size_t index = 0U;

	map->reserve(insert
		? capacity
		: count * 2U);

	if (!insert && !get && op != "delete") {
		return false;
	}

	// # PERMUTED QUERIES WITH MATCHING KEY LENGTHS #

	for (size_t i = 0U; i < count; i++) {
		keys[i] = "user-" + std::to_string(i) + "@example.com";
		values[i] = i + 1U;

		if (insert) {
			continue;
		}

		index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);
		queries[i] = "user-" + std::to_string(index) + "@" + domain;
	}

	// # PREFILL THE MAP FOR LOOKUP AND DELETION #

	if (!insert) {
		for (size_t i = 0U; i < count; i++) {
			map->emplace(keys[i], values[i]);
		}
	}

	// # INSERT, LOOKUP OR DELETION WITH WARM STORAGE #

	if (insert) {
		map->emplace(keys[0], values[0]);
		map->clear();

		if (!bench_insert(*map, keys, values, elapsed)) {
			return false;
		}
	} else if (get) {
		std::fill(output.begin(), output.end(), UINT64_MAX);

		*elapsed += bench_get(*map, queries, output);
	} else if (!bench_delete(*map, queries, elapsed)) {
		return false;
	}

	// # FINAL SIZE AND VALUE FOR EACH KEY #

	if (map->size() != (insert || get
		? count
		: 0U)) {
		return false;
	}

	index = 0U;
	for (size_t i = 0U; i < count; i++) {
		if (get) {
			index = (index * BENCH_INDEX_MULTIPLIER + BENCH_INDEX_INCREMENT) & (count - 1U);

			if (output[i] != (miss
				? 0U
				: values[index])) {
				return false;
			}

			*checksum += output[i];
			continue;
		}

		const auto item = map->find(keys[i]);
		if (insert) {
			if (item == map->end() || item->second != values[i]) {
				return false;
			}

			*checksum += item->second;
		} else if (item != map->end()) {
			return false;
		} else {
			*checksum += 1U;
		}
	}

	return true;
}
