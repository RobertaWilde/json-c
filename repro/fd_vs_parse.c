#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <json.h>
#include <json_tokener.h>
#include <json_util.h>

static void check(const char *doc)
{
	struct json_object *a = json_tokener_parse(doc);

	const char *path = "/tmp/jc_cmp.json";
	int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0600);
	write(fd, doc, strlen(doc));
	lseek(fd, 0, SEEK_SET);
	struct json_object *b = json_object_from_fd(fd);
	close(fd);

	const char *sa = a ? json_object_to_json_string(a) : "(null)";
	const char *sb = b ? json_object_to_json_string(b) : "(null)";
	int same = (a == NULL && b == NULL) || (a && b && strcmp(sa, sb) == 0);
	printf("%-16s parse=%-14s fd=%-14s %s\n", doc, sa, sb, same ? "MATCH" : "DIFFER");
	if (a)
		json_object_put(a);
	if (b)
		json_object_put(b);
}

int main(void)
{
	const char *docs[] = {"123", "true", "null", "1.5", "\"s\"", "[1,2]",
	                      "{\"a\":1}", "NaN", "-Infinity", "  42  "};
	for (size_t i = 0; i < sizeof(docs) / sizeof(docs[0]); i++)
		check(docs[i]);
	return 0;
}
