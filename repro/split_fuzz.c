#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static uint64_t st = 0x9e3779b97f4a7c15ULL;
static uint64_t rnd(void)
{
	st ^= st << 13;
	st ^= st >> 7;
	st ^= st << 17;
	return st;
}

static const char alpha[] =
    "0123456789truefalsnul[],{}:\"'\\/-+ . \n\tIiNn";

static void feed_split(const char *base, size_t n, int flags)
{
	/* random chunk boundaries, exact-size allocations, no NUL until the end */
	struct json_tokener *tok = json_tokener_new();
	if (flags)
		json_tokener_set_flags(tok, flags);
	size_t pos = 0;
	while (pos < n)
	{
		size_t take = 1 + (rnd() % (n - pos));
		char *chunk = malloc(take);
		memcpy(chunk, base + pos, take);
		struct json_object *o = json_tokener_parse_ex(tok, chunk, (int)take);
		if (o)
			json_object_put(o);
		enum json_tokener_error e = json_tokener_get_error(tok);
		free(chunk);
		if (e != json_tokener_continue)
			break;
		pos += take;
	}
	/* final NUL chunk like apps/json_parse does */
	struct json_object *o = json_tokener_parse_ex(tok, "", 1);
	if (o)
		json_object_put(o);
	json_tokener_free(tok);
}

int main(void)
{
	static char buf[128];
	int flagsets[] = {0, JSON_TOKENER_STRICT, JSON_TOKENER_VALIDATE_UTF8,
	                  JSON_TOKENER_STRICT | JSON_TOKENER_VALIDATE_UTF8};
	for (int iter = 0; iter < 3000000; iter++)
	{
		size_t n = rnd() % 48;
		for (size_t i = 0; i < n; i++)
			buf[i] = alpha[rnd() % (sizeof(alpha) - 1)];
		/* inject raw high bytes to exercise utf8 validator */
		if ((iter & 3) == 0 && n > 1)
			buf[rnd() % n] = (char)(0x80 + (rnd() % 128));
		int flags = flagsets[rnd() % 4];
		feed_split(buf, n, flags);
	}
	puts("split fuzz done");
	return 0;
}
