#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

/*
 * Drive every public parse entry with identical bytes and compare outcomes.
 * Buffers are exact-size heap allocations so ASan catches OOB reads.
 */

struct result
{
	int err;
	char *repr;
};

static struct result via_parse(const char *buf, size_t n)
{
	char *z = malloc(n + 1);
	memcpy(z, buf, n);
	z[n] = '\0';
	enum json_tokener_error e;
	struct json_object *o = json_tokener_parse_verbose(z, &e);
	struct result r = {e, o ? strdup(json_object_to_json_string(o)) : NULL};
	if (o)
		json_object_put(o);
	free(z);
	return r;
}

static struct result via_explicit_len(const char *buf, size_t n)
{
	char *p = malloc(n ? n : 1);
	memcpy(p, buf, n);
	struct json_tokener *t = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(t, p, (int)n);
	struct result r = {json_tokener_get_error(t),
	                   o ? strdup(json_object_to_json_string(o)) : NULL};
	if (o)
		json_object_put(o);
	json_tokener_free(t);
	free(p);
	return r;
}

/* same explicit bytes, but tell the tokener the NUL is part of the input
 * (the documented end-of-input convention). */
static struct result via_len_plus_nul(const char *buf, size_t n)
{
	char *p = malloc(n + 1);
	memcpy(p, buf, n);
	p[n] = '\0';
	struct json_tokener *t = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(t, p, (int)n + 1);
	struct result r = {json_tokener_get_error(t),
	                   o ? strdup(json_object_to_json_string(o)) : NULL};
	if (o)
		json_object_put(o);
	json_tokener_free(t);
	free(p);
	return r;
}

static const char *cases[] = {
    "0",        "123",      "-42",       "1.5",      "1e3",
    "true",     "false",    "null",      "NaN",      "Infinity",
    "-Infinity", "\"s\"",   "\"a\\nb\"", "\"\\u41\"",
    "[]",       "[1]",      "{}",        "{\"k\":1}",
    "\"\"",     "  42  ",   "1//c\n",    "1/*c*/",
    "\"abc",    "[1,",      "{\"k\"",    "tru",
    "\"\\u41",  "\"\\u",    "nulx",      "12x",
};

int main(void)
{
	int mismatches = 0;
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		const char *s = cases[i];
		size_t n = strlen(s);
		struct result r1 = via_parse(s, n);
		struct result r2 = via_explicit_len(s, n);
		struct result r3 = via_len_plus_nul(s, n);

		int same = (r1.err == r3.err) &&
		           ((r1.repr == NULL && r3.repr == NULL) ||
		            (r1.repr && r3.repr && strcmp(r1.repr, r3.repr) == 0));
		printf("%-12s parse=%d len=%d len+NUL=%d %s\n", s, r1.err, r2.err, r3.err,
		       same ? "OK" : "MISMATCH(parse vs len+NUL)");
		if (!same)
			mismatches++;
		free(r1.repr);
		free(r2.repr);
		free(r3.repr);
	}
	printf("mismatches=%d\n", mismatches);
	return mismatches ? 1 : 0;
}
