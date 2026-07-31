#include <stdio.h>
#include <stdlib.h>

char *copy_file(const char *org_file);

int main() {
    const char *files[] = {
        "files/ABC.txt",
        "files/Hello.txt",
        "files/Test1.txt",
        "files/Test2.txt",
        "files/SUNMI.txt"
    };

    int count = sizeof(files) / sizeof(files[0]);

    for (int i = 0; i < count; ++i) {
        char *new_file = copy_file(files[i]);

        if (new_file != NULL) {
            printf("[PASS] %s -> %s\n", files[i], new_file);
            free(new_file);
        } else {
            printf("[FAIL] %s\n", files[i]);
        }
    }

    return 0;
}