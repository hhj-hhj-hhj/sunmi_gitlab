#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>
#include <stdio.h>
#include <unistd.h>

#define BUFFER_SIZE (128 * 1024)

int main(int argc, char *argv[]) {
    if(argc != 3) {
        printf("参数错误\n");
        return -1;
    }
    int src_fd = open(argv[1], O_RDONLY);
    if(src_fd < 0) {
        switch (errno) {
            case ENOENT:
                fprintf(stderr, "源文件打开错误：文件不存在 -> %s\n", argv[1]);
                break;
            case EACCES:
                fprintf(stderr, "源文件打开错误：权限不足 -> %s\n", argv[1]);
                break;
            case EISDIR:
                fprintf(stderr, "源文件打开错误：目标路径是一个目录而非文件 -> %s\n", argv[1]);
                break;
            default:
                perror("源文件打开错误");
                break;
        }
        return -1;
    }
    int dest_fd = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if(dest_fd < 0) {
        switch (errno) {
            case EISDIR:
                fprintf(stderr, "目标文件打开错误：目标路径是一个目录而非文件 -> %s\n", argv[2]);
                break;
            default:
                perror("目标文件打开错误");
                break;
        }
        return -1;
    }
    char buffer[BUFFER_SIZE];
    int bytes_read;
    while((bytes_read = read(src_fd, buffer, BUFFER_SIZE)) > 0) {
        int bytes_written = write(dest_fd, buffer, bytes_read);
        if(bytes_written < 0) {
            perror("write 失败");
            close(src_fd);
            close(dest_fd);
            return -1;
        }
    }
    if(bytes_read < 0) {
        perror("read 失败");
        close(src_fd);
        close(dest_fd);
        return -1;
    }
    close(src_fd);
    close(dest_fd);
    return 0;
}