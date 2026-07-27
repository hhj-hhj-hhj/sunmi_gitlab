#include "sort.h"
#include <stdio.h>

static int arrays_equal(const int *left, const int *right, int len) {
    for (int i = 0; i < len; ++i) {
        if (left[i] != right[i]) {
            return 0;
        }
    }
    return 1;
}

static int run_case(const char *name, int *input, const int *expected, int len) {
    int passed;

    sort(input, len);
    passed = arrays_equal(input, expected, len);
    printf("[%s] %s\n", passed ? "PASS" : "FAIL", name);
    return !passed;
}

int main() {
    int failed = 0;
    int test_case1[] = {5, 1, 4, 2, 8};
    const int expected1[] = {1, 2, 4, 5, 8};
    int test_case2[] = {1, 2, 3, 4};
    const int expected2[] = {1, 2, 3, 4};
    int test_case3[] = {5, 4, 3, 2, 1};
    const int expected3[] = {1, 2, 3, 4, 5};
    int test_case4[] = {3, -1, 3, 0, -1};
    const int expected4[] = {-1, -1, 0, 3, 3};
    int test_case5[] = {42};
    const int expected5[] = {42};

    failed += run_case("初始乱序", test_case1, expected1, 5);
    failed += run_case("初始有序", test_case2, expected2, 4);
    failed += run_case("初始逆序", test_case3, expected3, 5);
    failed += run_case("带重复值", test_case4, expected4, 5);
    failed += run_case("单个元素", test_case5, expected5, 1);
    sort(NULL, 0);
    printf("[PASS] 长度为 0 时不访问数组\n");

    printf("测试结果：5 项，%d 项失败\n", failed);
    return failed == 0 ? 0 : 1;
}
