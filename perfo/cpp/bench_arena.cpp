#include <memory>
#include <memory_resource>
#include <string_view>
#include <vector>

#include "bench.h"

using arena_t = std::pmr::monotonic_buffer_resource;

static bool bench_allocate(arena_t &arena, std::vector<uint64_t *> &slots, const size_t count,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		slots[i] = static_cast<uint64_t *>(arena.allocate(sizeof(uint64_t), alignof(uint64_t)));
	}

	*elapsed += bench_elapsed(start);

	// # DISTINCT WRITABLE SLOTS IN A SINGLE ARENA #

	for (size_t i = 0U; i < count; i++) {
		*slots[i] = i;
	}

	for (size_t i = 0U; i < count; i++) {
		if (*slots[i] != i) {
			return false;
		}

		*checksum += 1U;
	}

	return true;
}

static bool bench_reset(const std::vector<std::unique_ptr<arena_t>> &arenas, std::vector<uint64_t *> &slots,
	const size_t count, uint64_t *const elapsed, uint64_t *const checksum) {
	for (size_t i = 0U; i < count; i++) {
		slots[i] = static_cast<uint64_t *>(arenas[i]->allocate(sizeof(uint64_t), alignof(uint64_t)));
	}

	// # RESET INDEPENDENT FULL ARENAS #

	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		arenas[i]->release();
	}

	*elapsed += bench_elapsed(start);

	// # RESET REUSES THE FIRST ADDRESS #

	for (size_t i = 0U; i < count; i++) {
		if (arenas[i]->allocate(sizeof(uint64_t), alignof(uint64_t)) != slots[i]) {
			return false;
		}

		*checksum += 1U;
	}

	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool reset = op == "reset";
	const size_t n = reset
		? count
		: 1U;

	std::vector<std::unique_ptr<uint64_t[]>> storage(n);
	std::vector<std::unique_ptr<arena_t>> arenas(n);
	std::vector<uint64_t *> slots(count);

	if ((!reset && op != "allocate") || capacity != (reset
		? 1U
		: count)) {
		return false;
	}

	// # ONE ARENA PER BATCH OR ONE PER RESET #

	bench_zero(slots.data(), count * sizeof(uint64_t *));

	for (size_t i = 0U; i < n; i++) {
		storage[i] = std::make_unique<uint64_t[]>(capacity);
		bench_zero(storage[i].get(), capacity * sizeof(uint64_t));

		arenas[i] = std::make_unique<arena_t>(storage[i].get(), capacity * sizeof(uint64_t),
			std::pmr::null_memory_resource());
	}

	if (reset) {
		return bench_reset(arenas, slots, count, elapsed, checksum);
	} else {
		return bench_allocate(*arenas[0], slots, count, elapsed, checksum);
	}
}
