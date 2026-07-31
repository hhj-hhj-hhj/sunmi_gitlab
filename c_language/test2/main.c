#include <stddef.h>
#include <stdio.h>

struct work_t_1 {
    char sex;
    short salary;
    int height;
    long birthday;
    char name[10];
};

struct work_t_2 {
    long birthday;
    char sex;
    int height;
    short salary;
    char name[10];
};

struct work_aligned_1 {
    long birthday;
    char sex;
    int height;
    short salary;
    char name[10];
} __attribute__((aligned(1)));


int main() {
    printf("sizeof(struct work_t_1) = %zu\n", sizeof(struct work_t_1));
    printf("sizeof(struct work_t_2) = %zu\n", sizeof(struct work_t_2));
    printf("sizeof(struct work_aligned_1) = %zu\n", sizeof(struct work_aligned_1));
    return 0;
}
