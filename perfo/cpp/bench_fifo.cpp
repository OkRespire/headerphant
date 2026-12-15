#include <memory>
#include <queue>
#include <string_view>
#include <vector>

#include "bench.h"

static void drain(std::queue<uint64_t> &q, std::vector<uint64_t> &out) {
	for (size_t i = 0U; i < out.size(); i++) {
		out[i] = q.front();
		q.pop();
	}
}

static bool bench_pop(std::queue<uint64_t> &q, const std::vector<uint64_t> &values,
	std::vector<uint64_t> &out, uint64_t *const elapsed) {
	for (size_t i = 0U; i < values.size(); i++) {
		q.push(values[i]);
	}

	if (q.size() != values.size()) {
		return false;
	}

	// # POP FROM A PREFILLED QUEUE #

	const uint64_t start = bench_start();

	drain(q, out);

	*elapsed += bench_elapsed(start);
	return true;
}

bool bench_run(const char *const name, const size_t count, const size_t,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);

	std::vector<uint64_t> values(count), out(count);

	const auto q = std::make_unique<std::queue<uint64_t>>();

	if (op != "pop") {
		return false;
	}

	for (size_t i = 0U; i < count; i++) {
		values[i] = i + 1U;
	}

	bench_zero(out.data(), count * sizeof(uint64_t));

	if (!bench_pop(*q, values, out, elapsed) || !q->empty()) {
		return false;
	}

	// # FIFO ORDER AFTER DRAINING #

	for (size_t i = 0U; i < count; i++) {
		if (out[i] != values[i]) {
			return false;
		}

		*checksum += out[i];
	}

	return true;
}
