#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <stdio.h>

#include <sys/resource.h>

#include "bench.h"

static struct rusage m_before;
static long m_minor, m_major;
static size_t m_batches;

// Keep first writes outside timing even when the caller used calloc.
void bench_zero(void *const buff, const size_t size) {
	memset(buff, 0, size);
}

static uint64_t bench_now(void) {
	const uint64_t ns_per_second = 1000000000U;
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * ns_per_second + (uint64_t)now.tv_nsec;
}

uint64_t bench_start(void) {
	if (getrusage(RUSAGE_SELF, &m_before) != 0) {
		perror("BENCH: getrusage");
		exit(EXIT_FAILURE);
	}

	return bench_now();
}

uint64_t bench_elapsed(const uint64_t start) {
	const uint64_t elapsed = bench_now() - start;

	struct rusage after;

	if (getrusage(RUSAGE_SELF, &after) != 0) {
		perror("BENCH: getrusage");
		exit(EXIT_FAILURE);
	}

	m_minor += after.ru_minflt - m_before.ru_minflt;
	m_major += after.ru_majflt - m_before.ru_majflt;
	m_batches++;

	return elapsed;
}

static bool bench_sample(const char *const program, const char *const op, const size_t count,
	const size_t rounds, const size_t capacity, const bool batch) {
	uint64_t elapsed = 0U, checksum = 0U;

	uint64_t duration, result;

	if (count == 0U || rounds == 0U || capacity == 0U || (count & (count - 1U)) != 0U) {
		fprintf(stderr, "BENCH: invalid power-of-two count, rounds or capacity.\n");
		return false;
	}

	// # FRESH FIXTURES EACH ROUND WITH ONE TOTAL PER SAMPLE #

	m_minor = 0;
	m_major = 0;
	m_batches = 0U;

	for (size_t round = 0U; round < rounds; round++) {
		duration = 0U;
		result = 0U;

		if (!bench_run(op, count, capacity, &duration, &result)) {
			fprintf(stderr, "BENCH: %s %s operation or validation failed.\n", program, op);
			return false;
		}

		elapsed += duration;
		checksum += result;
	}

	printf("%" PRIu64 " %" PRIu64 " %zu", elapsed, checksum, sizeof(size_t));
	if (batch) {
		printf(" %zu %ld %ld", m_batches, m_minor, m_major);
	}
	putchar('\n');

	return fflush(stdout) == 0;
}

int main(const int argc, char *const *const argv) {
	enum { BENCH_ARGS = 4, BENCH_DECIMAL = 10, BENCH_LINE = 128, BENCH_OP = 32 };

	static char input[BUFSIZ], output[BUFSIZ];

	char line[BENCH_LINE], op[BENCH_OP], extra;
	size_t count, rounds, capacity;

	// # SINGLE SAMPLE FROM COMMAND-LINE ARGUMENTS #

	if (argc == BENCH_ARGS + 1) {
		count = (size_t)strtoull(argv[2], NULL, BENCH_DECIMAL);
		rounds = (size_t)strtoull(argv[3], NULL, BENCH_DECIMAL);
		capacity = (size_t)strtoull(argv[4], NULL, BENCH_DECIMAL);

		return bench_sample(argv[0], argv[1], count, rounds, capacity, false)
			? EXIT_SUCCESS
			: EXIT_FAILURE;
	}

	// # REUSE THE WORKER ACROSS BENCHMARK REQUESTS #

	if (argc != 2 || strcmp(argv[1], "--batch") != 0) {
		fprintf(stderr, "BENCH: expected operation count rounds capacity or --batch.\n");
		return EXIT_FAILURE;
	}

	// Keep the driver's I/O buffers off the heap used by the benchmarks.
	setbuf(stdin, input);
	setbuf(stdout, output);

	while (fgets(line, sizeof(line), stdin) != NULL) {
		if (sscanf(line, "%31s %zu %zu %zu %c", op, &count, &rounds, &capacity, &extra) != BENCH_ARGS) {
			fprintf(stderr, "BENCH: expected operation count rounds capacity.\n");
			return EXIT_FAILURE;
		}

		if (!bench_sample(argv[0], op, count, rounds, capacity, true)) {
			return EXIT_FAILURE;
		}
	}

	return ferror(stdin)
		? EXIT_FAILURE
		: EXIT_SUCCESS;
}
