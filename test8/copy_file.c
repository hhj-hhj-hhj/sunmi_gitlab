#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

char *copy_file(const char *org_file) {
    if (org_file == NULL) {
        return NULL;
    }

    const char *filename = strrchr(org_file, '/');
    filename = filename == NULL ? org_file : filename + 1;

    size_t dir_len = (size_t)(filename - org_file);

    /* 原路径长度 + "new_" + '\0' */
    char *new_file = malloc(strlen(org_file) + 5);
    if (new_file == NULL) {
        return NULL;
    }

    /* 目录不变，文件名前添加 new_ */
    memcpy(new_file, org_file, dir_len);
    sprintf(new_file + dir_len, "new_%s", filename);
    /* 文件名也改成小写 */
    for (char *p = new_file + dir_len; *p; ++p) {
        *p = tolower((unsigned char)*p);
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