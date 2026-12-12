#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <json.h>
#include <json_tokener.h>

static double now_sec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(void)
{
	static const char *docs[] = {
	    "{\"alpha\":[1,2,{\"b\":true}],\"c\":null,\"d\":\"string value\"}",
	    "[[1,2],[3,[4,5]],{\"x\":\"y\",\"z\":1.25e3}]",
	    "{\"k\":{\"nested\":{\"deeper\":[\"s\",1.5,-2,true,\"\\u00e9\"]}}}",
	    "123456789012345678901234567890.123456789",
	    "[\"a string that is long enough to need a heap buffer\",\"another\",{\"k\":9}]",
	};
	const int iters = 300000;
	double start = now_sec();
	volatile long sink = 0;
	for (int i = 0; i < iters; i++)
	{
		const char *s = docs[i % 5];
		struct json_object *o = json_tokener_parse(s);
		if (o)
		{
			if (json_object_is_type(o, json_type_object))
				sink += (long)json_object_object_length(o);
			else if (json_object_is_type(o, json_type_array))
				sink += (long)json_object_array_length(o);
			else
				sink += (long)strlen(json_object_to_json_string(o));
			json_object_put(o);
		}
	}
	double elapsed = now_sec() - start;
	printf("parses=%d elapsed=%.4f sec rate=%.0f parse/s sink=%ld\n", iters,
	       elapsed, iters / elapsed, sink);
	return 0;
}
