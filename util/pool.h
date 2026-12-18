/**
 * @file pool.h
 * @author Respire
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

#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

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
typedef struct pool_s {
  pool_err_e err;
  size_t n;
  size_t chunk_size;
  size_t stride;
  size_t next_chunk;

  bool *chunks_used;
  unsigned char *free_list;

} pool_t;

/**
 * @brief Initialize a pool in caller-provided storage.
 * @param[out] pool Uninitialized or destroyed pool.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @post Reject zero sizes or overflow of n slots or n slot pointers with
 * POOL_ERR_IVARG.
 * @post On allocation failure, release partial storage and set err to
 * POOL_ERR_ALLOC.
 */
static inline void pool_pinit(pool_t *const pool, const size_t n,
                              const size_t chunk) {
  if ((n == 0 || chunk == 0) || n > SIZE_MAX / chunk) {
    pool->err = POOL_ERR_IVARG;
    return;
  }
  pool->n = n;

  pool->chunk_size = chunk;
  pool->next_chunk = 0;

  size_t alignment = alignof(max_align_t);

  if (pool->chunk_size > SIZE_MAX - (alignment - 1)) {
    pool->err = POOL_ERR_IVARG;
    return;
  }

  pool->stride = ((pool->chunk_size + alignment - 1) / alignment) * alignment;

  if (pool->stride > SIZE_MAX / pool->n) {
    pool->err = POOL_ERR_IVARG;
    return;
  }
  pool->chunks_used = calloc(pool->n, sizeof(bool));
  if (pool->chunks_used == NULL) {
    pool->err = POOL_ERR_ALLOC;
    return;
  }
  pool->free_list = malloc(pool->stride * pool->n);

  if (pool->free_list == NULL) {
    free(pool->chunks_used);
    pool->chunks_used = NULL;
    pool->err = POOL_ERR_ALLOC;
    return;
  }
  pool->err = POOL_ERR_OK;
}

/**
 * @brief Allocate and initialize a pool with all slots available.
 * @param[in] n Positive number of slots.
 * @param[in] chunk Positive slot size in bytes.
 * @return Pool with status from pool_pinit, or NULL if the object cannot be
 * allocated.
 */
static inline pool_t *pool_init(const size_t n, const size_t chunk) {
  pool_t *pool = malloc(sizeof(pool_t));
  if (pool == NULL) {
    return NULL;
  }

  pool_pinit(pool, n, chunk);

  return pool;
}

/**
 * @brief Release all pool storage, including slots still in use.
 * @param[in,out] pool Initialized pool or NULL.
 * @param[in] free_self Free the pool object if true or reset it if false.
 */
static inline void pool_destroy(pool_t *const pool, const bool free_self) {
  if (pool == NULL) {
    return;
  }
  free(pool->free_list);
  free(pool->chunks_used);
  *pool = (pool_t){0};

  if (free_self) {
    free(pool);
  }
}

/**
 * @brief Reserve one distinct writable slot without moving other slots.
 * @param[in,out] pool Initialized pool.
 * @return A slot of chunk bytes, or NULL with POOL_ERR_INTERNAL if exhausted.
 * @post For chunk equal to sizeof(T), each slot must meet the alignment of T
 * for types up to and including max_align_t.
 */
static inline void *pool_alloc(pool_t *const pool) {
  size_t i = pool->next_chunk;
  for (; i < pool->n; i++) {
    if (!pool->chunks_used[i]) {
      break;
    }
  }
  if (i >= pool->n) {
    pool->err = POOL_ERR_INTERNAL;
    return NULL;
  }
  void *ret = pool->free_list + i * pool->stride;

  pool->chunks_used[i] = true;
  pool->err = POOL_ERR_OK;
  if (i < pool->next_chunk) {
    pool->next_chunk = i;
  }

  return ret;
}

/**
 * @brief Validate a slot in constant time and release it without disturbing
 * other live slots.
 * @param[in,out] pool Initialized pool.
 * @param[in] obj Start of a live slot returned by pool_alloc.
 * @post Foreign and interior pointers set POOL_ERR_NOTFOUND without making a
 * slot available.
 */
static inline void pool_free(pool_t *const pool, void *const obj) {
  long offset = (long)obj - (long)pool->free_list;
  size_t i = offset / pool->stride;

  if (i >= pool->n) {
    pool->err = POOL_ERR_NOTFOUND;
    return;
  }

  if (offset % pool->stride != 0) {
    pool->err = POOL_ERR_NOTFOUND;
    return;
  } else {
    // if it is the start
    if (!pool->chunks_used[i]) {
      pool->err = POOL_ERR_NOTFOUND;
      return;
    }
  }

  pool->chunks_used[i] = false;
  pool->err = POOL_ERR_OK;
}
