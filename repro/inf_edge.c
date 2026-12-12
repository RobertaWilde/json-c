#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

/* First chunk ends exactly when the parser enters json_tokener_state_inf. */
static void drive(const char *first, const char *second, size_t n2)
{
	size_t n1 = strlen(first);
	char *a = malloc(n1);
	memcpy(a, first, n1);
	struct json_tokener *t = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(t, a, (int)n1);
	enum json_tokener_error e1 = json_tokener_get_error(t);
	if (o)
		json_object_put(o);

	char *b = malloc(n2 ? n2 : 1);
	memcpy(b, second, n2);
	o = json_tokener_parse_ex(t, b, (int)n2);
	enum json_tokener_error e2 = json_tokener_get_error(t);
	if (o)
		json_object_put(o);

	/* NUL finalizer */
	char z = 0;
	o = json_tokener_parse_ex(t, &z, 1);
	enum json_tokener_error e3 = json_tokener_get_error(t);
	if (o)
		json_object_put(o);

	printf("first=%-10s e1=%d e2=%d e3=%d\n", first, e1, e2, e3);
	json_tokener_free(t);
	free(a);
	free(b);
}

int main(void)
{
	/* number state drops '-' into pb, then inf state reads "Infinity" */
	drive("-", "Infinity", 8);
	drive("-I", "nfinity", 7);
	drive("-In", "finity", 6);
	drive("-Inf", "inity", 5);
	drive("-Infi", "nity", 4);
	drive("-Infin", "ity", 3);
	drive("-Infini", "ty", 2);
	drive("-Infin", "it", 2);
	/* malformed second chunk */
	drive("-", "X", 1);
	drive("-I", "9", 1);
	return 0;
}
