/**
 * @file linkedlist.h
 * @author you
 * @brief Linked-list exercise.
 *
 * One of hip-hop's most classic and iconic
 * beats, the linked list is the foundation
 * of any data structures and algorithms class.
 *
 * There are many linked list examples online,
 * but it is rare to find one capable of taking
 * in generic data, so this is what you're going
 * to solve today. You have to remember - all data
 * is just bytes, and we can treat it as such.
 *
 */

#pragma once

#include <stddef.h>
#include <stdbool.h>

typedef enum {
	LL_ERR_OK,
	LL_ERR_ALLOC,
	LL_ERR_IVARG,
	LL_ERR_NOSPC,
	LL_ERR_EMPTY,
	LL_ERR_ITRNL,
	LL_ERR_NOFND,
} linkedlist_err_e;

/**
 * @brief Linked list of key/value entries.
 * @req
 * - `linkedlist_err_e err`: Status of the last call, including `LL_ERR_OK`.
 * - `size_t n`: Capacity in entries.
 * - `size_t len`: Number of stored entries.
 */
typedef struct linkedlist_s linkedlist_t;

/**
 * @brief Initialize an empty list in caller-provided storage.
 * @param[out] ll Uninitialized or destroyed list.
 * @param[in] n Positive initial capacity in entries.
 * @post err is LL_ERR_IVARG for zero capacity or LL_ERR_ALLOC on allocation failure.
 */
static inline void linkedlist_pinit(linkedlist_t *const ll, const size_t n);

/**
 * @brief Allocate and initialize an empty list.
 * @param[in] n Positive initial capacity in entries.
 * @return List with status from linkedlist_pinit, or NULL if the list object cannot be allocated.
 */
static inline linkedlist_t *linkedlist_init(const size_t n);

/**
 * @brief Free list storage. Keys and values remain caller-owned.
 * @param[in,out] ll Initialized list or NULL.
 * @param[in] free_self Free the list object if true or reset it if false.
 */
static inline void linkedlist_destroy(linkedlist_t *const ll, const bool free_self);

/**
 * @brief Find the first entry matching both key size and bytes.
 * @param[in,out] ll Initialized list.
 * @param[in] key Search key.
 * @param[in] key_s Key size in bytes.
 * @return Matching value pointer, or NULL if absent.
 * @post err is LL_ERR_NOFND if the key is absent, including on an empty list.
 */
static inline void *linkedlist_search(linkedlist_t *const ll, const void *const key, const size_t key_s);

/**
 * @brief Remove the first match by key size and bytes. Decrement len without reducing capacity.
 * @param[in,out] ll Initialized list.
 * @param[in] key Search key.
 * @param[in] key_s Key size in bytes.
 * @post err is LL_ERR_EMPTY for an empty list or LL_ERR_NOFND for an absent key.
 * @post Removing the head, tail or last entry leaves the list ready for insertion.
 */
static inline void linkedlist_remove(linkedlist_t *const ll, const void *const key, const size_t key_s);

/**
 * @brief Double capacity while preserving length, order and the original key and value pointers.
 * @param[in,out] ll Initialized list.
 * @post err is LL_ERR_NOSPC on size overflow or LL_ERR_ALLOC on allocation failure.
 */
static inline void linkedlist_realloc(linkedlist_t *const ll);

/**
 * @brief Append an entry and increment len. Reuse freed slots or grow when full.
 * @param[in,out] ll Initialized list.
 * @param[in] key Caller-owned key.
 * @param[in] key_s Key size in bytes.
 * @param[in] data Caller-owned value.
 * @param[in] data_s Value size in bytes.
 * @pre Keep key and data valid while stored.
 * @post err records growth failure.
 */
static inline void linkedlist_insert(linkedlist_t *const ll, void *const key,
	const size_t key_s, void *const data, const size_t data_s);
