#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static uint64_t st = 777;
static uint64_t rnd(void)
{
	st ^= st << 13;
	st ^= st >> 7;
	st ^= st << 17;
	return st;
}
static const char alpha[] =
    "0123456789truefalsnul[],{}:\"'\\/-+ .\n\tIiNn";

static int parse_mode(const char *buf, size_t n, int mode, enum json_tokener_error *e)
{
	struct json_tokener *t = json_tokener_new();
	struct json_object *o;
	if (mode == 0) /* len=-1, NUL-terminated */
	{
		char *z = malloc(n + 1);
		memcpy(z, buf, n);
		z[n] = 0;
		o = json_tokener_parse_ex(t, z, -1);
		free(z);
	}
	else if (mode == 1) /* len=n+1, NUL included */
	{
		char *z = malloc(n + 1);
		memcpy(z, buf, n);
		z[n] = 0;
		o = json_tokener_parse_ex(t, z, (int)n + 1);
		free(z);
	}
	else /* len=n, no NUL */
	{
		char *p = malloc(n ? n : 1);
		memcpy(p, buf, n);
		o = json_tokener_parse_ex(t, p, (int)n);
		free(p);
	}
	*e = json_tokener_get_error(t);
	int ok = o != NULL;
	if (o)
		json_object_put(o);
	json_tokener_free(t);
	return ok;
}

int main(void)
{
	static char buf[128];
	long diffs = 0;
	for (int iter = 0; iter < 2000000; iter++)
	{
		size_t n = rnd() % 64;
		for (size_t i = 0; i < n; i++)
			buf[i] = alpha[rnd() % (sizeof(alpha) - 1)];
		enum json_tokener_error e0, e1, e2;
		int ok0 = parse_mode(buf, n, 0, &e0);
		int ok1 = parse_mode(buf, n, 1, &e1);
		int ok2 = parse_mode(buf, n, 2, &e2);
		if (ok0 != ok1 || e0 != e1)
		{
			printf("MODE0 vs MODE1 DIFF n=%zu e0=%d e1=%d data=", n, e0, e1);
			fwrite(buf, 1, n, stdout);
			putchar('\n');
			if (++diffs > 10)
				break;
		}
		(void)ok2;
		(void)e2;
	}
	printf("diffs=%ld\n", diffs);
	return 0;
}
