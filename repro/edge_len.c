#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <json.h>
#include <json_tokener.h>

static void call(const char *label, const char *buf, int len)
{
	struct json_tokener *t = json_tokener_new();
	struct json_object *o = json_tokener_parse_ex(t, buf, len);
	printf("%-22s err=%d end=%zu\n", label, json_tokener_get_error(t),
	       json_tokener_get_parse_end(t));
	if (o)
		json_object_put(o);
	json_tokener_free(t);
}

int main(void)
{
	char *p = malloc(4);
	memcpy(p, "123", 3);
	p[3] = '\0';

	call("len=0 nonempty", p, 0);
	call("len=0 null ptr", NULL, 0);
	call("len=-1", p, -1);
	call("len=-2", p, -2);
	call("len=INT_MIN-ish", p, -2147483648);
	call("len=3 no NUL", p, 3);
	call("len=4 with NUL", p, 4);

	/* NULL with len=-1 would crash on strlen; check documented behavior only */
	free(p);
	return 0;
}
