#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BENCH_INDEX_MULTIPLIER 1664525U
#define BENCH_INDEX_INCREMENT 1013904223U

#ifdef __cplusplus
extern "C" {
#endif

uint64_t bench_start(void);
uint64_t bench_elapsed(const uint64_t start);
void bench_zero(void *const buff, const size_t size);
bool bench_run(const char *const op, const size_t count, const size_t capacity,
	uint64_t *const elapsed, uint64_t *const checksum);

#ifdef __cplusplus
}
#endif
