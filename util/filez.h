/**
 * @file filez.h
 * @author you
 * @brief File stream and line reading exercise.
 *
 * C file I/O is kinda OK I guess? But some helpers would
 * be nice, especially regarding dynamically allocated line
 * reading.
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#include <stdio.h> // IWYU pragma: keep

typedef struct string_s string_t;

typedef enum {
	FILE_ERR_OK,
	FILE_ERR_ALLOC,
	FILE_ERR_CLOSED,
	FILE_ERR_OPEN,
	FILE_ERR_READ,
} filez_err_e;

/**
 * @brief File stream with owned metadata and an optional collection of lines.
 * @req
 * - `filez_err_e err`: Status of the last call, including `FILE_ERR_OK`.
 * - `FILE *fp`: Open stream or NULL.
 * - `string_t *path`: Owned copy of the path.
 * - `string_t *mode`: Owned copy of the open mode.
 * - `string_t *lines`: Contiguous array of file-owned strings after filez_rls, initially NULL.
 * - `size_t len`: Number of stored lines, initially zero.
 */
typedef struct filez_s filez_t;

/**
 * @brief Copy the path and mode and open the stream in caller-provided storage.
 * @param[out] file Uninitialized or destroyed file.
 * @param[in] path Null-terminated file path.
 * @param[in] mode Null-terminated fopen mode.
 * @post On failure, clear all pointers and set err to FILE_ERR_OPEN for an open
 * failure or FILE_ERR_ALLOC for an allocation failure.
 */
static inline void filez_pinit(filez_t *const file, const char *const path, const char *const mode);

/**
 * @brief Allocate a file object and open its stream.
 * @param[in] path Null-terminated file path.
 * @param[in] mode Null-terminated fopen mode.
 * @return File with status from filez_pinit, or NULL if the object cannot be allocated.
 */
static inline filez_t *filez_init(const char *const path, const char *const mode);

/**
 * @brief Close the stream and release metadata and stored lines.
 * @param[in,out] file File to destroy, possibly already closed, reset or NULL.
 * @param[in] free_self Free the file object if true. Otherwise clear pointers,
 * zero len and restore FILE_ERR_OK so repeated destruction is safe.
 */
static inline void filez_destroy(filez_t *const file, const bool free_self);

/**
 * @brief Close the stream if open and clear fp. Retain metadata and stored lines.
 * @param[in,out] file Initialized file.
 */
static inline void filez_close(filez_t *const file);

/**
 * @brief Read one line with filez_prl into a newly allocated string.
 * @param[in,out] file Open input stream.
 * @return Caller-owned string, or NULL if the string object cannot be allocated.
 * @post err is FILE_ERR_ALLOC on allocation failure or FILE_ERR_READ on a stream read error.
 */
static inline string_t *filez_rl(filez_t *const file);

/**
 * @brief Read a complete text line through the next newline or EOF.
 * @param[in,out] file Open input stream.
 * @param[out] str Uninitialized or destroyed string in caller-provided storage.
 * @return str, including on failure.
 * @post Grow as needed, keep any newline and append a null terminator. EOF before any bytes yields
 * an empty string. A final line without a newline retains all its bytes.
 * @post On a stream read error, discard the partial line and set file->err to FILE_ERR_READ.
 * @post On allocation failure, set file->err to FILE_ERR_ALLOC and str->err to STRING_ERR_ALLOC.
 */
static inline string_t *filez_prl(filez_t *const file, string_t *const str);

/**
 * @brief Store the remaining lines in a contiguous array and rewind the stream.
 * @param[in,out] file Open input stream.
 * @post Preserve line order and newlines. Each line owns its buffer until filez_destroy.
 * @post Count blank lines but do not add a line for EOF. An empty file has zero lines.
 * @post If lines are already stored, set FILE_ERR_OPEN and preserve the previous results.
 * @post Discard partial results on failure and set FILE_ERR_ALLOC or FILE_ERR_READ.
 */
static inline void filez_rls(filez_t *const file);

/**
 * @brief Write text without adding a newline.
 * @param[in,out] file Output stream.
 * @param[in] str Caller-owned text.
 * @param[in] flush Flush the stream after writing if true.
 * @post err is FILE_ERR_CLOSED if the stream is closed.
 */
static inline void filez_write(filez_t *const file, string_t *const str, const bool flush);

/**
 * @brief Write text followed by a newline.
 * @param[in,out] file Output stream.
 * @param[in] str Caller-owned text.
 * @param[in] flush Flush the stream after the newline if true.
 * @post err is FILE_ERR_CLOSED for a closed stream or FILE_ERR_ALLOC on allocation failure.
 */
static inline void filez_writeln(filez_t *const file, string_t *const str, const bool flush);
