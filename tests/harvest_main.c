#include <stdio.h>
extern long harvest_demo(long rdi, long rsi, long rdx, long rcx, long r8, long r9);
int main(void) {
    long r = harvest_demo(1, 2, 3, 4, 5, 6);
    printf("harvest_demo = %ld\n", r);
    return 0;
}
