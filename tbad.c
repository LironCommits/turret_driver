#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "turret.h"

int main(void)
{
    int fd = open("/dev/hello", O_RDWR);

    if (fd < 0) {
        perror("open");
        return 1;
    }
    if (ioctl(fd, TURRET_SET_ANGLE, NULL) < 0)
        perror("SET with NULL");
    if (ioctl(fd, _IO(TURRET_MAGIC, 99)) < 0)
        perror("unknown cmd 99");
    close(fd);
    return 0;
}
