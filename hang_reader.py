# SPDX-License-Identifier: GPL-2.0
import fcntl
import os


def ioc(d, t, nr, size):
    return d << 30 | size << 16 | t << 8 | nr


NEXT = ioc(2, ord('t'), 4, 4)

fd = os.open("/dev/hello", os.O_RDWR)
print("waiting for an angle...", flush=True)
fcntl.ioctl(fd, NEXT, bytearray(4))
print("got one")
