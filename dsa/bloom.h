/**
 * @file bloom.h
 * @author you
 * @brief Bloom filter exercise.
 *
 * 'Bloom' is a pretty cool name, don't you
 * think? I'm sure Burton Bloom thought so
 * too. Bloom filters are a probabilistic
 * data structure similar to hashmaps, except
 * instead of ensuring that a hash is either
 * present or not present, there is a chance
 * for false-positives. There is never a chance
 * of a false-negative.
 *
 * Why would you ever want this? Well, consider
 * how much memory a bloom filter (which works on bits)
 * stores vs. a hashmap and you can see why services
 * at massive scale would use them for things like
 * username duplication detection.
 *
 * There are some funky maths techniques here
 * which are a little weird, so I'll link you
 * a resource I found useful while doing it
 * myself:
 *
 * - https://www.calabro.io/ohbf
 * - https://github.com/Claudenw/BloomFilters/wiki/Bloom-Filters----An-overview
 * - https://stackoverflow.com/questions/48727174/bloom-filters-and-its-multiple-hash-functions
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
	BLOOM_ERR_OK,
	BLOOM_ERR_ALLOC,
} bloom_err_e;

/**
 * @brief Fixed-size bitset for approximate membership tests.
 * @req
 * - `bloom_err_e err`: Status of the last call, including `BLOOM_ERR_OK`.
 * - `size_t n`: Size of the bitset in bytes.
 * - `size_t nbit`: Number of bits in the bitset.
 * - `size_t nhash`: Number of probes per key.
 * - `size_t len`: Number of insertions, including duplicates.
 * - `uint8_t *backer`: Bitset storage.
 */
typedef struct bloom_s bloom_t;

/**
 * @brief Hash a byte sequence with 64-bit FNV-1a.
 * @param[in] buff Source bytes, possibly containing nulls.
 * @param[in] size Number of bytes to hash.
 * @return Hash of the supplied bytes, or the offset basis for an empty key.
 */
static inline uint64_t fnv(const void *const buff, const size_t size);

/**
 * @brief Initialize a filter with all bits clear and len set to zero.
 * @param[out] blo Uninitialized or destroyed filter.
 * @param[in] n Positive bitset size in bytes.
 * @param[in] nhash Positive number of probes per key.
 * @post err is BLOOM_ERR_ALLOC if bitset allocation fails.
 */
static inline void bloom_pinit(bloom_t *const blo, const size_t n, const size_t nhash);

/**
 * @brief Allocate and initialize an empty filter.
 * @param[in] n Positive bitset size in bytes.
 * @param[in] nhash Positive number of probes per key.
 * @return Filter with status from bloom_pinit, or NULL if the object cannot be allocated.
 */
static inline bloom_t *bloom_init(const size_t n, const size_t nhash);

/**
 * @brief Release the bitset.
 * @param[in,out] blo Initialized filter or NULL.
 * @param[in] free_self Free the filter object if true or reset it if false.
 */
static inline void bloom_destroy(bloom_t *const blo, const bool free_self);

/**
 * @brief Wrap a probe modulo nbit and locate it in the bitset.
 * @param[in] blo Filter with a nonzero bit count.
 * @param[in] hash Probe value.
 * @param[out] bit Mask within the byte, starting at the least significant bit.
 * @param[out] byte Zero-based byte index.
 */
static inline void bloom_calc_pos(bloom_t *const blo, const uint64_t hash, size_t *const bit, size_t *const byte);

/**
 * @brief Read one bit without changing the filter.
 * @param[in] blo Initialized filter.
 * @param[in] bit Zero-based bit index below nbit.
 * @return True if the bit is set.
 */
static inline bool bloom_get_bit(bloom_t *const blo, const uint64_t bit);

/**
 * @brief Set all probe bits without clearing earlier bits. Increment len once per call.
 * @param[in,out] blo Initialized filter.
 * @param[in] data Key bytes. The filter does not retain the pointer.
 * @param[in] data_s Key size in bytes, possibly zero.
 * @note Split the 64-bit FNV-1a hash into high and low 32-bit halves. Probe zero
 * is high. For i >= 1, probe i is the previous probe plus `i * (low | 1)`.
 */
static inline void bloom_set(bloom_t *const blo, void *const data, const size_t data_s);

/**
 * @brief Check the same probes as bloom_set without changing the bitset or len.
 * @param[in] blo Initialized filter.
 * @param[in] data Key bytes.
 * @param[in] data_s Key size in bytes, possibly zero.
 * @return False if any probe bit is clear. True means the key may be present.
 */
static inline bool bloom_get(bloom_t *const blo, void *const data, const size_t data_s);
