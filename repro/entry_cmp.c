#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static void show(const char *label, struct json_object *o, enum json_tokener_error e,
                 size_t end)
{
	printf("  %-22s err=%-2d end=%-2zu %s\n", label, e, end,
	       o ? json_object_to_json_string(o) : "(null)");
	if (o)
		json_object_put(o);
}

static void exercise(const char *s)
{
	size_t n = strlen(s);
	printf("INPUT %.*s\n", (int)n, s);

	/* Entry A: json_tokener_parse (NUL-terminated, len=-1) */
	{
		enum json_tokener_error e;
		struct json_object *o = json_tokener_parse_verbose(s, &e);
		show("parse(-1)", o, e, 0);
	}

	/* Entry B: explicit len n, no NUL in buffer (edge/fuzzer) */
	{
		char *p = malloc(n ? n : 1);
		memcpy(p, s, n);
		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, p, (int)n);
		show("explicit len=n", o, json_tokener_get_error(t),
		     json_tokener_get_parse_end(t));
		json_tokener_free(t);
		free(p);
	}

	/* Entry C: explicit len n+1 with NUL (from_fd convention) */
	{
		char *p = malloc(n + 1);
		memcpy(p, s, n);
		p[n] = '\0';
		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, p, (int)n + 1);
		show("len=n+1 with NUL", o, json_tokener_get_error(t),
		     json_tokener_get_parse_end(t));
		json_tokener_free(t);
		free(p);
	}

	/* Entry D: explicit len n, then a final empty NUL chunk (json_parse app) */
	{
		char *p = malloc(n ? n : 1);
		memcpy(p, s, n);
		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, p, (int)n);
		enum json_tokener_error e = json_tokener_get_error(t);
		size_t end = json_tokener_get_parse_end(t);
		if (!o && e == json_tokener_continue)
		{
			char z = '\0';
			o = json_tokener_parse_ex(t, &z, 1);
			e = json_tokener_get_error(t);
			end = json_tokener_get_parse_end(t);
		}
		show("n then NUL chunk", o, e, end);
		json_tokener_free(t);
		free(p);
	}
}

int main(void)
{
	const char *cases[] = {"123",   "true",  "null",  "\"s\"", "[1]",
	                       "{\"a\":1}", "1.5", "1e3",  "-42",  "NaN",
	                       "Infinity", "  1  ", "1/*c*/"};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
		exercise(cases[i]);
	return 0;
}
