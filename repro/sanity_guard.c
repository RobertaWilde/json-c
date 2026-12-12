#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>

int main(void)
{
	long ps = sysconf(_SC_PAGESIZE);
	char *base = mmap(NULL, 2 * ps, PROT_READ | PROT_WRITE,
	                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	mprotect(base + ps, ps, PROT_NONE);
	base[ps - 1] = 'a';
	printf("last byte ok: %c\n", base[ps - 1]);
	volatile char x = base[ps]; /* must crash */
	(void)x;
	puts("should not reach");
	return 0;
}
