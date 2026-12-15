#include <iterator>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

#include "bench.h"

enum { BENCH_FIELDS = 3U };

struct sample_t {
	std::string text, other;
	std::string fields[BENCH_FIELDS];
};

struct reject_t {
	const char *bytes;
	size_t offset;
};

static uint64_t bench_compare(const std::vector<const sample_t *> &inputs, std::vector<uint8_t> &out) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < inputs.size(); i++) {
		out[i] = inputs[i]->text.compare(inputs[i]->other) < 0;
	}

	return bench_elapsed(start);
}

static uint64_t bench_find_byte(const std::vector<const sample_t *> &inputs, std::vector<size_t> &out) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < inputs.size(); i++) {
		out[i] = inputs[i]->text.find('|');
	}

	return bench_elapsed(start);
}

static uint64_t bench_find_substring(const std::vector<const sample_t *> &inputs, std::vector<size_t> &out,
	const std::string &needle) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < inputs.size(); i++) {
		out[i] = inputs[i]->text.find(needle);
	}

	return bench_elapsed(start);
}

static uint64_t bench_cspn(const std::vector<const sample_t *> &inputs, std::vector<size_t> &out) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < inputs.size(); i++) {
		out[i] = inputs[i]->text.find_first_of(inputs[i]->other);
	}

	return bench_elapsed(start);
}

static uint64_t bench_concat(const std::vector<const sample_t *> &inputs, std::vector<std::string> &out,
	const std::string &end) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < inputs.size(); i++) {
		out[i] = inputs[i]->fields[0] + end;
	}

	return bench_elapsed(start);
}

static uint64_t bench_split(const std::vector<const sample_t *> &inputs,
	std::vector<std::vector<std::string>> &out) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < inputs.size(); i++) {
		out[i] = std::views::split(inputs[i]->text, '|') | std::ranges::to<std::vector<std::string>>();
	}

	return bench_elapsed(start);
}

static uint64_t bench_join(const std::vector<const sample_t *> &inputs, std::vector<std::string> &out,
	const std::string &sep) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < inputs.size(); i++) {
		out[i].assign_range(std::views::join_with(inputs[i]->fields, sep));
	}

	return bench_elapsed(start);
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool compare = op == "compare";
	const bool find_byte = op == "find_byte";
	const bool find_substring = op == "find_substring";
	const bool cspn = op == "cspn";
	const bool concat = op == "concat";
	const bool split = op == "split";

	static const std::string sep = "|", end = "|bc|de", needle = "|bc";
	static const std::string middle = "bc", last = "de";

	static constexpr reject_t rejects[] = {
		{ "|", 0U },
		{ "cb", 1U },
		{ "xyzc", 2U },
		{ "de012345", 4U },
		{ "0123456789ABCDEe", 5U },
		{ "0123456789ABCDEFGHIJKLMNOPQRSTU|", 0U },
		{ "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZfghijklmnopqrstuvwxyz:;,.?@c", 2U }
	};

	const size_t sample_count = cspn
		? capacity * std::size(rejects)
		: capacity;

	std::vector<sample_t> samples(sample_count);
	std::vector<const sample_t *> inputs(count);

	std::vector<uint8_t> less;
	std::vector<size_t> indices;
	std::vector<std::vector<std::string>> rows;
	std::vector<std::string> texts;

	// # THREE FIELDS WITH A VARIABLE-LENGTH PREFIX #

	for (size_t i = 0U; i < sample_count; i++) {
		samples[i].fields[0].assign(i % capacity + 1U, 'a');
		samples[i].fields[1] = middle;
		samples[i].fields[2] = last;

		samples[i].text = samples[i].fields[0] + end;

		// # ROTATING REJECT SETS OR A LAST-BYTE MISMATCH #

		if (cspn) {
			samples[i].other = rejects[i % std::size(rejects)].bytes;
		} else {
			samples[i].other = samples[i].text;
			samples[i].other.back() = 'f';
		}
	}

	for (size_t i = 0U; i < count; i++) {
		inputs[i] = &samples[i % sample_count];
	}

	// # ONE RESULT PER INPUT IN THE TIMED BATCH #

	if (compare) {
		less.resize(count);
		bench_zero(less.data(), count * sizeof(*less.data()));

		*elapsed += bench_compare(inputs, less);
	} else if (find_byte || find_substring || cspn) {
		indices.resize(count);
		bench_zero(indices.data(), count * sizeof(*indices.data()));

		if (find_byte) {
			*elapsed += bench_find_byte(inputs, indices);
		} else if (find_substring) {
			*elapsed += bench_find_substring(inputs, indices, needle);
		} else {
			*elapsed += bench_cspn(inputs, indices);
		}
	} else if (split) {
		rows.resize(count);

		*elapsed += bench_split(inputs, rows);
	} else if (concat || op == "join") {
		texts.resize(count);

		*elapsed += concat
			? bench_concat(inputs, texts, end)
			: bench_join(inputs, texts, sep);
	} else {
		return false;
	}

	// # COMPARISON ORDER, MATCH OFFSETS AND FIELD CONTENTS #

	for (size_t i = 0U; i < count; i++) {
		if (compare) {
			if (!less[i]) {
				return false;
			}
		} else if (cspn) {
			if (indices[i] != i % capacity + 1U + rejects[i % std::size(rejects)].offset) {
				return false;
			}
		} else if (find_byte || find_substring) {
			if (indices[i] != i % capacity + 1U) {
				return false;
			}
		} else if (split) {
			if (rows[i].size() != BENCH_FIELDS) {
				return false;
			}

			for (size_t j = 0U; j < BENCH_FIELDS; j++) {
				if (rows[i][j] != inputs[i]->fields[j]) {
					return false;
				}
			}
		} else if (texts[i] != inputs[i]->text) {
			return false;
		}

		*checksum += 1U;
	}

	return true;
}
