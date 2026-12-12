#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

/* Allocate an exact-size buffer so ASan catches any read at buf[len]. */
static char *exact_buf(const char *s)
{
	size_t n = strlen(s);
	char *p = malloc(n);
	assert(p);
	memcpy(p, s, n);
	return p;
}

static int run_case(const char *name, const char *s)
{
	struct json_tokener *tok = json_tokener_new();
	char *buf = exact_buf(s);
	size_t n = strlen(s);

	/* Edge entry: explicit length, no NUL terminator in the buffer. */
	struct json_object *obj = json_tokener_parse_ex(tok, buf, (int)n);
	enum json_tokener_error err = json_tokener_get_error(tok);

	if (obj)
		json_object_put(obj);
	json_tokener_free(tok);
	free(buf);

	printf("%-28s -> err=%d\n", name, err);
	return 0;
}

int main(void)
{
	run_case("plain number", "123");
	run_case("negative number", "-42");
	run_case("plain string", "\"abc\"");
	run_case("string escape", "\"ab\\n\"");
	run_case("unicode escape", "\"\\u0041\"");
	run_case("keyword true", "true");
	run_case("keyword false", "false");
	run_case("keyword null", "null");
	run_case("keyword Infinity", "Infinity");
	run_case("negative Infinity", "-Infinity");
	run_case("keyword NaN", "NaN");
	run_case("array", "[1,2,3]");
	run_case("object", "{\"a\":1}");
	run_case("ws after number", "123 ");
	run_case("comment", "1//x\n");
	run_case("block comment", "1/*x*/");
	run_case("trunc unicode", "\"\\u004");
	run_case("trunc string", "\"abc");
	printf("done\n");
	return 0;
}
