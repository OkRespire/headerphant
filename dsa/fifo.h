/**
 * @file fifo.h
 * @author you
 * @brief FIFO exercise.
 *
 * FIFO stands for First In, First Out
 * which is exactly how this 'queue-esque'
 * data structure behaves. There are 2
 * main operations, push and pop. To push
 * means to put something on the queue, to
 * pop means to remove it.
 *
 * It follows then that the order in which
 * elements are pushed, is the order in which
 * they are popped :)
 *
 * As a hint, consider using a circular array
 * technique with this where your marker(s) can
 * wrap around with modulo.
 *
 */

#pragma once

#include <stddef.h>
#include <stdbool.h>

typedef enum {
	FIFO_ERR_OK,
	FIFO_ERR_ALLOC,
	FIFO_ERR_IVARG,
	FIFO_ERR_EMPTY
} fifo_err_e;

/**
 * @brief Queue of fixed-size elements.
 * @req
 * - `fifo_err_e err`: Status of the last call, including `FIFO_ERR_OK`.
 * - `size_t n`: Capacity in elements.
 * - `size_t len`: Number of unread elements.
 */
typedef struct fifo_s fifo_t;

/**
 * @brief Initialize an empty queue in caller-provided storage.
 * @param[out] fifo Uninitialized or destroyed queue.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity.
 * @post err is FIFO_ERR_IVARG for zero sizes or size overflow.
 * @post err is FIFO_ERR_ALLOC on allocation failure.
 */
static inline void fifo_pinit(fifo_t *const fifo, const size_t elem_s, const size_t n);

/**
 * @brief Allocate and initialize an empty queue.
 * @param[in] elem_s Positive element size in bytes.
 * @param[in] n Positive initial capacity.
 * @return Queue with status from fifo_pinit, or NULL if the queue object cannot be allocated.
 */
static inline fifo_t *fifo_init(const size_t elem_s, const size_t n);

/**
 * @brief Free queue storage. Stored pointers remain caller-owned.
 * @param[in,out] fifo Initialized queue or NULL.
 * @param[in] free_self Free the queue object if true or reset it if false.
 */
static inline void fifo_destroy(fifo_t *const fifo, const bool free_self);

/**
 * @brief Double capacity while preserving len and FIFO order across wraparound.
 * @param[in,out] fifo Initialized queue.
 * @post On size overflow or allocation failure, set FIFO_ERR_ALLOC and keep the original queue usable.
 */
static inline void fifo_realloc(fifo_t *const fifo);

/**
 * @brief Append a copy and increment len. Reuse freed slots or grow when full.
 * @param[in,out] fifo Initialized queue.
 * @param[in] elem Source of elem_s bytes.
 * @pre If the queue is full, elem must point outside its storage.
 * @post If growth fails, set FIFO_ERR_ALLOC and preserve the unread elements and len.
 *
 * HINT: in a FIFO queue, the head can lead the tail, or the tail can lead the head
 * due to the wrap-around behaviour. You gotta consider both of these when
 * reallocating :)
 */
static inline void fifo_push(fifo_t *const fifo, const void *const elem);

/**
 * @brief Copy out the oldest element and decrement len.
 * @param[in,out] fifo Initialized queue.
 * @param[out] container Destination for elem_s bytes.
 * @post If empty, set err to FIFO_ERR_EMPTY and leave the destination untouched.
 * @post Popping the last element retains capacity for subsequent pushes.
 */
static inline void fifo_pop(fifo_t *const fifo, void *const container);
