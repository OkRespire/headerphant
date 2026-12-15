/**
 * @file csv.h
 * @author you
 * @brief Delimited text reader and writer exercise.
 *
 * A CSV parser in concept is actually pretty simple, it's
 * nothing more than string splitting/tokenisation with
 * some file operations and newlines. If you've completed
 * filez.h and stringz.h you will find this exercise much
 * much easier than attempting it raw; you've been warned :)
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct string_s string_t;

typedef enum {
	CSV_ERR_OK,
	CSV_ERR_ALLOC,
	CSV_ERR_INTERNAL,
	CSV_ERR_ILLEGAL
} csv_err_e;

/**
 * @brief Delimited rows with optional quoting and variable field counts.
 * @req
 * - `csv_err_e err`: Status of the last call, including `CSV_ERR_OK`.
 * - `filez_t csv_file`: File whose err and fp report the stream status and handle.
 */
typedef struct csv_s csv_t;

/**
 * @brief Open a CSV file in caller-provided storage and preload input lines.
 * @param[out] csv Uninitialized or destroyed CSV object.
 * @param[in] path File path.
 * @param[in] delim Nonempty field separator to copy.
 * @param[in] escape Quote marker to copy or NULL to disable quoting.
 * @param[in] mode Null-terminated fopen mode.
 * @post Report file setup failure as CSV_ERR_INTERNAL and release partial resources.
 */
static inline void csv_pinit(csv_t *const csv, string_t *const path, string_t *const delim,
	string_t *const escape, char *const mode);

/**
 * @brief Allocate and initialize a CSV utility object (reader/writer i guess lol).
 * @param[in] path File path.
 * @param[in] delim Nonempty field separator.
 * @param[in] escape Quote marker or NULL.
 * @param[in] mode Null-terminated fopen mode.
 * @return CSV object with status from csv_pinit, or NULL if the object cannot be allocated.
 */
static inline csv_t *csv_init(string_t *const path, string_t *const delim, string_t *const escape, char *const mode);

/**
 * @brief Close the file and release owned strings. Returned rows remain caller-owned.
 * @param[in,out] csv CSV object (possibly zero-initialized or partially initialized) or NULL.
 * @param[in] free_self Free the CSV object if true or reset it for repeated destruction if false.
 */
static inline void csv_destroy(csv_t *const csv, const bool free_self);

/**
 * @brief Read one logical row, stripping the line ending and preserving empty fields.
 * @param[in,out] csv Open reader.
 * @param[out] len Number of fields, or zero at EOF or on error.
 * @return Contiguous fields for string_fields_destroy(row, len, true), or NULL at EOF or on error.
 * @note Split only on complete delimiters outside quotes. Remove surrounding quotes,
 * decode doubled quotes and preserve delimiters and newlines inside quoted fields.
 * @post Repeated reads at EOF return NULL with CSV_ERR_OK and zero fields.
 * @post err is CSV_ERR_ILLEGAL for an invalid delimiter or CSV_ERR_ALLOC on allocation failure.
 */
static inline string_t *csv_read_row(csv_t *const csv, size_t *const len);

/**
 * @brief Write the fields with the full delimiter between them, append a newline and flush.
 * @param[in,out] csv Open writer.
 * @param[in] row Contiguous array of caller-owned fields in output order, including empty fields.
 * @param[in] n Positive field count.
 * @note When quoting is enabled, quote fields containing the delimiter, a quote or
 * a newline. Double each quote within a quoted field.
 * @post err is CSV_ERR_INTERNAL if writing the row fails.
 */
static inline void csv_write_row(csv_t *const csv, const string_t *const row, const size_t n);
