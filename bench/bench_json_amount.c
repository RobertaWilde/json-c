/*
 * Benchmark: json_amount_validate() vs the existing json-c tokener
 * number parse path.  Builds a corpus of numeric tokens, parses each
 * corpus entry repeatedly with both implementations and reports the
 * per-call cost and the ratio.
 *
 * Usage: bench_json_amount [iterations]
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "json.h"
#include "json_amount.h"

static const char *const corpus[] = {
	"0",
	"1",
	"-42",
	"9223372036854775807",
	"-9223372036854775808",
	"18446744073709551615",
	"0.5",
	"3.14159",
	"0.1",
	"-99999.99",
	"1e3",
	"1.5E+10",
	"-2.5e-10",
	"1e300",
	"6.02e23",
	"12345678901234567890",
};
#define NCORPUS (sizeof(corpus) / sizeof(corpus[0]))

static uint64_t now_ns(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

int main(int argc, char **argv)
{
	long iters = (argc > 1) ? atol(argv[1]) : 2000000;
	long i;
	size_t c;
	uint64_t t0, t1, t2;
	double ns_tokener, ns_amount;
	uint64_t sink = 0;
	struct json_tokener *tok = json_tokener_new();
	/* The tokener only finishes a number once it sees a delimiter, so
	 * feed it "<token> " like a real JSON stream would. */
	char delimited[NCORPUS][JSON_AMOUNT_MAX_LEN + 2];

	for (c = 0; c < NCORPUS; c++)
	{
		strcpy(delimited[c], corpus[c]);
		strcat(delimited[c], " ");
	}

	/* Warmup */
	for (i = 0; i < 10000; i++)
	{
		struct json_amount amt;
		json_amount_validate(corpus[i % NCORPUS], strlen(corpus[i % NCORPUS]),
		                     &amt);
		sink += amt.len;
	}

	/* Existing implementation: json-c tokener parse of the token. */
	t0 = now_ns();
	for (i = 0; i < iters; i++)
	{
		const char *s = delimited[i % NCORPUS];
		struct json_object *jo;
		json_tokener_reset(tok);
		jo = json_tokener_parse_ex(tok, s, (int)strlen(s));
		if (jo != NULL)
		{
			sink += (uint64_t)json_object_get_int64(jo);
			json_object_put(jo);
		}
	}
	t1 = now_ns();

	/* New component. */
	for (i = 0; i < iters; i++)
	{
		const char *s = corpus[i % NCORPUS];
		struct json_amount amt;
		if (json_amount_validate(s, strlen(s), &amt) == JSON_AMOUNT_OK)
			sink += amt.len;
	}
	t2 = now_ns();

	ns_tokener = (double)(t1 - t0) / (double)iters;
	ns_amount = (double)(t2 - t1) / (double)iters;

	printf("iterations:             %ld\n", iters);
	printf("json_tokener_parse_ex:  %8.1f ns/op\n", ns_tokener);
	printf("json_amount_validate:   %8.1f ns/op\n", ns_amount);
	printf("ratio (amount/tokener): %.3f\n", ns_amount / ns_tokener);
	printf("%s: overhead within 1.1x budget\n",
	       ns_amount <= ns_tokener * 1.1 ? "PASS" : "FAIL");

	json_tokener_free(tok);
	return (sink > 0 && ns_amount <= ns_tokener * 1.1) ? 0 : 1;
}
