#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

/* Mimic json_object_from_fd_ex: exact buffer of n bytes + a NUL, len = n+1. */
static uint64_t st = 0xdeadbeefcafef00dULL;
static uint64_t rnd(void)
{
	st ^= st << 13;
	st ^= st >> 7;
	st ^= st << 17;
	return st;
}

static const char alpha[] =
    "0123456789truefalsnul[],{}:\"'\\/-+ . \n\tIiNn";

int main(void)
{
	for (int iter = 0; iter < 3000000; iter++)
	{
		size_t n = rnd() % 48;
		char *buf = malloc(n + 1);
		for (size_t i = 0; i < n; i++)
			buf[i] = alpha[rnd() % (sizeof(alpha) - 1)];
		buf[n] = '\0';

		struct json_tokener *tok = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(tok, buf, (int)n + 1);
		if (o)
			json_object_put(o);
		json_tokener_free(tok);
		free(buf);
	}
	puts("nul fuzz done");
	return 0;
}
