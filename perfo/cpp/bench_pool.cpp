#include <memory>
#include <memory_resource>
#include <string_view>
#include <vector>

#include "bench.h"

using allocator_t = std::pmr::polymorphic_allocator<uint64_t>;

static void acquire(allocator_t &allocator, std::vector<uint64_t *> &slots) {
	for (size_t i = 0U; i < slots.size(); i++) {
		slots[i] = allocator.allocate(1U);
	}
}

static void release_slots(allocator_t &allocator, const std::vector<uint64_t *> &slots) {
	for (size_t i = 0U; i < slots.size(); i++) {
		allocator.deallocate(slots[i], 1U);
	}
}

static uint64_t bench_release(allocator_t &allocator, std::vector<uint64_t *> &slots) {
	const uint64_t start = bench_start();

	release_slots(allocator, slots);

	const uint64_t elapsed = bench_elapsed(start);

	acquire(allocator, slots);

	return elapsed;
}

static uint64_t bench_reuse(allocator_t &allocator, std::vector<uint64_t *> &slots) {
	release_slots(allocator, slots);

	const uint64_t start = bench_start();

	acquire(allocator, slots);

	return bench_elapsed(start);
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool release = op == "release";

	std::vector<uint64_t *> slots(capacity);

	if ((!release && op != "reuse") || count % capacity != 0U) {
		return false;
	}

	// # FRESH POOL FOR EACH BATCH #

	for (size_t base = 0U; base < count; base += capacity) {
		const auto pool = std::make_unique<std::pmr::unsynchronized_pool_resource>();
		allocator_t allocator(pool.get());

		// # WARM EVERY SLOT BEFORE TIMING #

		acquire(allocator, slots);

		for (size_t i = 0U; i < capacity; i++) {
			allocator.construct(slots[i], i);
		}

		release_slots(allocator, slots);
		acquire(allocator, slots);

		// # RELEASE LIVE SLOTS OR REUSE RELEASED SLOTS #

		if (release) {
			*elapsed += bench_release(allocator, slots);
		} else {
			*elapsed += bench_reuse(allocator, slots);
		}

		// # DISTINCT WRITABLE SLOTS AFTER REACQUISITION #

		for (size_t i = 0U; i < capacity; i++) {
			allocator.construct(slots[i], i);
		}

		for (size_t i = 0U; i < capacity; i++) {
			if (*slots[i] != i) {
				return false;
			}

			*checksum += 1U;
		}
	}

	return true;
}
