#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "turret.h"

int main(void)
{
    int fd = open("/dev/hello", O_RDWR);
    int a;
    int i;

    if (fd < 0) {
        perror("open");
        return 1;
    }
    for (a = 10; a <= 90; a += 10) {
        if (ioctl(fd, TURRET_QUEUE_ANGLE, &a) < 0)
            perror("queue");
    }
    for (i = 0; i < 4; i++) {
        int next = -1;

        if (ioctl(fd, TURRET_NEXT_ANGLE, &next) < 0)
            perror("next");
        else
            printf("next = %d\n", next);
    }
    close(fd);
    return 0;
}
