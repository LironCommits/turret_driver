# SPDX-License-Identifier: GPL-2.0
#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0
import fcntl
import os
import struct
from multiprocessing import Pool


def ioc(d, t, nr, size):
    return d << 30 | size << 16 | t << 8 | nr << 0


T = ord('t')
TURRET_QUEUE_ANGLE = ioc(1, T, 3, 4)
TURRET_NEXT_ANGLE = ioc(2, T, 4, 4)


def queue(fd, angle):
    fcntl.ioctl(fd, TURRET_QUEUE_ANGLE, struct.pack("i", angle))


def next_angle(fd):
    buf = bytearray(4)
    fcntl.ioctl(fd, TURRET_NEXT_ANGLE, buf)
    return struct.unpack("i", buf)[0]


def read_stat(name):
    with open("/sys/class/misc/hello/" + name) as f:
        return int(f.read())


def worker(n):
    fd = os.open("/dev/hello", os.O_RDWR)
    ok = 0
    for _ in range(n):
        try:
            queue(fd, 10)
            ok += 1
        except OSError:
            pass
        try:
            next_angle(fd)
        except OSError:
            pass
    os.close(fd)
    return ok


def main():
    before = read_stat("total_written")
    with Pool(4) as p:
        results = p.map(worker, [50000] * 4)
    sent = sum(results)
    got = read_stat("total_written") - before
    print("successful QUEUE calls:", sent)
    print("driver total_written delta:", got)
    print("lost updates:", sent - got)


if __name__ == "__main__":
    main()
