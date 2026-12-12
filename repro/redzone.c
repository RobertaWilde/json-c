#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

/*
 * Allocate every input in its own page with the next page unmapped,
 * so a read of buf[len] on an exact-length input raises SIGSEGV.
 */
#include <sys/mman.h>
#include <unistd.h>

static char *guarded(const void *data, size_t n)
{
	long ps = sysconf(_SC_PAGESIZE);
	size_t pages = (n / ps) + 2;
	char *base = mmap(NULL, pages * ps, PROT_READ | PROT_WRITE,
	                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (base == MAP_FAILED)
	{
		perror("mmap");
		abort();
	}
	char *guard_end = base + pages * ps;
	/* leave the final page inaccessible, pack data at its start */
	if (mprotect(guard_end - ps, ps, PROT_NONE) != 0)
	{
		perror("mprotect");
		abort();
	}
	char *buf = guard_end - ps - n;
	memcpy(buf, data, n);
	return buf;
}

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
	static char tmp[256];
	long ps = sysconf(_SC_PAGESIZE);
	for (int iter = 0; iter < 1000000; iter++)
	{
		size_t n = rnd() % 200;
		for (size_t i = 0; i < n; i++)
		{
			if ((rnd() & 7) == 0)
				tmp[i] = (char)(0x80 + (rnd() % 128));
			else
				tmp[i] = alpha[rnd() % (sizeof(alpha) - 1)];
		}
		char *buf = guarded(tmp, n);
		size_t pages = (n / ps) + 2;
		/* buf is one page before the guard; region starts a page earlier */
		char *region = buf - ps;
		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, buf, (int)n);
		if (o)
			json_object_put(o);
		json_tokener_free(t);

		mprotect(region + (pages - 1) * ps, ps, PROT_READ | PROT_WRITE);
		munmap(region, pages * ps);
	}
	puts("redzone done");
	return 0;
}
