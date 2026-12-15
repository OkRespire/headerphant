/**
 * @file vector.h
 * @author you
 * @brief Vector exercise.
 *
 * Committing crimes with both direction
 * and magnitude :P Vector is nothing more
 * than a dynamic resizeable array.
 *
 * The trick is to keep track of the capacity,
 * and increase it when you run out. Other than that,
 * it's not crazy. You have to make copies of the data
 * so make sure to allocate enough space!
 *
 */

#pragma once

#include <stddef.h>
#include <stdbool.h>

typedef enum {
	VECTOR_ERR_OK,
	VECTOR_ERR_ALLOC,
	VECTOR_ERR_IVARG,
	VECTOR_ERR_NOSPC,
	VECTOR_ERR_EMPTY,
} vector_err_e;

/**
 * @brief Resizable array of fixed-size elements.
 * @req
 * - `vector_err_e err`: Status of the last call, including `VECTOR_ERR_OK`.
 * - `size_t n`: Capacity in elements.
 * - `size_t len`: Number of stored elements.
 * - `size_t elem_s`: Element size in bytes.
 * - `size_t total_s`: Capacity in bytes (`n * elem_s`).
 */
typedef struct vector_s vector_t;

/**
 * @brief Replace one element without changing length or capacity.
 * @param[in,out] vec Initialized vector.
 * @param[in] i Zero-based index.
 * @param[in] elem Source of elem_s bytes.
 * @post If i >= len, set err to VECTOR_ERR_IVARG without replacing an element.
 */
static inline void vector_set(vector_t *const vec, const size_t i, const void *const elem);

/**
 * @brief Borrow an element until resize or destruction.
 * @param[in,out] vec Initialized vector.
 * @param[in] i Zero-based index.
 * @return Pointer to elem_s bytes, or NULL if i >= len.
 * @post err is VECTOR_ERR_IVARG if i >= len.
 */
static inline void *vector_get(vector_t *const vec, const size_t i);

/**
 * @brief Initialize an empty vector in caller-provided storage with total_s = n * elem_s.
 * @param[out] vec Uninitialized or destroyed vector.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity, including non-powers of two.
 * @post err is VECTOR_ERR_IVARG for zero sizes, VECTOR_ERR_NOSPC for size overflow
 * or VECTOR_ERR_ALLOC on allocation failure.
 */
static inline void vector_pinit(vector_t *const vec, const size_t elem_s, const size_t n);

/**
 * @brief Allocate and initialize an empty vector.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity, including non-powers of two.
 * @return Vector with status from vector_pinit, or NULL if the vector object cannot be allocated.
 */
static inline vector_t *vector_init(const size_t elem_s, const size_t n);

/**
 * @brief Free vector storage. Element sources remain caller-owned.
 * @param[in,out] vec Initialized vector or NULL.
 * @param[in] free_self Free the vector object if true or reset it if false.
 */
static inline void vector_destroy(vector_t *const vec, const bool free_self);

/**
 * @brief Append a copy and increment len. When full, double capacity up to the largest representable size.
 * @param[in,out] vec Initialized vector, possibly emptied by pops.
 * @param[in] elem Source of elem_s bytes.
 * @pre If the vector is full, elem must point outside its storage.
 * @post n >= len and total_s == n * elem_s on success.
 * @post If growth fails, preserve the elements and len. Set VECTOR_ERR_NOSPC if
 * another element would overflow the byte count or VECTOR_ERR_ALLOC if allocation fails.
 */
static inline void vector_push_back(vector_t *const vec, const void *const elem);

/**
 * @brief Remove the last element and decrement len.
 * @param[in,out] vec Initialized vector.
 * @post At or below one-quarter full, halve capacity once, keeping at least one slot.
 * @post total_s == n * elem_s on success. An emptied vector remains reusable.
 * @post err is VECTOR_ERR_EMPTY if empty or VECTOR_ERR_ALLOC if shrinking fails.
 * If shrinking fails, len still decreases by one.
 */
static inline void vector_pop_back(vector_t *const vec);
