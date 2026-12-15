#undef NDEBUG
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <stdio.h>

#include "bloom.h"

typedef struct {
	uint64_t hash;
	size_t byte, mask;
} bit_case_t;

static bool bit_ops(void) {
	static const uint8_t bytes[] = {0x81U, 0x01U, 0x80U};
	static const bit_case_t cases[] = {
		{ .hash = 0U, .byte = 0U, .mask = 0x01U },
		{ .hash = 7U, .byte = 0U, .mask = 0x80U },
		{ .hash = 8U, .byte = 1U, .mask = 0x01U },
		{ .hash = 23U, .byte = 2U, .mask = 0x80U },
		{ .hash = 24U, .byte = 0U, .mask = 0x01U },
		{ .hash = 49U, .byte = 0U, .mask = 0x02U },
		{ .hash = UINT64_MAX, .byte = 1U, .mask = 0x80U }
	};

	bloom_t *const bloom = bloom_init(sizeof(bytes), 1U);
	size_t mask, byte;

	if (bloom == NULL || bloom->err != BLOOM_ERR_OK) {
		bloom_destroy(bloom, true);
		return false;
	}

	memcpy(bloom->backer, bytes, sizeof(bytes));

	// # BYTE BOUNDARIES AND HASH WRAPAROUND #

	printf("[HEADERPHANT] (bloom): Checking byte boundaries and wraparound...");

	for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); i++) {
		bloom_calc_pos(bloom, cases[i].hash, &mask, &byte);
		assert(byte == cases[i].byte);
		assert(mask == cases[i].mask);
	}

	// # READ SET AND UNSET BITS #

	for (uint64_t i = 0U; i < bloom->nbit; i++) {
		assert(bloom_get_bit(bloom, i) == (i == 0U || i == 7U || i == 8U || i == 23U));
	}

	printf("PASS\n");

	bloom_destroy(bloom, true);
	return true;
}

static bool string_bits(void) {
	enum { BLOOM_BITS = 64U, BLOOM_PROBES = 6U };
	static char hello[] = "hello", world[] = "world";

	// FNV-1a probes: upper 32 bits + {0, 1, 3, 6, 10, 15} * (lower 32 bits | 1), modulo 64.
	static const bool hello_bits[BLOOM_BITS] = {
		[6] = true, [8] = true, [17] = true, [39] = true, [43] = true, [52] = true
	};
	static const bool world_bits[BLOOM_BITS] = {
		[16] = true, [17] = true, [27] = true, [28] = true, [30] = true, [55] = true
	};

	bloom_t *const bloom = bloom_init(BLOOM_BITS / CHAR_BIT, BLOOM_PROBES);

	if (bloom == NULL || bloom->err != BLOOM_ERR_OK) {
		bloom_destroy(bloom, true);
		return false;
	}

	// # EXACT PROBE POSITIONS FOR HELLO #

	printf("[HEADERPHANT] (bloom): Checking exact bits for hello and world...");

	bloom_set(bloom, hello, sizeof(hello) - 1U);
	for (uint64_t i = 0U; i < BLOOM_BITS; i++) {
		assert(bloom_get_bit(bloom, i) == hello_bits[i]);
	}

	// # REINITIALIZE A USED FILTER IN PLACE #

	bloom_destroy(bloom, false);
	bloom_pinit(bloom, BLOOM_BITS / CHAR_BIT, BLOOM_PROBES);
	if (bloom->err != BLOOM_ERR_OK) {
		bloom_destroy(bloom, true);
		return false;
	}
	assert(bloom->n == BLOOM_BITS / CHAR_BIT && bloom->nbit == BLOOM_BITS);
	assert(bloom->nhash == BLOOM_PROBES && bloom->len == 0U);
	for (size_t i = 0U; i < bloom->n; i++) {
		assert(bloom->backer[i] == 0U);
	}

	// # EXACT PROBE POSITIONS FOR WORLD #

	bloom_set(bloom, world, sizeof(world) - 1U);
	for (uint64_t i = 0U; i < BLOOM_BITS; i++) {
		assert(bloom_get_bit(bloom, i) == world_bits[i]);
	}

	// # UNION OF BOTH PROBE SETS #

	bloom_set(bloom, hello, sizeof(hello) - 1U);
	for (uint64_t i = 0U; i < BLOOM_BITS; i++) {
		assert(bloom_get_bit(bloom, i) == (hello_bits[i] || world_bits[i]));
	}

	printf("PASS\n");

	bloom_destroy(bloom, true);
	return true;
}

static bool binary_ops(void) {
	enum { BLOOM_BYTES = 3U, BLOOM_PROBES = 3U };

	static uint8_t key[] = {0U, 0xffU, 0U};
	static uint8_t copy[] = {0U, 0xffU, 0U, 0x42U};
	static uint8_t collision[] = {0U, 0U, 0x2bU};

	bloom_t *const bloom = bloom_init(BLOOM_BYTES, 1U);

	if (bloom == NULL || bloom->err != BLOOM_ERR_OK) {
		bloom_destroy(bloom, true);
		return false;
	}

	// # ONE PROBE IS INSUFFICIENT FOR A THREE-PROBE LOOKUP #

	printf("[HEADERPHANT] (bloom): Checking that every probe is required...");

	bloom_set(bloom, key, sizeof(key));
	assert(bloom_get(bloom, key, sizeof(key)));

	bloom->nhash = BLOOM_PROBES;
	assert(!bloom_get(bloom, key, sizeof(key)));

	printf("PASS\n");

	// # EMBEDDED NULLS AND EXPLICIT KEY LENGTH #

	printf("[HEADERPHANT] (bloom): Checking embedded nulls and explicit key length...");

	bloom_set(bloom, key, sizeof(key));
	assert(bloom_get(bloom, copy, sizeof(key)));
	assert(!bloom_get(bloom, copy, sizeof(key) - 1U));

	copy[1] = 1U;
	assert(!bloom_get(bloom, copy, sizeof(key)));
	copy[1] = key[1];

	printf("PASS\n");

	// # BINARY KEY COLLISION IN A 24-BIT FILTER #

	printf("[HEADERPHANT] (bloom): Checking a known collision in a 24-bit filter...");

	assert(bloom_get(bloom, collision, sizeof(collision)));
	bloom_set(bloom, collision, sizeof(collision));

	for (uint64_t i = 0U; i < bloom->nbit; i++) {
		assert(bloom_get_bit(bloom, i) == (i == 0U || i == 3U || i == 9U));
	}

	assert(bloom_get(bloom, key, sizeof(key)));

	printf("PASS\n");

	bloom_destroy(bloom, true);
	return true;
}

static bool byte_ops(const size_t hashes) {
	bloom_t *const bloom = bloom_init(1U, hashes);
	uint8_t key, mask;

	if (bloom == NULL || bloom->err != BLOOM_ERR_OK) {
		bloom_destroy(bloom, true);
		return false;
	}

	for (unsigned int value = 0U; value <= UINT8_MAX; value++) {
		key = (uint8_t)value;
		bloom->backer[0] = 0U;
		bloom_set(bloom, &key, sizeof(key));

		mask = bloom->backer[0];
		assert(mask != 0U);
		if (hashes == 1U) {
			assert((mask & (mask - 1U)) == 0U);
		}

		// A lookup requires every bit that inserting this key would set.
		for (unsigned int state = 0U; state <= UINT8_MAX; state++) {
			bloom->backer[0] = (uint8_t)state;
			assert(bloom_get(bloom, &key, sizeof(key)) == ((state & mask) == mask));
			assert(bloom->backer[0] == state);

			bloom_set(bloom, &key, sizeof(key));
			assert(bloom->backer[0] == (state | mask));
			assert(bloom_get(bloom, &key, sizeof(key)));
		}
	}

	bloom_destroy(bloom, true);
	return true;
}

static bool long_keys(void) {
	enum { BLOOM_KEY_SIZE = 65536U, BLOOM_PRIME_BYTES = 257U, BLOOM_PROBES = 5U };
	static uint8_t key[BLOOM_KEY_SIZE] = {0U};

	bloom_t *const bloom = bloom_init(BLOOM_PRIME_BYTES, BLOOM_PROBES);

	if (bloom == NULL || bloom->err != BLOOM_ERR_OK) {
		bloom_destroy(bloom, true);
		return false;
	}

	printf("[HEADERPHANT] (bloom): Checking long binary keys with a shared prefix...");

	bloom_set(bloom, key, sizeof(key));

	key[sizeof(key) - 1U] = UINT8_MAX;
	assert(!bloom_get(bloom, key, sizeof(key)));

	bloom_set(bloom, key, sizeof(key));
	assert(bloom_get(bloom, key, sizeof(key)));

	key[sizeof(key) - 1U] = 0U;
	assert(bloom_get(bloom, key, sizeof(key)));

	printf("PASS\n");

	bloom_destroy(bloom, true);
	return true;
}

static void measure_rate(bloom_t *const bloom) {
	enum { BLOOM_QUERY_START = 1000000U, BLOOM_QUERIES = 1000000U };
	const double k = (double)bloom->nhash;
	const double ideal = pow(-expm1(-k * (double)bloom->len / (double)bloom->nbit), k);

	size_t hits = 0U;

	assert(bloom->len < BLOOM_QUERY_START);

	for (uint32_t key = BLOOM_QUERY_START; key < BLOOM_QUERY_START + BLOOM_QUERIES; key++) {
		if (bloom_get(bloom, &key, sizeof(key))) {
			hits++;
		}
	}

	printf("[HEADERPHANT] (bloom): %zu bits, %zu probes, %zu keys: "
		"%zu/%d false positives (%.6f%%, ideal %.6f%%)\n",
		bloom->nbit, bloom->nhash, bloom->len, hits, BLOOM_QUERIES,
		100.0 * (double)hits / (double)BLOOM_QUERIES, 100.0 * ideal);
}

static bool membership_ops(const size_t hashes) {
	bool ret = false;

	enum { BLOOM_BYTES = 1024U, BLOOM_INTS = 256U };

	static char strings[][sizeof("just a good time")] = {
		"",
		"hello",
		"my lad",
		"what's poppin",
		"fine evening",
		"just a good time"
	};
	enum { BLOOM_STRINGS = sizeof(strings) / sizeof(strings[0]) };
	static const size_t loads[] = {BLOOM_STRINGS + BLOOM_INTS, 512U, 1024U, 2048U};
	static uint8_t snapshot[BLOOM_BYTES];

	bloom_t *const bloom = bloom_init(BLOOM_BYTES, hashes);
	uint32_t next = 0U;

	// # EMPTY FILTER STATE AND MEMBERSHIP #

	printf("[HEADERPHANT] (bloom): Checking a new filter...");

	if (bloom == NULL || bloom->err != BLOOM_ERR_OK) {
		goto BLOOM_MEMBERSHIP_TEARDOWN;
	}

	assert(bloom->n == BLOOM_BYTES);
	assert(bloom->nbit == BLOOM_BYTES * CHAR_BIT);
	assert(bloom->nhash == hashes);
	assert(bloom->backer != NULL);
	assert(bloom->len == 0U);

	for (size_t i = 0U; i < bloom->n; i++) {
		assert(bloom->backer[i] == 0U);
	}

	for (size_t i = 0U; i < BLOOM_STRINGS; i++) {
		assert(!bloom_get(bloom, strings[i], strlen(strings[i])));
	}

	printf("PASS\n");

	// # STRING AND INTEGER MEMBERSHIP AT INCREASING LOADS #

	for (size_t i = 0U; i < BLOOM_STRINGS; i++) {
		assert(strlen(strings[i]) != sizeof(uint32_t));
		bloom_set(bloom, strings[i], strlen(strings[i]));
	}

	for (size_t load = 0U; load < sizeof(loads) / sizeof(loads[0]); load++) {
		for (; next < loads[load] - BLOOM_STRINGS; next++) {
			bloom_set(bloom, &next, sizeof(next));
		}

		assert(bloom->len == loads[load]);
		memcpy(snapshot, bloom->backer, sizeof(snapshot));

		for (size_t i = 0U; i < BLOOM_STRINGS; i++) {
			assert(bloom_get(bloom, strings[i], strlen(strings[i])));
		}

		for (uint32_t i = 0U; i < next; i++) {
			assert(bloom_get(bloom, &i, sizeof(i)));
		}

		measure_rate(bloom);
		assert(bloom->len == loads[load]);
		assert(memcmp(snapshot, bloom->backer, sizeof(snapshot)) == 0);
	}

	// # DUPLICATE INSERTIONS PRESERVE THE BITSET #

	printf("[HEADERPHANT] (bloom): Checking duplicate insertions preserve the bitset...");

	for (size_t i = 0U; i < BLOOM_STRINGS; i++) {
		bloom_set(bloom, strings[i], strlen(strings[i]));
	}

	assert(memcmp(snapshot, bloom->backer, sizeof(snapshot)) == 0);

	printf("PASS\n");

	ret = true;

BLOOM_MEMBERSHIP_TEARDOWN:
	bloom_destroy(bloom, true);
	return ret;
}

int main(void) {
	static const size_t byte_hashes[] = {1U, 2U, 3U, 8U, 9U, 23U};
	static const size_t hashes[] = {6U, 23U};

	bloom_destroy(NULL, false);
	bloom_destroy(NULL, true);

	// # FNV-1A REFERENCE HASHES #

	printf("[HEADERPHANT] (bloom): Checking FNV-1a reference hashes...");

	assert(fnv("", 0U) == UINT64_C(0xcbf29ce484222325));
	assert(fnv("hello", sizeof("hello") - 1U) == UINT64_C(0xa430d84680aabd0b));

	printf("PASS\n");

	if (!bit_ops() || !string_bits() || !binary_ops()) {
		fprintf(stderr, "MAIN: bloom bit test failed.\n");
		return EXIT_FAILURE;
	}

	// # EVERY ONE-BYTE KEY AND FILTER STATE #

	printf("[HEADERPHANT] (bloom): Checking every one-byte key and filter state...");

	for (size_t i = 0U; i < sizeof(byte_hashes) / sizeof(byte_hashes[0]); i++) {
		if (!byte_ops(byte_hashes[i])) {
			fprintf(stderr, "MAIN: bloom byte test failed.\n");
			return EXIT_FAILURE;
		}
	}

	printf("PASS\n");

	if (!long_keys()) {
		fprintf(stderr, "MAIN: bloom long key test failed.\n");
		return EXIT_FAILURE;
	}

	for (size_t i = 0U; i < sizeof(hashes) / sizeof(hashes[0]); i++) {
		if (!membership_ops(hashes[i])) {
			fprintf(stderr, "MAIN: bloom membership test failed.\n");
			return EXIT_FAILURE;
		}
	}

	return EXIT_SUCCESS;
}
