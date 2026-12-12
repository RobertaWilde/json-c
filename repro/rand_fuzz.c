#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static uint64_t rng_state = 0x123456789abcdef0ULL;
static uint64_t xr(void)
{
	rng_state ^= rng_state << 13;
	rng_state ^= rng_state >> 7;
	rng_state ^= rng_state << 17;
	return rng_state;
}

static const char alphabet[] = "0123456789truefalsnul[],{}:\"'\\/ \n\t-IiNn.";

int main(void)
{
	char *p = malloc(256);
	for (int iter = 0; iter < 2000000; iter++)
	{
		size_t n = (size_t)(xr() % 64);
		for (size_t i = 0; i < n; i++)
			p[i] = alphabet[xr() % (sizeof(alphabet) - 1)];

		struct json_tokener *tok = json_tokener_new();
		struct json_object *obj = json_tokener_parse_ex(tok, p, (int)n);
		if (obj)
			json_object_put(obj);
		json_tokener_free(tok);

		/* Also exercise the NUL-terminated entry on the same bytes. */
		char *z = malloc(n + 1);
		memcpy(z, p, n);
		z[n] = '\0';
		obj = json_tokener_parse(z);
		if (obj)
			json_object_put(obj);
		free(z);
	}
	free(p);
	puts("fuzz done");
	return 0;
}
