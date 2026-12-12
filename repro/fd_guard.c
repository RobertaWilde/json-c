#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <json.h>
#include <json_util.h>

int main(void)
{
	const char *docs[] = {"123",       "true",  "{\"a\":1.5}", "[1,2,3]",
	                      "\"str\"",   "null",  "NaN",         "-Infinity",
	                      "1.25e3",    "  42 ", "//c\n 7",     "1/*x*/"};
	for (size_t i = 0; i < sizeof(docs) / sizeof(docs[0]); i++)
	{
		const char *path = "/tmp/jc_fdguard.json";
		int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0600);
		write(fd, docs[i], strlen(docs[i]));
		lseek(fd, 0, SEEK_SET);
		struct json_object *o = json_object_from_fd(fd);
		printf("%-14s -> %s\n", docs[i],
		       o ? json_object_to_json_string(o) : "(rejected)");
		if (o)
			json_object_put(o);
		close(fd);
	}
	puts("fd guard done");
	return 0;
}
