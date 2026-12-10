/*
 * Copyright (c) 2026 json-c contributors
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the MIT license. See COPYING for details.
 *
 */

#include "config.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "json_amount.h"
#include "math_compat.h"

/*
 * Statistics counters: the only shared mutable state of this component.
 * All other scratch state lives on the caller's stack or in the
 * caller-provided struct json_amount, so json_amount_validate() is
 * reentrant and free of data races.
 */
#if defined(__STDC_VERSION__) && (__STDC_VERSION__ >= 201112L) && \
    !defined(__STDC_NO_ATOMICS__)
#include <stdatomic.h>
#define JA_COUNTER _Atomic uint64_t
#define ja_inc(c) atomic_fetch_add_explicit(&(c), 1, memory_order_relaxed)
#define ja_load(c) atomic_load_explicit(&(c), memory_order_relaxed)
#define ja_reset(c) atomic_store_explicit(&(c), 0, memory_order_relaxed)
#elif defined(__GNUC__) || defined(__clang__)
#define JA_COUNTER uint64_t
#define ja_inc(c) __sync_fetch_and_add(&(c), 1)
#define ja_load(c) __sync_fetch_and_add(&(c), 0)
#define ja_reset(c) __sync_lock_test_and_set(&(c), 0)
#else
/* Last resort: plain counters, increments may be lost under contention. */
#define JA_COUNTER uint64_t
#define ja_inc(c) ((c)++)
#define ja_load(c) (c)
#define ja_reset(c) ((c) = 0)
#endif

static JA_COUNTER ja_stat_ok;
static JA_COUNTER ja_stat_inexact;
static JA_COUNTER ja_stat_err_syntax;
static JA_COUNTER ja_stat_err_too_long;
static JA_COUNTER ja_stat_err_int_overflow;
static JA_COUNTER ja_stat_err_exp_overflow;
static JA_COUNTER ja_stat_err_bad_exponent;

/* 2^53: largest integer spacing for which doubles are contiguous. */
#define JA_TWO_POW_53 UINT64_C(9007199254740992)

/* Exponent literals beyond this magnitude are rejected as absurd. */
#define JA_MAX_EXPLICIT_EXP 999999

/* Decimal magnitude limits of IEEE-754 binary64, with slack for the
 * significant digits that follow the leading one. */
#define JA_MAX_DECIMAL_MAG 309  /* ~DBL_MAX_10_EXP */
#define JA_MIN_DECIMAL_MAG -350 /* ~DBL_MIN_10_EXP - denormal/digit slack */

static json_amount_status ja_finish(json_amount_status status, unsigned int flags)
{
	/* One relaxed atomic per call: the outcome counter.  The total is
	 * derived as the sum of all outcome counters at snapshot time. */
	switch (status)
	{
	case JSON_AMOUNT_OK:
		ja_inc(ja_stat_ok);
		if (flags & JSON_AMOUNT_F_INEXACT)
			ja_inc(ja_stat_inexact);
		break;
	case JSON_AMOUNT_ERR_SYNTAX: ja_inc(ja_stat_err_syntax); break;
	case JSON_AMOUNT_ERR_TOO_LONG: ja_inc(ja_stat_err_too_long); break;
	case JSON_AMOUNT_ERR_INT_OVERFLOW: ja_inc(ja_stat_err_int_overflow); break;
	case JSON_AMOUNT_ERR_EXP_OVERFLOW: ja_inc(ja_stat_err_exp_overflow); break;
	case JSON_AMOUNT_ERR_BAD_EXPONENT: ja_inc(ja_stat_err_bad_exponent); break;
	}
	return status;
}

static int ja_is_digit(char c)
{
	return c >= '0' && c <= '9';
}

/*
 * Decide whether mant * 10^exp (exp may be negative) is exactly
 * representable as an IEEE-754 double.  mant must have no trailing zeros.
 */
static int ja_is_exact(uint64_t mant, int32_t exp)
{
	if (mant == 0)
		return 1;
	if (exp >= 0)
	{
		/* mant * 10^exp = (mant * 5^exp) * 2^exp; the power of two only
		 * moves the binary exponent, so exactness requires mant * 5^exp
		 * to fit in the 53-bit significand. */
		while (exp-- > 0)
		{
			if (mant > UINT64_MAX / 5)
				return 0;
			mant *= 5;
		}
		return mant <= JA_TWO_POW_53;
	}
	else
	{
		/* mant / 10^-exp is exact iff mant can absorb all factors of 5
		 * (division by 2^-exp is then an exact binary shift). */
		uint32_t k = (uint32_t)(-exp);
		while (k > 0 && mant % 5 == 0)
		{
			mant /= 5;
			k--;
		}
		return k == 0 && mant <= JA_TWO_POW_53;
	}
}

json_amount_status json_amount_validate(const char *s, size_t len, struct json_amount *out)
{
	size_t i, int_start, int_end, frac_start = 0, frac_end = 0;
	size_t d, ndigits, frac_len, sig_start, sig_end;
	int negative = 0, has_fraction = 0, has_exponent = 0;
	int exp_negative = 0, extra_nonzero = 0;
	int32_t explicit_exp = 0, exp10, e;
	uint64_t mant = 0, uval = 0;
	unsigned int flags = 0;
	struct json_amount tmp;

	memset(tmp.digits, 0, sizeof(tmp.digits));

	if (s == NULL)
		return ja_finish(JSON_AMOUNT_ERR_SYNTAX, 0);
	if (len == (size_t)-1)
		len = strlen(s);
	if (len == 0)
		return ja_finish(JSON_AMOUNT_ERR_SYNTAX, 0);
	if (len > JSON_AMOUNT_MAX_LEN)
		return ja_finish(JSON_AMOUNT_ERR_TOO_LONG, 0);

	/* RFC 8259: number = [ '-' ] int [ frac ] [ exp ] */
	i = 0;
	if (s[i] == '-')
	{
		negative = 1;
		if (++i == len)
			return ja_finish(JSON_AMOUNT_ERR_SYNTAX, 0);
	}
	/* int = '0' | digit1-9 *digit */
	int_start = i;
	if (s[i] == '0')
	{
		i++;
	}
	else if (ja_is_digit(s[i]))
	{
		while (i < len && ja_is_digit(s[i]))
			i++;
	}
	else
	{
		return ja_finish(JSON_AMOUNT_ERR_SYNTAX, 0);
	}
	int_end = i;
	/* frac = '.' 1*digit */
	if (i < len && s[i] == '.')
	{
		has_fraction = 1;
		if (++i == len || !ja_is_digit(s[i]))
			return ja_finish(JSON_AMOUNT_ERR_SYNTAX, 0);
		frac_start = i;
		while (i < len && ja_is_digit(s[i]))
			i++;
		frac_end = i;
	}
	/* exp = ('e'|'E') ['-'|'+'] 1*digit */
	if (i < len && (s[i] == 'e' || s[i] == 'E'))
	{
		has_exponent = 1;
		if (++i < len && (s[i] == '-' || s[i] == '+'))
		{
			exp_negative = (s[i] == '-');
			i++;
		}
		if (i == len || !ja_is_digit(s[i]))
			return ja_finish(JSON_AMOUNT_ERR_SYNTAX, 0);
		while (i < len && ja_is_digit(s[i]))
		{
			if (explicit_exp <= JA_MAX_EXPLICIT_EXP)
				explicit_exp = explicit_exp * 10 + (s[i] - '0');
			i++;
		}
		if (explicit_exp > JA_MAX_EXPLICIT_EXP)
			return ja_finish(JSON_AMOUNT_ERR_BAD_EXPONENT, 0);
		if (exp_negative)
			explicit_exp = -explicit_exp;
	}
	if (i != len)
		return ja_finish(JSON_AMOUNT_ERR_SYNTAX, 0);

	/*
	 * Decompose into sign, significant digits and a decimal exponent:
	 * value = 0.d1d2...dn * 10^exp10.  Only the first
	 * JSON_AMOUNT_MAX_STORED_DIGITS significant digits are retained;
	 * anything beyond is scanned but never stored, keeping scratch
	 * usage fixed regardless of the input.
	 */
	frac_len = has_fraction ? frac_end - frac_start : 0;

	/* Skip leading zeros across int and frac parts. */
	sig_start = int_start;
	while (sig_start < int_end && s[sig_start] == '0')
		sig_start++;
	if (sig_start == int_end && has_fraction)
	{
		sig_start = frac_start;
		while (sig_start < frac_end && s[sig_start] == '0')
			sig_start++;
		if (sig_start == frac_end)
			sig_start = int_end; /* all zero: fall back to int part */
	}

	/* Find end of significant digits (strip trailing zeros). */
	sig_end = has_fraction ? frac_end : int_end;
	{
		size_t scan = sig_end;
		while (scan > sig_start && s[scan - 1] == '0')
			scan--;
		sig_end = scan;
	}

	ndigits = 0;
	for (d = sig_start; d < sig_end; d++)
	{
		char c = s[d];
		if (!ja_is_digit(c))
			continue; /* skip the (already validated) characters not in [sig_start,sig_end) */
		if (ndigits < JSON_AMOUNT_MAX_STORED_DIGITS)
		{
			tmp.digits[ndigits] = c;
			mant = mant * 10 + (uint64_t)(c - '0');
		}
		else if (c != '0')
		{
			extra_nonzero = 1;
		}
		ndigits++;
	}
	/* Trailing zeros stripped above plus digits beyond the stored window
	 * still contribute to the decimal exponent. */
	{
		size_t total_frac_digits = 0;
		size_t stripped_zeros;
		if (has_fraction)
			total_frac_digits = frac_len;
		/* digits dropped from the end of [sig_start, sig_end) region are
		 * zeros by construction; each shifts the exponent by one. */
		stripped_zeros = (has_fraction ? frac_end : int_end) - sig_end;
		e = explicit_exp - (int32_t)total_frac_digits + (int32_t)stripped_zeros;
	}
	if (ndigits > JSON_AMOUNT_MAX_STORED_DIGITS)
		e += (int32_t)(ndigits - JSON_AMOUNT_MAX_STORED_DIGITS);
	exp10 = e + (int32_t)(ndigits > JSON_AMOUNT_MAX_STORED_DIGITS
	                          ? JSON_AMOUNT_MAX_STORED_DIGITS
	                          : ndigits);
	/* value = mant * 10^e = 0.digits * 10^exp10 */

	tmp.negative = negative;
	tmp.len = len;
	tmp.flags = 0;
	tmp.ndigits = (uint16_t)(ndigits > JSON_AMOUNT_MAX_STORED_DIGITS
	                             ? JSON_AMOUNT_MAX_STORED_DIGITS
	                             : ndigits);
	tmp.exp10 = exp10;

	if (!has_fraction && !has_exponent)
	{
		/* Integer class: accumulate with overflow checks, matching the
		 * server's int64/uint64 classification. */
		for (d = int_start; d < int_end; d++)
		{
			unsigned int digit = (unsigned int)(s[d] - '0');
			if (uval > (UINT64_MAX - digit) / 10)
				return ja_finish(JSON_AMOUNT_ERR_INT_OVERFLOW, 0);
			uval = uval * 10 + digit;
		}
		if (negative)
		{
			if (uval > (uint64_t)INT64_MAX + 1)
				return ja_finish(JSON_AMOUNT_ERR_INT_OVERFLOW, 0);
			tmp.kind = JSON_AMOUNT_KIND_INT64;
			tmp.v.i64 = (uval == (uint64_t)INT64_MAX + 1) ? INT64_MIN
			                                              : -(int64_t)uval;
		}
		else if (uval <= (uint64_t)INT64_MAX)
		{
			tmp.kind = JSON_AMOUNT_KIND_INT64;
			tmp.v.i64 = (int64_t)uval;
		}
		else
		{
			tmp.kind = JSON_AMOUNT_KIND_UINT64;
			tmp.v.u64 = uval;
			flags |= JSON_AMOUNT_F_INT64_OVERFLOW;
		}
	}
	else
	{
		/* Decimal/exponent class: the server converts with strtod();
		 * do the same on a bounded, NUL terminated stack copy so the
		 * resulting double is bit-for-bit identical. */
		char buf[JSON_AMOUNT_MAX_LEN + 1];
		double dbl;
		memcpy(buf, s, len);
		buf[len] = '\0';
		dbl = strtod(buf, NULL);
		if (isinf(dbl))
			return ja_finish(JSON_AMOUNT_ERR_EXP_OVERFLOW, 0);
		tmp.kind = JSON_AMOUNT_KIND_DOUBLE;
		tmp.v.dbl = dbl;
		if (mant != 0)
		{
			if (exp10 > JA_MAX_DECIMAL_MAG)
				return ja_finish(JSON_AMOUNT_ERR_EXP_OVERFLOW, 0);
			if (extra_nonzero || !ja_is_exact(mant, e))
				flags |= JSON_AMOUNT_F_INEXACT;
		}
	}

	tmp.flags = flags;
	if (out != NULL)
		*out = tmp;
	return ja_finish(JSON_AMOUNT_OK, flags);
}

const char *json_amount_status_string(json_amount_status status)
{
	switch (status)
	{
	case JSON_AMOUNT_OK: return "ok";
	case JSON_AMOUNT_ERR_SYNTAX: return "malformed number";
	case JSON_AMOUNT_ERR_TOO_LONG: return "number token too long";
	case JSON_AMOUNT_ERR_INT_OVERFLOW: return "integer overflow";
	case JSON_AMOUNT_ERR_EXP_OVERFLOW: return "exponent overflow";
	case JSON_AMOUNT_ERR_BAD_EXPONENT: return "exponent out of range";
	}
	return "unknown status";
}

void json_amount_stats_snapshot(struct json_amount_stats *out)
{
	if (out == NULL)
		return;
	out->ok = ja_load(ja_stat_ok);
	out->inexact = ja_load(ja_stat_inexact);
	out->err_syntax = ja_load(ja_stat_err_syntax);
	out->err_too_long = ja_load(ja_stat_err_too_long);
	out->err_int_overflow = ja_load(ja_stat_err_int_overflow);
	out->err_exp_overflow = ja_load(ja_stat_err_exp_overflow);
	out->err_bad_exponent = ja_load(ja_stat_err_bad_exponent);
	out->total = out->ok + out->err_syntax + out->err_too_long +
	             out->err_int_overflow + out->err_exp_overflow +
	             out->err_bad_exponent;
}

void json_amount_stats_reset(void)
{
	ja_reset(ja_stat_ok);
	ja_reset(ja_stat_inexact);
	ja_reset(ja_stat_err_syntax);
	ja_reset(ja_stat_err_too_long);
	ja_reset(ja_stat_err_int_overflow);
	ja_reset(ja_stat_err_exp_overflow);
	ja_reset(ja_stat_err_bad_exponent);
}
