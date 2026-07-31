#include <stdint.h>
#include <stdio.h>

static int is_big_endian(void) {
    const unsigned int val = 1;
    if (*(char *)&val == 1) {
        return 0; // 小端
    } else {
        return 1; // 大端
    }
}

int main() {
    if (is_big_endian()) {
        printf("大端\n");
    } else {
        printf("小端\n");
    }
}

