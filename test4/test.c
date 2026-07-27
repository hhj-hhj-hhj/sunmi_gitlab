#include <stdio.h>
#include <stdlib.h>

#define ADD(a, b) ((a) + (b))

struct test_case {
    int a;
    int b;
    int expected;
};

int main() {
    struct test_case test_cases[10];
    for (int i = 0; i < 10; i++) {
        test_cases[i].a = rand() % 1000;
        test_cases[i].b = rand() % 1000;
        test_cases[i].expected = test_cases[i].a + test_cases[i].b;
    }

    for (int i = 0; i < 10; i++) {
        int result = ADD(test_cases[i].a, test_cases[i].b);
        if (result == test_cases[i].expected) {
            printf("Test case %d passed. ADD(%d, %d) = %d\n", i + 1, test_cases[i].a, test_cases[i].b, result);
        } else {
            printf("Test case %d failed: %d + %d = %d (expected %d)\n",
                   i + 1, test_cases[i].a, test_cases[i].b, result, test_cases[i].expected);
        }
    }
}


