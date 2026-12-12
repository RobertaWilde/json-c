#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static uint64_t st;
static uint64_t rnd(void)
{
	st ^= st << 13;
	st ^= st >> 7;
	st ^= st << 17;
	return st;
}

static const char alpha[] =
    "0123456789truefalsnul[],{}:\"'\\/-+ .\n\t\rIiNn";

int main(int argc, char **argv)
{
	st = argc > 1 ? strtoull(argv[1], NULL, 0) : 1;
	int mode = argc > 2 ? atoi(argv[2]) : 0;
	static char buf[256];
	int iters = argc > 3 ? atoi(argv[3]) : 200000;
	for (int iter = 0; iter < iters; iter++)
	{
		size_t n = rnd() % 80;
		for (size_t i = 0; i < n; i++)
			buf[i] = alpha[rnd() % (sizeof(alpha) - 1)];

		struct json_tokener *tok = json_tokener_new();
		if (mode == 1)
			json_tokener_set_flags(tok, JSON_TOKENER_STRICT);
		if (mode == 2)
			json_tokener_set_flags(tok, JSON_TOKENER_VALIDATE_UTF8);
		if (mode == 3)
			json_tokener_set_flags(tok,
			                       JSON_TOKENER_STRICT | JSON_TOKENER_VALIDATE_UTF8);

		struct json_object *o;
		if (mode >= 0)
		{
			/* explicit length without NUL (fuzzer/edge entry) */
			o = json_tokener_parse_ex(tok, buf, (int)n);
		}
		else
		{
			buf[n] = 0;
			o = json_tokener_parse(buf);
		}
		enum json_tokener_error e = json_tokener_get_error(tok);
		if (o)
		{
			const char *s = json_object_to_json_string(o);
			printf("%d|%d|%s|", (int)n, (int)e, s ? s : "(null)");
			fwrite(buf, 1, n, stdout);
			putchar('\n');
			json_object_put(o);
		}
		else
		{
			printf("%d|%d||", (int)n, (int)e);
			fwrite(buf, 1, n, stdout);
			putchar('\n');
		}
		json_tokener_free(tok);
	}
	return 0;
}
