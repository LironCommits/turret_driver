# SPDX-License-Identifier: GPL-2.0
import fcntl
import os
import time


def ioc(d, t, nr, size):
    return d << 30 | size << 16 | t << 8 | nr


HB = ioc(0, ord('t'), 7, 0)


def armed():
    with open("/sys/class/misc/hello/armed") as f:
        return f.read().strip()


fd = os.open("/dev/hello", os.O_RDWR | os.O_NONBLOCK)
print("start:", armed())
fcntl.ioctl(fd, HB, 0)
print("after 1st heartbeat:", armed())
time.sleep(0.6)
fcntl.ioctl(fd, HB, 0)
time.sleep(0.6)
print("0.6 s after 2nd heartbeat:", armed())
time.sleep(0.8)
print("1.4 s after 2nd heartbeat:", armed())
