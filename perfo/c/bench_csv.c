#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "bench.h"
#include "csv.h"

typedef struct {
	string_t *fields;
	size_t len;
} row_t;

static bool bench_parse(csv_t *const csv, row_t *const rows, const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		rows[i].fields = csv_read_row(csv, &rows[i].len);
		if (csv->err != CSV_ERR_OK || rows[i].fields == NULL) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_serialize(csv_t *const csv, const string_t *const fields, const size_t count,
	const size_t field_count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		csv_write_row(csv, fields, field_count);
		if (csv->err != CSV_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool validate(FILE *const file, const bool parse, const row_t *const rows, const char *const *const names,
	const size_t field_count, const size_t count, const size_t capacity, uint64_t *const checksum) {
	char buff[capacity + 1U];

	rewind(file);

	for (size_t i = 0U; i < count; i++) {
		if (parse) {
			if (rows[i].len != field_count) {
				return false;
			}

			for (size_t j = 0U; j < field_count; j++) {
				if (strcmp(string_cstr(&rows[i].fields[j]), names[j]) != 0) {
					return false;
				}
			}
		} else if (fgets(buff, (int)sizeof(buff), file) == NULL ||
				strcmp(buff, "alpha,beta,gamma,delta\n") != 0) {
			return false;
		}

		*checksum += 1U;
	}

	return parse || (fgetc(file) == EOF && feof(file));
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	const bool parse = strcmp(op, "parse") == 0;
	const char *const name = getenv(parse
		? "BENCH_FILE"
		: "BENCH_OUTPUT");

	static const char *const names[] = {"alpha", "beta", "gamma", "delta"};
	enum { BENCH_FIELDS = sizeof(names) / sizeof(*names) };

	string_t *path, *delim;
	csv_t *csv = NULL;

	row_t *rows = NULL;
	string_t *fields = NULL;

	if (name == NULL || (!parse && strcmp(op, "serialize") != 0)) {
		return false;
	}

	path = string_init(name);
	delim = string_init(",");
	if (path == NULL || delim == NULL || path->err != STRING_ERR_OK || delim->err != STRING_ERR_OK) {
		goto CSV_BENCH_TEARDOWN;
	}

	// # ROW STORAGE FOR PARSING OR FIXED FIELDS FOR WRITING #

	if (parse) {
		rows = (row_t *)calloc(count, sizeof(*rows));
		if (rows == NULL) {
			goto CSV_BENCH_TEARDOWN;
		}

		bench_zero(rows, count * sizeof(*rows));
	} else {
		fields = (string_t *)calloc(BENCH_FIELDS, sizeof(*fields));
		if (fields == NULL) {
			goto CSV_BENCH_TEARDOWN;
		}

		for (size_t i = 0U; i < BENCH_FIELDS; i++) {
			string_pinit(&fields[i], names[i]);
			if (fields[i].err != STRING_ERR_OK) {
				goto CSV_BENCH_TEARDOWN;
			}
		}
	}

	csv = csv_init(path, delim, NULL, parse
		? "r"
		: "w+");
	if (csv == NULL || csv->err != CSV_ERR_OK) {
		goto CSV_BENCH_TEARDOWN;
	}

	// # PARSE PRELOADED ROWS OR FLUSH EACH WRITTEN ROW #

	if (parse) {
		if (csv->csv_file.len != count || !bench_parse(csv, rows, count, elapsed)) {
			goto CSV_BENCH_TEARDOWN;
		}
	} else if (!bench_serialize(csv, fields, count, BENCH_FIELDS, elapsed)) {
		goto CSV_BENCH_TEARDOWN;
	}

	// # FIELD VALUES AND SERIALIZED ROW BOUNDARIES #

	if (ferror(csv->csv_file.fp)) {
		goto CSV_BENCH_TEARDOWN;
	}

	ret = validate(csv->csv_file.fp, parse, rows, names, BENCH_FIELDS, count, capacity, checksum);

CSV_BENCH_TEARDOWN:
	if (csv != NULL) {
		csv_destroy(csv, true);
	}

	string_destroy(delim, true);
	string_destroy(path, true);

	if (rows != NULL) {
		for (size_t i = 0U; i < count; i++) {
			string_fields_destroy(rows[i].fields, rows[i].len, true);
		}

		free(rows);
	}

	string_fields_destroy(fields, BENCH_FIELDS, true);
	return ret;
}
