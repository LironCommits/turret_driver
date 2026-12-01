#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
import fcntl
import os
import struct


def ioc(d, t, nr, size):
    return d << 30 | size << 16 | t << 8 | nr << 0


T = ord('t')
TURRET_QUEUE_ANGLE = ioc(1, T, 3, 4)
TURRET_NEXT_ANGLE = ioc(2, T, 4, 4)
TURRET_COUNT = ioc(2, T, 5, 4)
TURRET_CLEAR = ioc(0, T, 6, 0)


def queue(fd, angle):
    fcntl.ioctl(fd, TURRET_QUEUE_ANGLE, struct.pack("i", angle))


def next_angle(fd):
    buf = bytearray(4)
    fcntl.ioctl(fd, TURRET_NEXT_ANGLE, buf)
    return struct.unpack("i", buf)[0]


def count(fd):
    buf = bytearray(4)
    fcntl.ioctl(fd, TURRET_COUNT, buf)
    return struct.unpack("i", buf)[0]


def main():
    fd = os.open("/dev/hello", os.O_RDWR)
    fcntl.ioctl(fd, TURRET_CLEAR)
    for a in (10, 20, 30):
        queue(fd, a)
    assert count(fd) == 3, "count after 3 queued"
    assert next_angle(fd) == 10, "FIFO order"
    fcntl.ioctl(fd, TURRET_CLEAR)
    assert count(fd) == 0, "count after clear"
    os.close(fd)
    print("PASS")


main()
