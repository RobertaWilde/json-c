#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

/* return 1 if accepted (object produced), 0 otherwise */
static int via_nul(const char *s)
{
	struct json_object *o = json_tokener_parse(s);
	if (o)
		json_object_put(o);
	return o != NULL;
}

static int via_explicit(const char *s, size_t n)
{
	char *p = malloc(n ? n : 1);
	memcpy(p, s, n);
	struct json_tokener *t = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(t, p, (int)n);
	int ok = o != NULL;
	if (o)
		json_object_put(o);
	json_tokener_free(t);
	free(p);
	return ok;
}

static int via_nul_chunk(const char *s, size_t n)
{
	char *p = malloc(n ? n : 1);
	memcpy(p, s, n);
	struct json_tokener *t = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(t, p, (int)n);
	if (!o && json_tokener_get_error(t) == json_tokener_continue)
	{
		char z = 0;
		o = json_tokener_parse_ex(t, &z, 1);
	}
	int ok = o != NULL;
	if (o)
		json_object_put(o);
	json_tokener_free(t);
	free(p);
	return ok;
}

int main(void)
{
	const char *cases[] = {"123",   "true",  "null",  "1.5",  "-7",
	                       "NaN",   "Infinity", "\"x\"", "[]",  "{}",
	                       "1,2",   "tru",   "nul",   "{",    "[",
	                       "\"",    "1.",    "1e",    "01",   "-.5"};
	int bad = 0;
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		const char *s = cases[i];
		size_t n = strlen(s);
		int a = via_nul(s);
		int b = via_explicit(s, n);
		int c = via_nul_chunk(s, n);
		int consistent = (a == c);
		printf("%-10s nul=%d explicit=%d nulchunk=%d %s\n", s, a, b, c,
		       consistent ? "consistent" : "INCONSISTENT");
		if (!consistent)
			bad++;
	}
	printf("inconsistent=%d\n", bad);
	return 0;
}
