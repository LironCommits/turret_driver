# SPDX-License-Identifier: GPL-2.0
import fcntl
import os
import select
import struct
import time


def ioc(d, t, nr, size):
    return d << 30 | size << 16 | t << 8 | nr


QUEUE = ioc(1, ord('t'), 3, 4)
NEXT = ioc(2, ord('t'), 4, 4)

fd = os.open("/dev/hello", os.O_RDWR)
p = select.poll()
p.register(fd, select.POLLIN)

t0 = time.time()
print("empty queue:", p.poll(2000), round(time.time() - t0, 1), "s")

fcntl.ioctl(fd, QUEUE, struct.pack("i", 42))
t0 = time.time()
print("after queue:", p.poll(2000), round(time.time() - t0, 1), "s")

buf = bytearray(4)
fcntl.ioctl(fd, NEXT, buf)
print("next:", struct.unpack("i", buf)[0])
