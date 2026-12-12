#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <json.h>
#include <json_util.h>

static void try_file(const char *name, const char *data, size_t n)
{
	int fd = open(name, O_RDWR | O_CREAT | O_TRUNC, 0600);
	write(fd, data, n);
	lseek(fd, 0, SEEK_SET);
	struct json_object *o = json_object_from_fd(fd);
	printf("%-14zu bytes -> %s err=%s\n", n, o ? json_object_to_json_string(o) : "(null)",
	       json_util_get_last_err() ? json_util_get_last_err() : "none");
	if (o)
		json_object_put(o);
	close(fd);
}

int main(void)
{
	try_file("/tmp/jc_empty", "", 0);
	try_file("/tmp/jc_nul", "\0", 1);
	try_file("/tmp/jc_n", "123", 3);
	try_file("/tmp/jc_nn", "123\0", 4);
	try_file("/tmp/jc_nnn", "123\0\0", 5);
	try_file("/tmp/jc_t", "true", 4);
	try_file("/tmp/jc_arr", "[]", 2);
	try_file("/tmp/jc_bad", "{", 1);
	return 0;
}
