# turret_driver

A Linux kernel module (misc character device `/dev/hello`) that controls the
aiming angle of a turret and queues aiming commands.

This is the first part of my real-life drone-buster turret project.

## Features

- Set / get the turret angle through `ioctl` (valid range 0-180, `-EINVAL` otherwise)
- Command queue (`kfifo`): queue an angle, take the next one (`-EAGAIN` when full or empty)
- `COUNT` and `CLEAR` ioctls for the queue
- Queue size set at load time with the `queue_size` module parameter (1-1024)
- sysfs: `angle` (read/write), `count`, `total_written`, `total_read`, `rejected`
- debugfs: read-only `angle`
- Tests in C and Python, `checkpatch` clean, allocation/free counters printed on unload

## Build and load

```
make
sudo insmod chardev.ko queue_size=16   # 16 is the default
sudo rmmod chardev
```

`/dev/hello` is root-only, so run the test programs with `sudo`.

## Tests

Load the module with a small queue so the "queue full" case can be tested:

```
sudo insmod chardev.ko queue_size=4
gcc -o tcount tcount.c
sudo ./tcount
sudo python3 test_turret.py
```

## License

GPL-2.0
