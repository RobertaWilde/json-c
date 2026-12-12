#include <stdio.h>
#include <json.h>
#include <string.h>
#include <json_tokener.h>

static void t(int depth, const char *s)
{
	struct json_tokener *tk = json_tokener_new_ex(depth);
	if (!tk)
	{
		printf("depth=%d alloc failed\n", depth);
		return;
	}
	struct json_object *o = json_tokener_parse_ex(tk, s, (int)strlen(s) + 1);
	printf("depth=%-3d %-14s err=%d %s\n", depth, s,
	       json_tokener_get_error(tk), o ? json_object_to_json_string(o) : "");
	if (o)
		json_object_put(o);
	json_tokener_free(tk);
}

int main(void)
{
	t(1, "[]");
	t(1, "[1]");
	t(1, "{}");
	t(1, "{\"a\":1}");
	t(1, "[[]]");
	t(2, "[[]]");
	t(2, "[[[]]]");
	t(32, "[[[1]]]");
	return 0;
}
