#include <stdio.h>

static int is_palindrome(int value);

struct test_case {
    int input;
    int expected;
};

int main() {
    struct test_case test_cases[] = {
        {121, 1},
        {-121, 0},
        {10, 0},
        {12321, 1},
        {123321, 1},
        {12345, 0},
        {0, 1},
        {1001, 1},
        {1000021, 0}
    };
    int len = sizeof(test_cases) / sizeof(test_cases[0]);
    int passed = 0;
    for(int i = 0; i < len; i++) {
        int result = is_palindrome(test_cases[i].input);
        if (result == test_cases[i].expected) {
            printf("Test case %d passed: input=%d, expected=%d, result=%d\n", i + 1, test_cases[i].input, test_cases[i].expected, result);
            passed++;
        } else {
            printf("Test case %d failed: input=%d, expected=%d, result=%d\n", i + 1, test_cases[i].input, test_cases[i].expected, result);
        }
    }
    printf("测试结果 %d/%d 通过.\n", passed, len);
    return 0;
}


static int is_palindrome(int value) {
    int reversed_half = 0;

    if (value < 0 || (value != 0 && value % 10 == 0)) {
        return 0;
    }
    int tmp = value;
    while(tmp) {
        reversed_half = reversed_half * 10 + tmp % 10;
        tmp /= 10;
    }
    
    return value == reversed_half;
}