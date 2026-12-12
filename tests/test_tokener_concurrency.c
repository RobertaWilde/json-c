#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "json.h"
#include "json_tokener.h"

/*
 * Regression test for the data races on the lazily-initialized, process-wide
 * state touched by every json_tokener_parse_ex() call:
 *   - the C numeric locale in json_tokener.c
 *   - the per-link-hash randomization seed in linkhash.c
 *
 * Every thread creates and destroys its own tokener, so the only shared
 * state is exactly that one-time initialization.  Run the resulting binary
 * under ThreadSanitizer to verify the initialization is race-free; without a
 * sanitizer the test still asserts that concurrent parsing stays correct.
 */

#define NUM_THREADS 8
#define ITERATIONS 50000

static const char *documents[] = {
    "{\"a\":[1,2,{\"b\":true}],\"c\":null}",
    "[[1,2],[3,[4,5]],{\"x\":\"y\"}]",
    "123456789012345678901234567890.123456",
    "\"a string long enough to need a heap buffer\"",
    "3.141592653589793",
    "-Infinity",
};

static void *parse_worker(void *arg)
{
	(void)arg;
	for (int i = 0; i < ITERATIONS; i++)
	{
		const char *doc = documents[i % (sizeof(documents) / sizeof(documents[0]))];
		struct json_tokener *tok = json_tokener_new();
		assert(tok != NULL);

		/* Include the terminating NUL in the length, as the public
		 * json_tokener_parse_ex() contract requires at end of input. */
		struct json_object *obj =
		    json_tokener_parse_ex(tok, doc, (int)strlen(doc) + 1);
		if (obj == NULL)
		{
			fprintf(stderr, "unexpected parse failure: %s\n",
			        json_tokener_error_desc(json_tokener_get_error(tok)));
			json_tokener_free(tok);
			return (void *)1;
		}

		const char *serialized = json_object_to_json_string(obj);
		assert(serialized != NULL);
		json_object_put(obj);
		json_tokener_free(tok);
	}
	return NULL;
}

int main(void)
{
	pthread_t threads[NUM_THREADS];
	int failures = 0;

	for (int i = 0; i < NUM_THREADS; i++)
	{
		int rc = pthread_create(&threads[i], NULL, parse_worker, NULL);
		assert(rc == 0);
	}
	for (int i = 0; i < NUM_THREADS; i++)
	{
		void *result = NULL;
		int rc = pthread_join(threads[i], &result);
		assert(rc == 0);
		if (result != NULL)
			failures++;
	}

	if (failures)
	{
		printf("FAIL: %d worker thread(s) reported errors\n", failures);
		return 1;
	}
	printf("PASS: %d threads x %d concurrent parses\n", NUM_THREADS, ITERATIONS);
	return 0;
}
