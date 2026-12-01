#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include "turret.h"

int main(void)
{
    int fd = open("/dev/hello", O_RDWR);
    int a;
    int n;

    if (fd < 0) {
        perror("open");
        return 1;
    }
    for (a = 10; a <= 30; a += 10) {
        if (ioctl(fd, TURRET_QUEUE_ANGLE, &a) < 0)
            perror("queue");
    }

    if (ioctl(fd, TURRET_COUNT, &n) < 0)
        perror("count");
    else
        printf("Success! the count is: %d\n", n);
    if (ioctl(fd, TURRET_CLEAR, NULL) < 0)
        perror("clear");
    if (ioctl(fd, TURRET_COUNT, &n) < 0)
        perror("count");
    else
        printf("After clear: %d\n", n);

    close(fd);
    return 0;
}
