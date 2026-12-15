/**
 * @file pool.h
 * @author you
 * @brief Fixed-size pool allocator exercise.
 *
 * If you've tackled arenas, this one should
 * come naturally to you also. With an arena
 * we handed out variable sized chunks. Well,
 * a memory pool is conceptually similar, except
 * we hand out fixed-size chunks. We can also free
 * chunks and re-use them later!
 *
 * You can't do this in an arena because there is
 * no bookkeeping; no way to know the individual
 * object allocation size, and the pointer just
 * increments. But with memory pools we add an
 * extra bit of bookkeeping called a 'free list'
 * to keep track of the chunks which have been
 * freed. Because everything is fixed-size,
 * this is rather easy and avoids
 * memory fragmentation.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef enum {
	POOL_ERR_OK,
	POOL_ERR_ALLOC,
	POOL_ERR_IVARG,
	POOL_ERR_INTERNAL,
	POOL_ERR_NOTFOUND
} pool_err_e;

/**
 * @brief Fixed number of slots that can be returned and reused individually.
 * @req
 * - `pool_err_e err`: Status of the last call, including `POOL_ERR_OK`.
 */
typedef struct pool_s pool_t;

/**
 * @brief Initialize a pool in caller-provided storage.
 * @param[out] pool Uninitialized or destroyed pool.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @post Reject zero sizes or overflow of n slots or n slot pointers with POOL_ERR_IVARG.
 * @post On allocation failure, release partial storage and set err to POOL_ERR_ALLOC.
 */
static inline void pool_pinit(pool_t *const pool, const size_t n, const size_t chunk);

/**
 * @brief Allocate and initialize a pool with all slots available.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @return Pool with status from pool_pinit, or NULL if the object cannot be allocated.
 */
static inline pool_t *pool_init(const size_t n, const size_t chunk);

/**
 * @brief Release all pool storage, including slots still in use.
 * @param[in,out] pool Initialized pool or NULL.
 * @param[in] free_self Free the pool object if true or reset it if false.
 */
static inline void pool_destroy(pool_t *const pool, const bool free_self);

/**
 * @brief Reserve one distinct writable slot without moving other slots.
 * @param[in,out] pool Initialized pool.
 * @return A slot of chunk bytes, or NULL with POOL_ERR_INTERNAL if exhausted.
 * @post For chunk equal to sizeof(T), each slot must meet the alignment of T
 * for types up to and including max_align_t.
 */
static inline void *pool_alloc(pool_t *const pool);

/**
 * @brief Validate a slot in constant time and release it without disturbing other live slots.
 * @param[in,out] pool Initialized pool.
 * @param[in] obj Start of a live slot returned by pool_alloc.
 * @post Foreign and interior pointers set POOL_ERR_NOTFOUND without making a slot available.
 */
static inline void pool_free(pool_t *const pool, void *const obj);
