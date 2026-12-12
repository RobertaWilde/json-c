#include <limits.h>
#include <stdio.h>

#include "printbuf.h"

static void t(const char *name, int offset, int len)
{
	struct printbuf *p = printbuf_new();
	printbuf_strappend(p, "abc");
	int rc = printbuf_memset(p, offset, 'x', len);
	printf("%-28s rc=%d bpos=%d size=%d buf=%s\n", name, rc, printbuf_length(p),
	       p->size, p->buf);
	printbuf_free(p);
}

int main(void)
{
	t("offset=-1 len=5", -1, 5);
	t("offset=0 len=0", 0, 0);
	t("offset=2 len=10", 2, 10);
	t("offset=100 len=1", 100, 1);
	t("negative len", 0, -1);
	t("overflow combo", INT_MAX / 2, INT_MAX / 2);
	t("overflow exact", INT_MAX - 10, 20);
	return 0;
}
