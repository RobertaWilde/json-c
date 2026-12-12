#include <stdio.h>
#include <time.h>

static volatile int g = 12345;

static double now_sec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(void)
{
	const long n = 200000000;
	volatile long sink = 0;
	double t0 = now_sec();
	for (long i = 0; i < n; i++)
		sink += __sync_add_and_fetch(&g, 0);
	double t1 = now_sec();
	printf("atomic add-fetch: %.1f ns/op\n", (t1 - t0) * 1e9 / n);

	t0 = now_sec();
	for (long i = 0; i < n; i++)
		sink += g;
	t1 = now_sec();
	printf("plain volatile:   %.1f ns/op\n", (t1 - t0) * 1e9 / n);
	return (int)(sink & 1);
}
