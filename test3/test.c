#include <stdio.h>

int is_narcissistic(int value) {
    int hundreds;
    int tens;
    int ones;

    if (value < 100 || value > 999) {
        return 0;
    }

    hundreds = value / 100;
    tens = (value / 10) % 10;
    ones = value % 10;

    return hundreds * hundreds * hundreds
         + tens * tens * tens
         + ones * ones * ones == value;
}

int main() {
    int test_cases[] = {153, 370, 371, 407, 100, 999, 123};
    int len = sizeof(test_cases) / sizeof(test_cases[0]);
    for (int i = 0; i < len; i++) {
        if (is_narcissistic(test_cases[i])) {
            printf("%d is a narcissistic number.\n", test_cases[i]);
        } else {
            printf("%d is not a narcissistic number.\n", test_cases[i]);
        }
    }
    return 0;
}