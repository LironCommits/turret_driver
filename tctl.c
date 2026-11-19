#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "turret.h"

int main(int argc, char *argv[])
{
    char *end;
    long v;
    int angle;
    int result = 0;
    int fd;

    if (argc < 2) {
        fprintf(stderr, "usage: %s <angle>\n", argv[0]);
        return 1;
    }
    v = strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0') {
        fprintf(stderr, "bad number: %s\n", argv[1]);
        return 1;
    }
    angle = (int)v;

    fd = open("/dev/hello", O_RDWR);
    if (fd < 0) {
        perror("open");
        return 1;
    }
    if (ioctl(fd, TURRET_SET_ANGLE, &angle) < 0) {
        perror("ioctl SET");
        close(fd);
        return 1;
    }
    if (ioctl(fd, TURRET_GET_ANGLE, &result) < 0) {
        perror("ioctl GET");
        close(fd);
        return 1;
    }
    printf("angle = %d\n", result);
    close(fd);
    return 0;
}
