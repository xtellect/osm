#include <stdio.h>
extern long pick_max(long a, long b);
int main(void) {
    printf("pick_max(3, 7) = %ld\n", pick_max(3, 7));
    printf("pick_max(9, 2) = %ld\n", pick_max(9, 2));
    printf("pick_max(-5, 5) = %ld\n", pick_max(-5, 5));
    return 0;
}
