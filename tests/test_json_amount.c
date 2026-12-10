/*
 * Tests for the json_amount numeric precision & overflow validator:
 *  - four number classes (integer, decimal, huge, exponent) parse
 *    consistently with the json-c tokener (the server side);
 *  - forged tokens, ultra-long decimals and absurd exponents are
 *    rejected with observable status codes;
 *  - precision loss on inexact decimals is flagged;
 *  - 1000 concurrent threads produce exactly accounted statistics.
 */
#include "config.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "json.h"
#include "json_amount.h"

static int failures;

#define CHECK(cond, name)                          \
	do                                         \
	{                                          \
		if (!(cond))                       \
		{                                  \
			failures++;                \
			printf("FAIL: %s\n", name); \
		}                                  \
	} while (0)

static int same_double(double a, double b)
{
	uint64_t ua, ub;
	memcpy(&ua, &a, sizeof(ua));
	memcpy(&ub, &b, sizeof(ub));
	return ua == ub;
}

/* Tokens that must validate and match the server's parse bit-for-bit. */
static const char *const valid_tokens[] = {
	/* integers */
	"0", "-0", "1", "-1", "42", "-42", "10000000000", "9223372036854775807",
	"-9223372036854775808", "18446744073709551615",
	/* decimals */
	"0.5", "-0.5", "0.25", "3.14159", "0.1", "1.1", "123.456", "-99999.99",
	"0.000001", "100.00", "10.0500",
	/* huge numbers */
	"1e300", "1.7976931348623157e308", "12345678901234567890",
	"0.00000000000000000001", "4.9e-324", "2.2250738585072014e-308",
	/* exponent form */
	"1e3", "1E3", "1e+3", "1e-3", "-2.5e-10", "6.02e23", "0e0", "1.5E+10",
	"-0.0", "0.0e-0",
};

static void test_consistency(void)
{
	size_t i;
	for (i = 0; i < sizeof(valid_tokens) / sizeof(valid_tokens[0]); i++)
	{
		const char *tok = valid_tokens[i];
		struct json_amount amt;
		struct json_tokener *jt;
		struct json_object *jo;
		char name[160];

		snprintf(name, sizeof(name), "validate %s", tok);
		CHECK(json_amount_validate(tok, strlen(tok), &amt) == JSON_AMOUNT_OK, name);

		jt = json_tokener_new();
		jo = json_tokener_parse_ex(jt, tok, -1);
		snprintf(name, sizeof(name), "server parses %s", tok);
		CHECK(jo != NULL && json_tokener_get_error(jt) == json_tokener_success,
		      name);
		if (jo == NULL)
		{
			json_tokener_free(jt);
			continue;
		}

		snprintf(name, sizeof(name), "server value match %s", tok);
		switch (amt.kind)
		{
		case JSON_AMOUNT_KIND_INT64:
			CHECK(json_object_is_type(jo, json_type_int) &&
			          json_object_get_int64(jo) == amt.v.i64,
			      name);
			break;
		case JSON_AMOUNT_KIND_UINT64:
			CHECK(json_object_is_type(jo, json_type_int) &&
			          json_object_get_uint64(jo) == amt.v.u64,
			      name);
			break;
		case JSON_AMOUNT_KIND_DOUBLE:
			CHECK(json_object_is_type(jo, json_type_double) &&
			          same_double(json_object_get_double(jo), amt.v.dbl),
			      name);
			break;
		}
		json_object_put(jo);
		json_tokener_free(jt);
	}
	printf("consistency: %zu tokens match server parse\n", i);
}

static void test_precision_flags(void)
{
	struct json_amount amt;

	CHECK(json_amount_validate("0.1", 3, &amt) == JSON_AMOUNT_OK &&
	          (amt.flags & JSON_AMOUNT_F_INEXACT),
	      "0.1 is inexact");
	CHECK(json_amount_validate("0.5", 3, &amt) == JSON_AMOUNT_OK &&
	          !(amt.flags & JSON_AMOUNT_F_INEXACT),
	      "0.5 is exact");
	CHECK(json_amount_validate("0.25", 4, &amt) == JSON_AMOUNT_OK &&
	          !(amt.flags & JSON_AMOUNT_F_INEXACT),
	      "0.25 is exact");
	CHECK(json_amount_validate("1.1", 3, &amt) == JSON_AMOUNT_OK &&
	          (amt.flags & JSON_AMOUNT_F_INEXACT),
	      "1.1 is inexact");
	CHECK(json_amount_validate("9007199254740992.0", strlen("9007199254740992.0"),
	                           &amt) == JSON_AMOUNT_OK &&
	          !(amt.flags & JSON_AMOUNT_F_INEXACT),
	      "2^53.0 is exact");
	CHECK(json_amount_validate("9007199254740993.0", strlen("9007199254740993.0"),
	                           &amt) == JSON_AMOUNT_OK &&
	          (amt.flags & JSON_AMOUNT_F_INEXACT),
	      "2^53+1 .0 is inexact");
	CHECK(json_amount_validate("1e3", 3, &amt) == JSON_AMOUNT_OK &&
	          !(amt.flags & JSON_AMOUNT_F_INEXACT),
	      "1e3 is exact");
	CHECK(json_amount_validate("1e300", 5, &amt) == JSON_AMOUNT_OK &&
	          (amt.flags & JSON_AMOUNT_F_INEXACT),
	      "1e300 is inexact");
	CHECK(json_amount_validate("18446744073709551615", 20, &amt) == JSON_AMOUNT_OK &&
	          amt.kind == JSON_AMOUNT_KIND_UINT64 &&
	          (amt.flags & JSON_AMOUNT_F_INT64_OVERFLOW),
	      "uint64 max flagged");
	CHECK(json_amount_validate("123456789012345678901234567890.5", 32, &amt) ==
	              JSON_AMOUNT_OK &&
	          (amt.flags & JSON_AMOUNT_F_INEXACT),
	      "31-digit decimal inexact");
	printf("precision: flags verified\n");
}

static void test_rejections(void)
{
	static const char *const syntax[] = {
		"",     "-",    "+1",   "01",  "007", "1.",   ".5",  "1e",
		"1e+",  "1e-",  "1..2", "1.2.3", "1e1e1", "--1", "1-", "0x10",
		"NaN",  "Infinity", "-Infinity", "1,2", "1 ", " 1",  "1a", "abc",
		"1.e3", "1.2e", "0b1", "1_000",
	};
	size_t i;
	struct json_amount amt;

	for (i = 0; i < sizeof(syntax) / sizeof(syntax[0]); i++)
	{
		char name[160];
		snprintf(name, sizeof(name), "reject [%s]", syntax[i]);
		CHECK(json_amount_validate(syntax[i], strlen(syntax[i]), &amt) ==
		          JSON_AMOUNT_ERR_SYNTAX,
		      name);
	}

	CHECK(json_amount_validate("1e309", 5, &amt) == JSON_AMOUNT_ERR_EXP_OVERFLOW,
	      "1e309 overflows double");
	CHECK(json_amount_validate("-1e309", 6, &amt) == JSON_AMOUNT_ERR_EXP_OVERFLOW,
	      "-1e309 overflows double");
	CHECK(json_amount_validate("1e1000000", 9, &amt) == JSON_AMOUNT_ERR_BAD_EXPONENT,
	      "1e1000000 absurd exponent");
	CHECK(json_amount_validate("18446744073709551616", 20, &amt) ==
	          JSON_AMOUNT_ERR_INT_OVERFLOW,
	      "uint64 max + 1 rejected");
	CHECK(json_amount_validate("-9223372036854775809", 20, &amt) ==
	          JSON_AMOUNT_ERR_INT_OVERFLOW,
	      "int64 min - 1 rejected");
	CHECK(json_amount_validate("99999999999999999999999999", 26, &amt) ==
	          JSON_AMOUNT_ERR_INT_OVERFLOW,
	      "26-digit integer rejected");
	printf("forged: %zu malformed tokens rejected\n", i);
}

static void test_length_cap(void)
{
	char buf[JSON_AMOUNT_MAX_LEN + 8];
	struct json_amount amt;
	size_t n;

	/* "0." + 126 digits = 128 bytes: accepted, at the cap. */
	buf[0] = '0';
	buf[1] = '.';
	for (n = 2; n < JSON_AMOUNT_MAX_LEN; n++)
		buf[n] = '5';
	CHECK(json_amount_validate(buf, JSON_AMOUNT_MAX_LEN, &amt) == JSON_AMOUNT_OK &&
	          amt.kind == JSON_AMOUNT_KIND_DOUBLE &&
	          (amt.flags & JSON_AMOUNT_F_INEXACT),
	      "128-byte decimal accepted");

	/* 129 bytes: rejected by the hard cap. */
	buf[JSON_AMOUNT_MAX_LEN] = '5';
	CHECK(json_amount_validate(buf, JSON_AMOUNT_MAX_LEN + 1, &amt) ==
	          JSON_AMOUNT_ERR_TOO_LONG,
	      "129-byte decimal rejected");

	/* Ultra-long integer: rejected by the hard cap, no crash. */
	for (n = 0; n < sizeof(buf); n++)
		buf[n] = '9';
	CHECK(json_amount_validate(buf, sizeof(buf), &amt) == JSON_AMOUNT_ERR_TOO_LONG,
	      "ultra-long integer rejected");

	/* strlen() mode and NULL out-pointer. */
	CHECK(json_amount_validate("42", (size_t)-1, &amt) == JSON_AMOUNT_OK &&
	          amt.v.i64 == 42,
	      "strlen mode works");
	CHECK(json_amount_validate("1.5", 3, NULL) == JSON_AMOUNT_OK,
	      "NULL out pointer works");
	CHECK(json_amount_validate(NULL, 3, &amt) == JSON_AMOUNT_ERR_SYNTAX,
	      "NULL input rejected");
	printf("limits: scratch cap enforced at %d bytes\n", JSON_AMOUNT_MAX_LEN);
}

#define JA_TEST_THREADS 1000
#define JA_TEST_ITERS 1000

static void *hammer(void *arg)
{
	int i;
	(void)arg;
	for (i = 0; i < JA_TEST_ITERS; i++)
	{
		struct json_amount amt;
		json_amount_validate("42", 2, &amt);
		json_amount_validate("0.1", 3, &amt);
		json_amount_validate("forged", 6, &amt);
		json_amount_validate("1e309", 5, &amt);
	}
	return NULL;
}

static void test_concurrency(void)
{
	pthread_t threads[JA_TEST_THREADS];
	struct json_amount_stats st;
	int i, created = 0;

	json_amount_stats_reset();
	for (i = 0; i < JA_TEST_THREADS; i++)
	{
		if (pthread_create(&threads[i], NULL, hammer, NULL) != 0)
			break;
		created++;
	}
	for (i = 0; i < created; i++)
		pthread_join(threads[i], NULL);

	json_amount_stats_snapshot(&st);
	CHECK(st.total == (uint64_t)created * JA_TEST_ITERS * 4, "stats total exact");
	CHECK(st.ok == (uint64_t)created * JA_TEST_ITERS * 2, "stats ok exact");
	CHECK(st.inexact == (uint64_t)created * JA_TEST_ITERS, "stats inexact exact");
	CHECK(st.err_syntax == (uint64_t)created * JA_TEST_ITERS,
	      "stats syntax exact");
	CHECK(st.err_exp_overflow == (uint64_t)created * JA_TEST_ITERS,
	      "stats exp overflow exact");
	CHECK(st.err_too_long == 0 && st.err_int_overflow == 0 &&
	          st.err_bad_exponent == 0,
	      "stats untouched counters zero");
	printf("concurrency: %d threads x %d validations, counters exact\n", created,
	       JA_TEST_ITERS * 4);
}

int main(void)
{
	test_consistency();
	test_precision_flags();
	test_rejections();
	test_length_cap();
	test_concurrency();

	if (failures)
	{
		printf("FAIL: %d checks failed\n", failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}
