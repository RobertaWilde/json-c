#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

#include <json.h>
#include <json_tokener.h>

int main(void)
{
	long ps = sysconf(_SC_PAGESIZE);
	char *base = mmap(NULL, 2 * ps, PROT_READ | PROT_WRITE,
	                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	mprotect(base + ps, ps, PROT_NONE);
	char *buf = base + ps; /* zero-length buffer right at the guard page */

	struct json_tokener *t = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(t, buf, 0);
	printf("err=%d end=%zu\n", json_tokener_get_error(t),
	       json_tokener_get_parse_end(t));
	if (o)
		json_object_put(o);
	json_tokener_free(t);
	munmap(base, 2 * ps);
	puts("survived");
	return 0;
}
