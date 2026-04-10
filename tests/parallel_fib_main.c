/* Driver for the recursive parallel test. fib_test(N) computes the
 * Nth Fibonacci number with a deliberately slow leaf, exercising the
 * recursive divide-and-conquer parallel rewrite. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

extern long fib_test(long n);

int main(int argc, char **argv)
{
    long n = (argc > 1) ? atol(argv[1]) : 8;
    struct timespec t1, t2;
    clock_gettime(CLOCK_MONOTONIC, &t1);
    long r = fib_test(n);
    clock_gettime(CLOCK_MONOTONIC, &t2);
    double dt = (double)(t2.tv_sec - t1.tv_sec) +
                (double)(t2.tv_nsec - t1.tv_nsec) / 1e9;
    printf("fib_test(%ld) = %ld  (%.3f s)\n", n, r, dt);
    return 0;
}
