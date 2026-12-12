#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include <json.h>
#include <json_tokener.h>

/* For each prefix of each document, place it flush against a guard page
 * and parse it with an explicit (non-NUL) length. */
static void drive(const char *doc)
{
	long ps = sysconf(_SC_PAGESIZE);
	char *base = mmap(NULL, 2 * ps, PROT_READ | PROT_WRITE,
	                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	mprotect(base + ps, ps, PROT_NONE);
	size_t total = strlen(doc);

	for (size_t n = 0; n <= total; n++)
	{
		char *buf = base + ps - n;
		memcpy(buf, doc, n);
		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, buf, (int)n);
		if (o)
			json_object_put(o);
		json_tokener_free(t);
	}
	munmap(base, 2 * ps);
}

int main(void)
{
	const char *docs[] = {
	    "{\"alpha\":[1,2,{\"b\":true}],\"c\":null,\"d\":\"xy\\n\"}",
	    "[[[[[[[[12.5e-3]]]]]]]]",
	    "\"\\uD834\\uDD1E and \\u0041\"",
	    "/*c*/ 1 // tail\n , 2",
	    "-Infinity NaN Infinity true false",
	    "123456789012345678901234567890.123456",
	};
	for (size_t i = 0; i < sizeof(docs) / sizeof(docs[0]); i++)
		drive(docs[i]);
	puts("prefix guard done");
	return 0;
}
