/**
 * @file stringz.h
 * @author you
 * @brief Dynamic string exercise.
 *
 * I'm gonna level with you my friend,
 * this one here is a doozy. Prepare to
 * write some of the most unsafe and buggy
 * code you've ever written. The off-by-ones,
 * SEGFAULTs, memory corruption is going to be
 * nuts. But the idea is, if you harden this
 * and guarantee its safety over time through
 * testing and improvement, it's a great battle-
 * tested building block for future projects.
 *
 * Good luck, and don't forget them NULL terminators!
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
	STRING_ERR_OK,
	STRING_ERR_ALLOC,
	STRING_ERR_IVARG,
	STRING_ERR_NOTFOUND,
} string_err_e;

/**
 * @brief Resizable string. Capacity includes space for the terminator, length excludes it.
 * @req
 * - `string_err_e err`: Status of the last call, including `STRING_ERR_OK`.
 */
typedef struct string_s string_t;

/**
 * @brief Borrow the null-terminated buffer until it is resized or freed.
 * @param[in,out] str String.
 * @return Pointer to the buffer.
 */
static inline char *string_cstr(string_t *const str);

/**
 * @brief Get the length in bytes, excluding the appended terminator.
 * @param[in,out] str String.
 * @return Byte count.
 */
static inline size_t string_len(string_t *const str);

/**
 * @brief Read one byte.
 * @param[in,out] str String.
 * @param[in] i Zero-based index.
 * @return Byte at i, including the terminator at length.
 * @post If i exceeds the length, return '\0' and set err to STRING_ERR_IVARG.
 */
static inline char string_get(string_t *const str, const size_t i);

/**
 * @brief Replace one byte. Ignore indices at or past the length.
 * @param[in,out] str String.
 * @param[in] c Replacement byte.
 * @param[in] i Zero-based index.
 * @post err is STRING_ERR_IVARG if i is at or past the length.
 */
static inline void string_set(string_t *const str, const char c, const size_t i);

/**
 * @brief Find the first matching byte at or after from, excluding the appended terminator.
 * @param[in,out] str String to search.
 * @param[in] c Byte to match.
 * @param[in] from Start index.
 * @return Zero-based index on success or zero on failure. Check err before using the index.
 * @post err is STRING_ERR_OK on a match or STRING_ERR_NOTFOUND if no byte matches.
 * @post err is STRING_ERR_IVARG if from exceeds the length.
 */
static inline size_t string_chr(string_t *const str, const char c, const size_t from);

/**
 * @brief Find the last matching byte at or after from, excluding the appended terminator.
 * @param[in,out] str String to search.
 * @param[in] c Byte to match.
 * @param[in] from Start index.
 * @return Zero-based index on success or zero on failure. Check err before using the index.
 * @post err is STRING_ERR_OK on a match or STRING_ERR_NOTFOUND if no byte matches.
 * @post err is STRING_ERR_IVARG if from exceeds the length.
 */
static inline size_t string_rchr(string_t *const str, const char c, const size_t from);

/**
 * @brief Find the first substring match at or after from.
 * @param[in,out] str String to search.
 * @param[in] sstr Substring to match.
 * @param[in] from Start index.
 * @return Zero-based index on success or zero on failure. Check err before using the index.
 * @post err is STRING_ERR_OK on a match or STRING_ERR_NOTFOUND if no substring matches.
 * @post err is STRING_ERR_IVARG if from exceeds the length or sstr is empty.
 */
static inline size_t string_string(string_t *const str, const string_t *const sstr, const size_t from);

/**
 * @brief Count leading bytes that do not occur in reject.
 * @param[in,out] str String to scan, including any embedded nulls.
 * @param[in] reject Set of bytes that end the span, possibly empty.
 * @return Prefix length, or the full string length if no byte matches.
 * @post str->err is STRING_ERR_OK.
 */
static inline size_t string_cspn(string_t *const str, const string_t *const reject);

/**
 * @brief Initialize a string in caller-provided storage by copying a null-terminated source.
 * @param[out] str Uninitialized or destroyed string.
 * @param[in] cstr Source string.
 * @post err is STRING_ERR_ALLOC if the buffer cannot be allocated.
 */
static inline void string_pinit(string_t *const str, const char *const cstr);

/**
 * @brief Create a string by copying a null-terminated source.
 * @param[in] cstr Source string.
 * @return String with status from string_pinit, or NULL if the object cannot be allocated.
 */
static inline string_t *string_init(const char *const cstr);

/**
 * @brief Make an independent copy of the text up to its first null.
 * @param[in,out] str Source string.
 * @return Caller-owned copy with status from string_init, or NULL if the object cannot be allocated.
 */
static inline string_t *string_dup(string_t *const str);

/**
 * @brief Copy len bytes, including embedded nulls, then append a terminator.
 * @param[in] mem Source bytes.
 * @param[in] len Byte count.
 * @return String with err set, or NULL if the object cannot be allocated.
 */
static inline string_t *string_from_mem(const uint8_t *const mem, const size_t len);

/**
 * @brief Free the string buffer.
 * @param[in,out] str String (including a zero-initialized or reset string) or NULL.
 * @param[in] free_self Free the object if true. Otherwise reset it for reuse or repeated destruction.
 */
static inline void string_destroy(string_t *const str, const bool free_self);

/**
 * @brief Release the buffers in a contiguous array of strings.
 * @param[in,out] fields Field array or NULL. Entries may be zero-initialized or already reset.
 * @param[in] len Number of fields.
 * @param[in] free_self True for split results and CSV rows, false for caller-provided storage.
 * @post If free_self is false, reset every field so the whole array can be destroyed again.
 */
static inline void string_fields_destroy(string_t *const fields, const size_t len, const bool free_self);

/**
 * @brief Destroy strings stored through an array of pointers.
 * @param[in,out] arr Array of string pointers or NULL.
 * @param[in] len Number of strings.
 * @param[in] free_members Free each string object and clear its slot if true.
 * @param[in] free_self Free the pointer array itself if true.
 */
static inline void string_array_destroy(string_t **const arr, const size_t len,
	const bool free_members, const bool free_self);

/**
 * @brief Replace the contents with a copy of a null-terminated source.
 * @param[in,out] str Destination string.
 * @param[in] cstr Source string, possibly a suffix of the destination.
 * @post On allocation failure, preserve the contents and set err to STRING_ERR_ALLOC.
 */
static inline void string_from_cstr(string_t *const str, const char *const cstr);

/**
 * @brief Copy the source up to its first null, replacing the destination.
 * @param[in,out] dest Destination string.
 * @param[in] src Source string, possibly the destination itself.
 * @post dest->err is STRING_ERR_ALLOC on allocation failure.
 */
static inline void string_cpy(string_t *const dest, const string_t *const src);

/**
 * @brief Compare all content bytes in unsigned order. A proper prefix sorts first.
 * @param[in,out] str1 Left string.
 * @param[in] str2 Right string.
 * @return Negative, zero or positive if str1 is less than, equal to or greater than str2.
 */
static inline int string_cmp(string_t *const str1, const string_t *const str2);

/**
 * @brief Initialize a concatenation in caller-provided storage.
 * @param[out] dest Uninitialized or destroyed string distinct from both inputs.
 * @param[in] str1 First string.
 * @param[in] str2 Second string.
 * @post Copy all bytes including embedded nulls. On failure set dest->err to STRING_ERR_ALLOC.
 */
static inline void string_pcat(string_t *const dest, const string_t *const str1, const string_t *const str2);

/**
 * @brief Concatenate two strings without changing their contents.
 * @param[in,out] str1 First string.
 * @param[in] str2 Second string.
 * @return String with err set, or NULL if the object cannot be allocated.
 * @post str1->err is STRING_ERR_ALLOC on allocation failure.
 */
static inline string_t *string_cat(string_t *const str1, const string_t *const str2);

/**
 * @brief Initialize a joined string in caller-provided storage.
 * @param[out] dest Uninitialized or destroyed string distinct from the inputs and separator.
 * @param[in] strs Contiguous array of strings, including any empty fields.
 * @param[in] n Number of strings. Zero produces an empty string.
 * @param[in] by Separator inserted between adjacent strings.
 * @post Copy all bytes including embedded nulls. On failure set dest->err to STRING_ERR_ALLOC.
 */
static inline void string_pjoin(string_t *const dest, const string_t *const strs, const size_t n,
	const string_t *const by);

/**
 * @brief Join strings in order with a separator between adjacent entries only.
 * @param[in] strs Contiguous array of caller-owned strings, including any empty fields.
 * @param[in] n Number of strings. Zero produces an empty string.
 * @param[in] by Separator string, possibly empty or several bytes long.
 * @return Caller-owned string, or NULL if the object cannot be allocated.
 * @post Copy all content bytes, including embedded nulls. On buffer allocation
 * failure the returned string has err set to STRING_ERR_ALLOC.
 */
static inline string_t *string_join(const string_t *const strs, const size_t n, const string_t *const by);

/**
 * @brief Split from the given byte offset, preserving empty fields.
 * @param[in,out] str Source string.
 * @param[in] token Delimiter byte, possibly null, excluded from the fields.
 * @param[in] from Start index.
 * @param[out] len Field count, or zero on failure.
 * @return Contiguous array of independent strings, or NULL on failure.
 * @note Release the result with string_fields_destroy(fields, len, true).
 * @post Starting at the end yields one empty field. Starting past it sets STRING_ERR_IVARG.
 * @post err is STRING_ERR_ALLOC on allocation failure.
 */
static inline string_t *string_ctoken(string_t *const str, const char token, const size_t from, size_t *const len);

/**
 * @brief Split on complete, non-overlapping delimiters and preserve empty fields.
 * @param[in,out] str Source string.
 * @param[in] token Nonempty delimiter, excluded from the fields.
 * @param[in] from Start index.
 * @param[out] len Field count, or zero on failure.
 * @return Contiguous array of independent strings, or NULL on failure.
 * @note Release the result with string_fields_destroy(fields, len, true).
 * @post Starting at the end yields one empty field. An empty delimiter or a start
 * past the end sets STRING_ERR_IVARG.
 * @post err is STRING_ERR_ALLOC on allocation failure.
 */
static inline string_t *string_stoken(string_t *const str, const string_t *const token,
	const size_t from, size_t *const len);
