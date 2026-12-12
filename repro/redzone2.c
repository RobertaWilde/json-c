#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <json.h>
#include <json_tokener.h>

static uint64_t st = 0xabcdef0123456789ULL;
static uint64_t rnd(void)
{
	st ^= st << 13;
	st ^= st >> 7;
	st ^= st << 17;
	return st;
}

static const char alpha[] =
    "0123456789truefalsnul[],{}:\"'\\/-+ .\n\tIiNn";

int main(void)
{
	long ps = sysconf(_SC_PAGESIZE);
	/* Two pages: data page followed by an inaccessible guard page. */
	char *base = mmap(NULL, 2 * ps, PROT_READ | PROT_WRITE,
	                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (mprotect(base + ps, ps, PROT_NONE) != 0)
	{
		perror("mprotect");
		return 1;
	}

	for (int iter = 0; iter < 5000000; iter++)
	{
		size_t n = rnd() % ((size_t)ps + 1);
		char *buf = base + ps - n; /* data ends exactly at the guard */
		for (size_t i = 0; i < n; i++)
		{
			if ((rnd() & 7) == 0)
				buf[i] = (char)(0x80 + (rnd() % 128));
			else
				buf[i] = alpha[rnd() % (sizeof(alpha) - 1)];
		}
		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, buf, (int)n);
		if (o)
			json_object_put(o);
		json_tokener_free(t);
	}
	puts("redzone2 done");
	return 0;
}
