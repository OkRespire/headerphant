#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bench.h"

enum { BENCH_FILE_BUFF = 4096U };

struct file_t {
	std::fstream stream;
	std::vector<std::string> lines;
};

static bool bench_read_all(std::fstream &file, std::vector<std::string> &lines, uint64_t *const elapsed) {
	std::string line;

	const uint64_t start = bench_start();

	lines.reserve(1U);

	while (std::getline(file, line)) {
		if (file.eof()) {
			return false;
		}

		line += '\n';
		lines.push_back(std::move(line));
	}

	if (!file.eof() || file.bad()) {
		return false;
	}

	file.clear();
	file.seekg(0);

	*elapsed += bench_elapsed(start);
	return file.good();
}

static bool bench_write(std::fstream &file, const std::string &line, const size_t count,
	uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < count; i++) {
		if (!(file << line)) {
			return false;
		}
	}

	if (!file.flush()) {
		return false;
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool bench_read_line(std::fstream &file, std::vector<std::string> &lines, uint64_t *const elapsed) {
	const uint64_t start = bench_start();

	for (size_t i = 0U; i < lines.size(); i++) {
		if (!std::getline(file, lines[i]) || file.eof()) {
			return false;
		}

		lines[i] += '\n';
	}

	*elapsed += bench_elapsed(start);
	return true;
}

static bool validate(std::fstream &file, const bool write, const std::string &text,
	const std::vector<std::string> &lines, const size_t count, uint64_t *const checksum) {
	std::string buff(text.size(), '\0');

	if (file.bad() || (!write && lines.size() != count)) {
		return false;
	}

	if (write) {
		file.seekg(0);
	}

	for (size_t i = 0U; i < count; i++) {
		if (write) {
			if (!file.read(buff.data(), buff.size()) || buff != text) {
				return false;
			}
		} else if (lines[i] != text) {
			return false;
		}

		*checksum += 1U;
	}

	return !write || (file.get() == std::char_traits<char>::eof() && file.eof());
}

bool bench_run(const char *const name, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum) {
	const std::string_view op(name);
	const bool write = op == "write";
	const bool read_all = op == "read_all";

	const char *const path = std::getenv(write
		? "BENCH_OUTPUT"
		: "BENCH_FILE");
	const auto text = std::make_unique<std::string>("alpha,beta,gamma,delta\n");

	if (!path || capacity != text->size() || (!write && !read_all && op != "read_line")) {
		return false;
	}

	// # FIXED-SIZE STREAM BUFFER #

	const auto buff = std::make_unique<char[]>(BENCH_FILE_BUFF);
	const auto file = std::make_unique<file_t>();

	bench_zero(buff.get(), BENCH_FILE_BUFF);
	file->stream.rdbuf()->pubsetbuf(buff.get(), BENCH_FILE_BUFF);

	file->stream.open(path, write
		? std::ios::in | std::ios::out | std::ios::trunc
		: std::ios::in);
	if (!file->stream) {
		return false;
	}

	// # BULK READ, BUFFERED WRITE OR LINE-BY-LINE READ #

	if (read_all) {
		if (!bench_read_all(file->stream, file->lines, elapsed)) {
			return false;
		}
	} else if (write) {
		if (!bench_write(file->stream, *text, count, elapsed)) {
			return false;
		}
	} else {
		file->lines.resize(count);

		if (!bench_read_line(file->stream, file->lines, elapsed)) {
			return false;
		}
	}

	// # EXACT LINE COUNT AND TRAILING NEWLINES #

	return validate(file->stream, write, *text, file->lines, count, checksum);
}
