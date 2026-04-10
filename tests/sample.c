#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int sum_to(int n) {
    int s = 0;
    for (int i = 1; i <= n; i++) s += i;
    return s;
}

static long fib(long n) {
    long a = 0, b = 1;
    for (long i = 0; i < n; i++) {
        long t = a + b;
        a = b;
        b = t;
    }
    return a;
}

static int max3(int a, int b, int c) {
    int m = a;
    if (b > m) m = b;
    if (c > m) m = c;
    return m;
}

static unsigned bitcount(unsigned x) {
    unsigned c = 0;
    while (x) { c += x & 1u; x >>= 1; }
    return c;
}

static int strcnt(const char *s, char ch) {
    int n = 0;
    while (*s) { if (*s == ch) n++; s++; }
    return n;
}

int main(int argc, char **argv) {
    (void)argv;
    int s = sum_to(100);
    long f = fib(20);
    int m = max3(7, 42, 13);
    unsigned b = bitcount(0xDEADBEEFu);
    int c = strcnt("the rain in spain", ' ');
    int d = sum_to(argc * 5);
    printf("sum=%d fib=%ld max=%d bits=%u spaces=%d argc_sum=%d\n",
           s, f, m, b, c, d);
    return 0;
}
