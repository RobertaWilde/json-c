#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static void *worker(void *arg)
{
	(void)arg;
	const char *docs[] = {"123.456", "[1,2,3]", "{\"a\":1.5}", "true",
	                      "\"hello\"", "null", "1e10", "-0.25"};
	for (int i = 0; i < 200000; i++)
	{
		const char *s = docs[i % 8];
		struct json_tokener *t = json_tokener_new();
		struct json_object *o = json_tokener_parse_ex(t, s, (int)strlen(s) + 1);
		if (o)
		{
			const char *out = json_object_to_json_string(o);
			if (!out)
			{
				puts("bad serialize");
				pthread_exit((void *)1);
			}
			json_object_put(o);
		}
		json_tokener_free(t);
	}
	return NULL;
}

int main(void)
{
	enum
	{
		N = 8
	};
	pthread_t th[N];
	for (int i = 0; i < N; i++)
		pthread_create(&th[i], NULL, worker, NULL);
	int bad = 0;
	for (int i = 0; i < N; i++)
	{
		void *r;
		pthread_join(th[i], &r);
		if (r)
			bad++;
	}
	puts(bad ? "RACE/ERROR" : "race done");
	return bad;
}
