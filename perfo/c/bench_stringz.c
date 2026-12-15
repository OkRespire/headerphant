#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "stringz.h"

enum { BENCH_FIELDS = 3U };

typedef struct {
	string_t text, other;
	string_t fields[BENCH_FIELDS];
} sample_t;

typedef struct {
	string_t *fields;
	size_t len;
} row_t;

typedef struct {
	const char *bytes;
	size_t offset;
} reject_t;

static bool bench_compare(sample_t *const *const inputs, bool *const out, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		out[i] = string_cmp(&inputs[i]->text, &inputs[i]->other) < 0;
		if (inputs[i]->text.err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_find_byte(sample_t *const *const inputs, size_t *const out, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		out[i] = string_chr(&inputs[i]->text, '|', 0U);
		if (inputs[i]->text.err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_find_substring(sample_t *const *const inputs, size_t *const out, const size_t count,
	const string_t *const needle, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		out[i] = string_string(&inputs[i]->text, needle, 0U);
		if (inputs[i]->text.err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_cspn(sample_t *const *const inputs, size_t *const out, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		out[i] = string_cspn(&inputs[i]->text, &inputs[i]->other);
		if (inputs[i]->text.err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_concat(sample_t *const *const inputs, string_t *const out, const size_t count,
	const string_t *const end, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		string_pcat(&out[i], &inputs[i]->fields[0], end);
		if (out[i].err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_split(sample_t *const *const inputs, row_t *const out, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		out[i].fields = string_ctoken(&inputs[i]->text, '|', 0U, &out[i].len);
		if (inputs[i]->text.err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_join(sample_t *const *const inputs, string_t *const out, const size_t count,
	const string_t *const sep, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		string_pjoin(&out[i], inputs[i]->fields, BENCH_FIELDS, sep);
		if (out[i].err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false, ok;

	const bool compare = strcmp(op, "compare") == 0;
	const bool find_byte = strcmp(op, "find_byte") == 0;
	const bool find_substring = strcmp(op, "find_substring") == 0;
	const bool cspn = strcmp(op, "cspn") == 0;
	const bool concat = strcmp(op, "concat") == 0;
	const bool split = strcmp(op, "split") == 0;

	static const char suffix[] = "|bc|de";

	static const reject_t rejects[] = {
		{ .bytes = "|", .offset = 0U },
		{ .bytes = "cb", .offset = 1U },
		{ .bytes = "xyzc", .offset = 2U },
		{ .bytes = "de012345", .offset = 4U },
		{ .bytes = "0123456789ABCDEe", .offset = 5U },
		{ .bytes = "0123456789ABCDEFGHIJKLMNOPQRSTU|", .offset = 0U },
		{ .bytes = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZfghijklmnopqrstuvwxyz:;,.?@c", .offset = 2U }
	};
	const size_t reject_count = sizeof(rejects) / sizeof(rejects[0]);

	const size_t sample_count = cspn
		? capacity * reject_count
		: capacity;

	char text[capacity + sizeof(suffix)];
	size_t len;

	string_t *const sep = string_init("|");
	string_t *const end = string_init(suffix);
	string_t *const needle = string_init("|bc");

	sample_t *const samples = (sample_t *)calloc(sample_count, sizeof(*samples));
	sample_t **const inputs = (sample_t **)calloc(count, sizeof(*inputs));

	bool *less = NULL;
	size_t *indices = NULL;
	row_t *rows = NULL;
	string_t *texts = NULL;

	if (sep == NULL || end == NULL || needle == NULL || samples == NULL || inputs == NULL) {
		goto STRING_BENCH_TEARDOWN;
	}

	if (sep->err != STRING_ERR_OK || end->err != STRING_ERR_OK || needle->err != STRING_ERR_OK) {
		goto STRING_BENCH_TEARDOWN;
	}

	// # THREE FIELDS WITH A VARIABLE-LENGTH PREFIX #

	for (size_t i = 0U; i < sample_count; i++) {
		len = i % capacity + 1U;
		memset(text, 'a', len);
		text[len] = '\0';

		string_pinit(&samples[i].fields[0], text);
		string_pinit(&samples[i].fields[1], "bc");
		string_pinit(&samples[i].fields[2], "de");

		for (size_t j = 0U; j < BENCH_FIELDS; j++) {
			if (samples[i].fields[j].err != STRING_ERR_OK) {
				goto STRING_BENCH_TEARDOWN;
			}
		}

		memcpy(text + len, suffix, sizeof(suffix));
		string_pinit(&samples[i].text, text);

		// # ROTATING REJECT SETS OR A LAST-BYTE MISMATCH #

		if (cspn) {
			string_pinit(&samples[i].other, rejects[i % reject_count].bytes);
		} else {
			text[len + sizeof(suffix) - 2U] = 'f';
			string_pinit(&samples[i].other, text);
		}

		if (samples[i].text.err != STRING_ERR_OK || samples[i].other.err != STRING_ERR_OK) {
			goto STRING_BENCH_TEARDOWN;
		}
	}

	for (size_t i = 0U; i < count; i++) {
		inputs[i] = &samples[i % sample_count];
	}

	// # ONE RESULT PER INPUT IN THE TIMED BATCH #

	if (compare) {
		less = (bool *)calloc(count, sizeof(*less));
		if (less == NULL) {
			goto STRING_BENCH_TEARDOWN;
		}

		bench_zero(less, count * sizeof(*less));

		ok = bench_compare(inputs, less, count, elapsed);
	} else if (find_byte || find_substring || cspn) {
		indices = (size_t *)calloc(count, sizeof(*indices));
		if (indices == NULL) {
			goto STRING_BENCH_TEARDOWN;
		}

		bench_zero(indices, count * sizeof(*indices));

		if (find_byte) {
			ok = bench_find_byte(inputs, indices, count, elapsed);
		} else if (find_substring) {
			ok = bench_find_substring(inputs, indices, count, needle, elapsed);
		} else {
			ok = bench_cspn(inputs, indices, count, elapsed);
		}
	} else if (split) {
		rows = (row_t *)calloc(count, sizeof(*rows));
		if (rows == NULL) {
			goto STRING_BENCH_TEARDOWN;
		}

		bench_zero(rows, count * sizeof(*rows));

		ok = bench_split(inputs, rows, count, elapsed);
	} else if (concat || strcmp(op, "join") == 0) {
		texts = (string_t *)calloc(count, sizeof(*texts));
		if (texts == NULL) {
			goto STRING_BENCH_TEARDOWN;
		}

		bench_zero(texts, count * sizeof(*texts));

		ok = concat
			? bench_concat(inputs, texts, count, end, elapsed)
			: bench_join(inputs, texts, count, sep, elapsed);
	} else {
		goto STRING_BENCH_TEARDOWN;
	}

	if (!ok) {
		goto STRING_BENCH_TEARDOWN;
	}

	// # COMPARISON ORDER, MATCH OFFSETS AND FIELD CONTENTS #

	for (size_t i = 0U; i < count; i++) {
		if (compare) {
			if (!less[i]) {
				goto STRING_BENCH_TEARDOWN;
			}
		} else if (cspn) {
			if (indices[i] != i % capacity + 1U + rejects[i % reject_count].offset) {
				goto STRING_BENCH_TEARDOWN;
			}
		} else if (find_byte || find_substring) {
			if (indices[i] != i % capacity + 1U) {
				goto STRING_BENCH_TEARDOWN;
			}
		} else if (split) {
			if (rows[i].fields == NULL || rows[i].len != BENCH_FIELDS) {
				goto STRING_BENCH_TEARDOWN;
			}

			for (size_t j = 0U; j < BENCH_FIELDS; j++) {
				if (string_cmp(&rows[i].fields[j], &inputs[i]->fields[j]) != 0) {
					goto STRING_BENCH_TEARDOWN;
				}
			}
		} else if (string_cmp(&texts[i], &inputs[i]->text) != 0) {
			goto STRING_BENCH_TEARDOWN;
		}

		*checksum += 1U;
	}

	ret = true;

STRING_BENCH_TEARDOWN:
	if (rows != NULL) {
		for (size_t i = 0U; i < count; i++) {
			string_fields_destroy(rows[i].fields, rows[i].len, true);
		}

		free(rows);
	}

	string_fields_destroy(texts, count, true);
	free(indices);
	free(less);

	if (samples != NULL) {
		for (size_t i = 0U; i < sample_count; i++) {
			string_destroy(&samples[i].text, false);
			string_destroy(&samples[i].other, false);
			string_fields_destroy(samples[i].fields, BENCH_FIELDS, false);
		}
	}

	string_destroy(needle, true);
	string_destroy(end, true);
	string_destroy(sep, true);

	free(inputs);
	free(samples);
	return ret;
}
