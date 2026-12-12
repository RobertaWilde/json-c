#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <json.h>
#include <json_tokener.h>

int main(void)
{
	long ps = sysconf(_SC_PAGESIZE);
	for (int iter = 0; iter < 3000; iter++)
	{
		size_t n = 0;
		size_t pages = (n / ps) + 2;
		char *base = mmap(NULL, pages * ps, PROT_READ | PROT_WRITE,
		                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (base == MAP_FAILED)
			abort();
		char *guard_end = base + pages * ps;
		mprotect(guard_end - ps, ps, PROT_NONE);
		char *buf = guard_end - ps - n; /* == guard_end - ps == base+ps */

		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, buf, (int)n);
		if (o)
			json_object_put(o);
		json_tokener_free(t);

		char *mapped_base = (char *)((uintptr_t)buf & ~(uintptr_t)(ps - 1));
		mprotect(mapped_base + (pages - 1) * ps, ps, PROT_READ | PROT_WRITE);
		if (mapped_base != base)
		{
			printf("MISMATCH iter=%d base=%p mapped_base=%p\n", iter, base,
			       mapped_base);
			return 2;
		}
		munmap(mapped_base, pages * ps);
	}
	puts("reuse ok");
	return 0;
}
