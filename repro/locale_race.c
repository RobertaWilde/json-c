#include <locale.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static void *worker(void *arg)
{
	(void)arg;
	for (int i = 0; i < 100000; i++)
	{
		struct json_object *o = json_tokener_parse("3.14159");
		if (!o)
		{
			puts("parse failed");
			return (void *)1;
		}
		double d = json_object_get_double(o);
		if (d < 3.14 || d > 3.15)
		{
			printf("locale corruption: %.6f\n", d);
			json_object_put(o);
			return (void *)1;
		}
		json_object_put(o);
	}
	return NULL;
}

int main(void)
{
	/* A locale whose decimal separator is a comma would corrupt parsing
	 * if the per-parse C-numeric locale were not applied correctly. */
	if (setlocale(LC_ALL, "de_DE.UTF-8") == NULL)
		setlocale(LC_ALL, "C");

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
	puts(bad ? "LOCALE FAILURE" : "locale ok");
	return bad;
}
