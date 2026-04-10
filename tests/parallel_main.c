/* Driver for the parallel-rewrite test. Calls run_pair (defined in
 * tests/parallel.s) and reports the result and elapsed wall time. */
#include <stdio.h>
#include <time.h>

extern long run_pair(void);

int main(void)
{
    struct timespec t1, t2;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    long r = run_pair();
    clock_gettime(CLOCK_MONOTONIC, &t2);
    double dt = (double)(t2.tv_sec - t1.tv_sec) +
                (double)(t2.tv_nsec - t1.tv_nsec) / 1e9;
    printf("run_pair = %ld  (%.3f s)\n", r, dt);
    return 0;
}
