#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

/* Split the input at every possible offset and feed exact-size chunks. */
static void try_split(const char *s, size_t split_at, int strict)
{
	struct json_tokener *tok = json_tokener_new();
	if (strict)
		json_tokener_set_flags(tok, JSON_TOKENER_STRICT);

	char *a = malloc(split_at ? split_at : 1);
	memcpy(a, s, split_at);
	struct json_object *o = json_tokener_parse_ex(tok, a, (int)split_at);
	enum json_tokener_error e1 = json_tokener_get_error(tok);
	if (o)
		json_object_put(o);

	size_t rest = strlen(s) - split_at;
	char *b = malloc(rest + 1);
	memcpy(b, s + split_at, rest);
	b[rest] = '\0';
	o = json_tokener_parse_ex(tok, b, (int)rest + 1);
	enum json_tokener_error e2 = json_tokener_get_error(tok);
	if (o)
		json_object_put(o);

	printf("split=%zu e1=%d e2=%d\n", split_at, e1, e2);
	json_tokener_free(tok);
	free(a);
	free(b);
}

int main(void)
{
	const char *vals[] = {"Infinity", "-Infinity", "NaN", "null", "true", "false"};
	for (size_t v = 0; v < sizeof(vals) / sizeof(vals[0]); v++)
	{
		printf("== %s ==\n", vals[v]);
		for (size_t i = 0; i <= strlen(vals[v]); i++)
			try_split(vals[v], i, 0);
	}
	puts("done");
	return 0;
}
