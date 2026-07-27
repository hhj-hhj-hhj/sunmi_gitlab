#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *copy_file(const char *org_file) {
    if (org_file == NULL) {
        return NULL;
    }

    const char *filename_separator = strrchr(org_file, '/');
    if (filename_separator == NULL) {
        return NULL;
    }

    const char *dir_start = filename_separator;
    while (dir_start > org_file && dir_start[-1] != '/') {
        --dir_start;
    }

    size_t prefix_len = (size_t)(dir_start - org_file);

    /* 原路径长度 + "new_" + '\0' */
    char *new_file = malloc(strlen(org_file) + 5);
    if (new_file == NULL) {
        return NULL;
    }

    /* 给文件名前一级目录添加 new_ */
    memcpy(new_file, org_file, prefix_len);
    sprintf(new_file + prefix_len, "new_%s", dir_start);

    /* 文件名改成小写 */
    char *new_filename = strrchr(new_file, '/') + 1;
    for (char *p = new_filename; *p; ++p) {
        *p = (char)tolower((unsigned char)*p);
    }

    FILE *src = fopen(org_file, "r");
    if (src == NULL) {
        perror("fopen source");
        free(new_file);
        return NULL;
    }

    FILE *dst = fopen(new_file, "w");
    if (dst == NULL) {
        perror("fopen destination");
        fclose(src);
        free(new_file);
        return NULL;
    }

    char ch;
    while ((ch = fgetc(src)) != EOF) {
        fputc(tolower((char)ch), dst);
    }

    fclose(src);
    fclose(dst);

    return new_file;
}