#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "bench.h"
#include "filez.h"

enum { BENCH_FILE_BUFF = 4096U };

static bool bench_read_all(filez_t *const file, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	filez_rls(file);
	if (file->err != FILE_ERR_OK) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_write(filez_t *const file, string_t *const line, const size_t count, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		filez_write(file, line, false);
		if (file->err != FILE_ERR_OK) {
			return false;
		}
	}

	if (fflush(file->fp) == EOF) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_read_line(filez_t *const file, string_t *const lines, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		filez_prl(file, &lines[i]);
		if (file->err != FILE_ERR_OK || lines[i].err != STRING_ERR_OK) {
			return false;
		}
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool validate(const filez_t *const file, const bool write, const char *const text,
	const size_t count, uint64_t *const checksum) {
	char buff[strlen(text) + 1U];

	if (ferror(file->fp) || (!write && file->len != count)) {
		return false;
	}

	if (write) {
		rewind(file->fp);
	}

	for (size_t i = 0U; i < count; i++) {
		if (write) {
			if (fgets(buff, (int)sizeof(buff), file->fp) == NULL || strcmp(buff, text) != 0) {
				return false;
			}
		} else if (file->lines[i].err != STRING_ERR_OK || strcmp(string_cstr(&file->lines[i]), text) != 0) {
			return false;
		}

		*checksum += 1U;
	}

	return !write || (fgetc(file->fp) == EOF && feof(file->fp));
}

bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	bool ret = false;

	const bool write = strcmp(op, "write") == 0;
	const bool read_all = strcmp(op, "read_all") == 0;

	const char *const path = getenv(write
		? "BENCH_OUTPUT"
		: "BENCH_FILE");
	static const char text[] = "alpha,beta,gamma,delta\n";

	filez_t *file = NULL;
	string_t *line = NULL;
	char *buff = NULL;

	if (path == NULL || capacity != sizeof(text) - 1U || (!write && !read_all && strcmp(op, "read_line") != 0)) {
		return false;
	}

	if (write) {
		line = string_init(text);
		if (line == NULL || line->err != STRING_ERR_OK) {
			goto FILE_BENCH_TEARDOWN;
		}
	}

	file = filez_init(path, write
		? "w+"
		: "r");
	if (file == NULL || file->err != FILE_ERR_OK) {
		goto FILE_BENCH_TEARDOWN;
	}

	// # FIXED-SIZE STREAM BUFFER #

	buff = (char *)malloc(BENCH_FILE_BUFF);
	if (buff == NULL || setvbuf(file->fp, buff, _IOFBF, BENCH_FILE_BUFF) != 0) {
		goto FILE_BENCH_TEARDOWN;
	}

	bench_zero(buff, BENCH_FILE_BUFF);

	// # BULK READ, BUFFERED WRITE OR LINE-BY-LINE READ #

	if (read_all) {
		if (!bench_read_all(file, elapsed)) {
			goto FILE_BENCH_TEARDOWN;
		}
	} else if (write) {
		if (!bench_write(file, line, count, elapsed)) {
			goto FILE_BENCH_TEARDOWN;
		}
	} else {
		file->lines = (string_t *)calloc(count, sizeof(*file->lines));
		if (file->lines == NULL) {
			goto FILE_BENCH_TEARDOWN;
		}

		file->len = count;
		bench_zero(file->lines, count * sizeof(*file->lines));

		if (!bench_read_line(file, file->lines, count, elapsed)) {
			goto FILE_BENCH_TEARDOWN;
		}
	}

	// # EXACT LINE COUNT AND TRAILING NEWLINES #

	ret = validate(file, write, text, count, checksum);

FILE_BENCH_TEARDOWN:
	filez_destroy(file, true);
	free(buff);
	string_destroy(line, true);
	return ret;
}
