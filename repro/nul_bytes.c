#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static void t(const char *name, const char *b, size_t n)
{
	char *p = malloc(n ? n : 1);
	memcpy(p, b, n);
	struct json_tokener *tk = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(tk, p, (int)n);
	printf("%-26s err=%d end=%zu\n", name, json_tokener_get_error(tk),
	       json_tokener_get_parse_end(tk));
	if (o)
		json_object_put(o);
	json_tokener_free(tk);

	/* same bytes, NUL-terminated entry */
	char *z = malloc(n + 1);
	memcpy(z, b, n);
	z[n] = 0;
	enum json_tokener_error e;
	o = json_tokener_parse_verbose(z, &e);
	printf("%-26s parse err=%d %s\n", name, e, o ? json_object_to_json_string(o) : "");
	if (o)
		json_object_put(o);
	free(p);
	free(z);
}

int main(void)
{
	t("embedded NUL in str", "\"a\0b\"", 5);
	t("NUL then junk", "\0xxxx", 5);
	t("NUL only", "\0", 1);
	t("1 NUL 2", "1\0002", 3);
	t("NUL in array", "[\0]", 3);
	t("NUL in object", "{\0}", 3);
	t("esc then NUL", "\"\\n\0\"", 5);
	return 0;
}
