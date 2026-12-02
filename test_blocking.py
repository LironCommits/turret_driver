# SPDX-License-Identifier: GPL-2.0
import fcntl
import multiprocessing
import os
import struct
import time


def ioc(d, t, nr, size):
    return d << 30 | size << 16 | t << 8 | nr


QUEUE = ioc(1, ord('t'), 3, 4)
NEXT = ioc(2, ord('t'), 4, 4)


def reader():
    fd = os.open("/dev/hello", os.O_RDWR)
    t0 = time.time()
    buf = bytearray(4)
    fcntl.ioctl(fd, NEXT, buf)
    took = round(time.time() - t0, 2)
    print("reader got", struct.unpack("i", buf)[0], "after", took, "s")


def main():
    p = multiprocessing.Process(target=reader)
    p.start()
    time.sleep(1)
    fd = os.open("/dev/hello", os.O_RDWR)
    fcntl.ioctl(fd, QUEUE, struct.pack("i", 42))
    p.join()


if __name__ == '__main__':
    main()
