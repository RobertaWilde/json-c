/*
 * Copyright (c) 2026 json-c contributors
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the MIT license. See COPYING for details.
 *
 */

/**
 * @file
 * JSON numeric precision & overflow validation component.
 *
 * Intended to be called directly by a gateway before a numeric token
 * (typically a money/amount field) is handed to the general parser.
 *
 * Properties:
 *  - Strict RFC 8259 number grammar: number = [ '-' ] int [ frac ] [ exp ].
 *    Forged tokens ("01", "1.", ".5", "1e", "+1", "NaN", ...) are rejected.
 *  - Accepted tokens are classified exactly like the json-c tokener
 *    (int64 / uint64 / double) and yield the same values.
 *  - Precision loss is detected and reported: integers beyond uint64 are
 *    rejected, decimals that cannot be represented exactly as a double are
 *    flagged with JSON_AMOUNT_F_INEXACT.
 *  - Hard bounds: tokens longer than JSON_AMOUNT_MAX_LEN bytes are
 *    rejected; all scratch state is fixed-size and stack/struct local,
 *    no heap allocation is performed.
 *  - Thread safe: json_amount_validate() is reentrant; the only shared
 *    state is the lock-free statistics counters.
 */
#ifndef _json_amount_h_
#define _json_amount_h_

#include <stddef.h>
#include <stdint.h>

#include "json_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Maximum accepted length, in bytes, of a single numeric token. */
#define JSON_AMOUNT_MAX_LEN 128

/** Number of significant decimal digits retained in json_amount.digits. */
#define JSON_AMOUNT_MAX_STORED_DIGITS 19

typedef enum
{
	JSON_AMOUNT_OK = 0,
	JSON_AMOUNT_ERR_SYNTAX,        /**< malformed / forged token */
	JSON_AMOUNT_ERR_TOO_LONG,      /**< token exceeds JSON_AMOUNT_MAX_LEN */
	JSON_AMOUNT_ERR_INT_OVERFLOW,  /**< integer magnitude beyond uint64 */
	JSON_AMOUNT_ERR_EXP_OVERFLOW,  /**< value magnitude beyond double range */
	JSON_AMOUNT_ERR_BAD_EXPONENT,  /**< exponent literal out of range */
} json_amount_status;

typedef enum
{
	JSON_AMOUNT_KIND_INT64 = 0, /**< value in v.i64, matches json_type_int */
	JSON_AMOUNT_KIND_UINT64,    /**< value in v.u64, matches json_type_int */
	JSON_AMOUNT_KIND_DOUBLE,    /**< value in v.dbl, matches json_type_double */
} json_amount_kind;

/** Value cannot be represented exactly as a double (precision loss). */
#define JSON_AMOUNT_F_INEXACT 0x1u
/** Integer magnitude beyond int64; exact value is in v.u64. */
#define JSON_AMOUNT_F_INT64_OVERFLOW 0x2u

struct json_amount
{
	json_amount_kind kind;
	unsigned int flags; /**< bitmask of JSON_AMOUNT_F_* */
	int negative;       /**< sign of the source token */
	size_t len;         /**< length of the validated token, in bytes */
	uint16_t ndigits;   /**< number of significant digits stored */
	int32_t exp10;      /**< value = 0.d1d2...dn * 10^exp10 */
	char digits[JSON_AMOUNT_MAX_STORED_DIGITS]; /**< significant digits, not NUL terminated */
	union
	{
		int64_t i64;
		uint64_t u64;
		double dbl;
	} v;
};

struct json_amount_stats
{
	uint64_t total;
	uint64_t ok;
	uint64_t inexact;
	uint64_t err_syntax;
	uint64_t err_too_long;
	uint64_t err_int_overflow;
	uint64_t err_exp_overflow;
	uint64_t err_bad_exponent;
};

/**
 * Validate a JSON numeric token and decompose it.
 *
 * @param s   the token bytes; need not be NUL terminated unless len is
 *            (size_t)-1, in which case strlen(s) is used.
 * @param len number of bytes in s, or (size_t)-1 to use strlen(s).
 * @param out optional result decomposition; may be NULL.
 * @return JSON_AMOUNT_OK when the token is a well formed number whose
 *         value fits the supported ranges; inspect out->flags for
 *         precision warnings.  Otherwise a JSON_AMOUNT_ERR_* code.
 *
 * Reentrant and thread safe; performs no heap allocation.
 */
JSON_EXPORT json_amount_status json_amount_validate(const char *s, size_t len,
                                                    struct json_amount *out);

/** Return a static, NUL terminated description of a status code. */
JSON_EXPORT const char *json_amount_status_string(json_amount_status status);

/** Copy the current process-wide statistics counters into out. */
JSON_EXPORT void json_amount_stats_snapshot(struct json_amount_stats *out);

/** Reset all process-wide statistics counters to zero. */
JSON_EXPORT void json_amount_stats_reset(void);

#ifdef __cplusplus
}
#endif

#endif
