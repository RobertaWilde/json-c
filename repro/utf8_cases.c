#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static void run(const char *name, const unsigned char *s, size_t n, int split)
{
	struct json_tokener *t = json_tokener_new();
	json_tokener_set_flags(t, JSON_TOKENER_VALIDATE_UTF8);
	enum json_tokener_error e = json_tokener_success;
	struct json_object *o = NULL;

	if (split < 0)
	{
		char *p = malloc(n + 1);
		memcpy(p, s, n);
		p[n] = 0;
		o = json_tokener_parse_ex(t, p, (int)n + 1);
		e = json_tokener_get_error(t);
		free(p);
	}
	else
	{
		size_t pos = 0;
		while (pos < n)
		{
			size_t take = split;
			if (take > n - pos)
				take = n - pos;
			char *p = malloc(take);
			memcpy(p, s + pos, take);
			o = json_tokener_parse_ex(t, p, (int)take);
			e = json_tokener_get_error(t);
			free(p);
			if (e != json_tokener_continue)
				break;
			pos += take;
		}
		if (e == json_tokener_continue)
		{
			char z = 0;
			o = json_tokener_parse_ex(t, &z, 1);
			e = json_tokener_get_error(t);
		}
	}
	printf("%-18s split=%d err=%d %s\n", name, split, e, o ? "OK" : "");
	if (o)
		json_object_put(o);
	json_tokener_free(t);
}

int main(void)
{
	/* valid 2/3/4-byte sequences */
	const unsigned char v2[] = {'"', 0xc2, 0xa9, '"'};
	const unsigned char v3[] = {'"', 0xe4, 0xb8, 0xad, '"'};
	const unsigned char v4[] = {'"', 0xf0, 0x9f, 0x98, 0x80, '"'};
	/* truncated lead */
	const unsigned char t3[] = {'"', 0xe4, 0xb8};
	/* overlong */
	const unsigned char ov[] = {'"', 0xc0, 0x80, '"'};
	/* surrogate */
	const unsigned char sg[] = {'"', 0xed, 0xa0, 0x80, '"'};
	/* > U+10FFFF */
	const unsigned char hi[] = {'"', 0xf4, 0x90, 0x80, 0x80, '"'};
	/* stray continuation */
	const unsigned char cb[] = {'"', 0x80, '"'};

	struct
	{
		const char *name;
		const unsigned char *s;
		size_t n;
	} cases[] = {
	    {"valid2", v2, sizeof(v2)}, {"valid3", v3, sizeof(v3)},
	    {"valid4", v4, sizeof(v4)}, {"trunc3", t3, sizeof(t3)},
	    {"overlong", ov, sizeof(ov)}, {"surrogate", sg, sizeof(sg)},
	    {"above10ffff", hi, sizeof(hi)}, {"cont", cb, sizeof(cb)},
	};
	for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++)
	{
		run(cases[i].name, cases[i].s, cases[i].n, -1);
		for (int sp = 1; sp <= 3; sp++)
			run(cases[i].name, cases[i].s, cases[i].n, sp);
	}
	return 0;
}
