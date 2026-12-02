// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/slab.h>
#include <linux/mutex.h>
#include <linux/wait.h>
#include <linux/poll.h>
#include <linux/workqueue.h>
#include <linux/uaccess.h>
#include <linux/debugfs.h>
#include <linux/kfifo.h>

static const char msg[] = "hello from kernel\n";

static unsigned int allocs, frees;

static DEFINE_MUTEX(turret_lock);
static DECLARE_WAIT_QUEUE_HEAD(turret_wq);

struct hello_ctx {
	char kbuf[64];
};

static int hello_open(struct inode *i, struct file *f)
{
	struct hello_ctx *ctx;

	ctx = kzalloc_obj(*ctx);
	if (!ctx)
		return -ENOMEM;

	allocs++;
	f->private_data = ctx;
	return 0;
}

static int hello_release(struct inode *i, struct file *f)
{
	frees++;
	kfree(f->private_data);
	return 0;
}

static ssize_t hello_read(struct file *f, char __user *buf,
						  size_t len, loff_t *off)
{
	size_t msg_len = sizeof(msg) - 1;
	size_t n;

	if (*off >= msg_len)
		return 0;

	n = min(len, msg_len - *off);

	if (copy_to_user(buf, msg + *off, n))
		return -EFAULT;

	*off += n;
	return n;
}

static ssize_t hello_write(struct file *f, const char __user *buf,
						   size_t len, loff_t *off)
{
	struct hello_ctx *ctx = f->private_data;
	size_t n = min(len, sizeof(ctx->kbuf) - 1);

	if (copy_from_user(ctx->kbuf, buf, n))
		return -EFAULT;

	ctx->kbuf[n] = '\0';
	pr_info("chardev: got '%s'\n", ctx->kbuf);
	return n;
}

#include "turret.h"

static u32 cur_angle;
static struct dentry *dbg_dir;
static uint heartbeat_ms = 2000;
module_param(heartbeat_ms, uint, 0444);
MODULE_PARM_DESC(heartbeat_ms, "Heartbeat timeout in ms (100..60000)");
static int armed;

static void hb_fn(struct work_struct *w)
{
	mutex_lock(&turret_lock);
	armed = 0;
	mutex_unlock(&turret_lock);
	pr_warn("turret: heartbeat lost, disarmed\n");
}
static DECLARE_DELAYED_WORK(hb_work, hb_fn);

static ssize_t armed_show(struct device *dev, struct device_attribute *attr,
						  char *buf)
{
	int v;

	mutex_lock(&turret_lock);
	v = armed;
	mutex_unlock(&turret_lock);
	return sysfs_emit(buf, "%d\n", v);
}
static DEVICE_ATTR_RO(armed);

static uint queue_size = 16;
module_param(queue_size, uint, 0444);
MODULE_PARM_DESC(queue_size, "Max commands in queue (1..1024)");
static DECLARE_KFIFO_PTR(cmd_fifo, int);
static atomic_t total_written = ATOMIC_INIT(0);
static atomic_t total_read = ATOMIC_INIT(0);
static atomic_t rejected = ATOMIC_INIT(0);

static ssize_t angle_show(struct device *dev, struct device_attribute *attr,
						  char *buf)
{
	return sysfs_emit(buf, "%u\n", cur_angle);
}

static ssize_t total_written_show(struct device *dev,
								  struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", atomic_read(&total_written));
}

static ssize_t total_read_show(struct device *dev,
							   struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", atomic_read(&total_read));
}

static ssize_t rejected_show(struct device *dev,
							 struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%d\n", atomic_read(&rejected));
}

static ssize_t count_show(struct device *dev,
						  struct device_attribute *attr, char *buf)
{
	return sysfs_emit(buf, "%u\n", kfifo_len(&cmd_fifo));
}

static DEVICE_ATTR_RO(total_written);
static DEVICE_ATTR_RO(total_read);
static DEVICE_ATTR_RO(rejected);
static DEVICE_ATTR_RO(count);

static struct attribute *stats_attrs[] = {
	&dev_attr_count.attr,
	&dev_attr_total_written.attr,
	&dev_attr_total_read.attr,
	&dev_attr_rejected.attr,
	&dev_attr_armed.attr,
	NULL,
};

static const struct attribute_group stats_group = {
	.attrs = stats_attrs,
};

static ssize_t angle_store(struct device *dev, struct device_attribute *attr,
						   const char *buf, size_t count)
{
	unsigned int v;
	int ret;

	ret = kstrtouint(buf, 10, &v);
	if (ret)
		return ret;
	if (v > 180)
		return -EINVAL;
	cur_angle = v;
	pr_info("turret: angle set via sysfs to %u\n", cur_angle);
	return count;
}

static DEVICE_ATTR_RW(angle);

static long turret_ioctl_locked(struct file *f, unsigned int cmd, unsigned long arg)
{
	int angle;
	int count;

	switch (cmd) {
	case TURRET_SET_ANGLE:
		/* copy the new angle from user space; bad address -> -EFAULT */
		if (copy_from_user(&angle, (int __user *)arg, sizeof(angle)))
			return -EFAULT;
		if (angle < 0 || angle > 180)
			return -EINVAL;
		cur_angle = angle;
		pr_info("turret: angle set to %u\n", cur_angle);
		return 0;
	case TURRET_GET_ANGLE:
		/* copy the current angle to user space; bad address -> -EFAULT */
		if (copy_to_user((int __user *)arg, &cur_angle, sizeof(cur_angle)))
			return -EFAULT;
		return 0;
	case TURRET_QUEUE_ANGLE:
		/* 1. copy the angle from user space; bad address -> -EFAULT */
		if (copy_from_user(&angle, (int __user *)arg, sizeof(angle)))
			return -EFAULT;
		/* 2. validate BEFORE touching the queue */
		if (angle < 0 || angle > 180)
			return -EINVAL;
		/* 3. queue it; full -> try again later */
		if (!kfifo_put(&cmd_fifo, angle)) {
			atomic_inc(&rejected);
			return -EAGAIN;
		}
		atomic_inc(&total_written);
		wake_up_interruptible(&turret_wq);
		return 0;
	case TURRET_COUNT:
		count = kfifo_len(&cmd_fifo);
		if (copy_to_user((int __user *)arg, &count, sizeof(count)))
			return -EFAULT;
		return 0;
	case TURRET_HEARTBEAT:
		armed = 1;
		mod_delayed_work(system_wq, &hb_work, msecs_to_jiffies(heartbeat_ms));
		return 0;
	case TURRET_CLEAR:
		kfifo_reset(&cmd_fifo);
		return 0;
	default:
		/* unknown command */
		return -ENOTTY;
	}
}

static long turret_next_angle(struct file *f, unsigned long arg)
{
	int angle;

	while (1) {
		mutex_lock(&turret_lock);
		if (kfifo_get(&cmd_fifo, &angle))
			break;      /* got one, keep the lock */
		mutex_unlock(&turret_lock);
		if (f->f_flags & O_NONBLOCK)
			return -EAGAIN;
		if (wait_event_interruptible(turret_wq, !kfifo_is_empty(&cmd_fifo)))
			return -ERESTARTSYS;
	}
	atomic_inc(&total_read);
	cur_angle = angle;
	mutex_unlock(&turret_lock);

	if (copy_to_user((int __user *)arg, &angle, sizeof(angle)))
		return -EFAULT;
	return 0;
}

static long turret_ioctl(struct file *f, unsigned int cmd, unsigned long arg)
{
	long ret;

	if (cmd == TURRET_NEXT_ANGLE)
		return turret_next_angle(f, arg);

	mutex_lock(&turret_lock);
	ret = turret_ioctl_locked(f, cmd, arg);
	mutex_unlock(&turret_lock);
	return ret;
}

static __poll_t turret_poll(struct file *f, poll_table *wait)
{
	__poll_t mask = 0;

	poll_wait(f, &turret_wq, wait);
	if (!kfifo_is_empty(&cmd_fifo))
		mask |= EPOLLIN | EPOLLRDNORM;
	return mask;
}

static const struct file_operations hello_fops = {
	.owner   = THIS_MODULE,
	.open    = hello_open,
	.release = hello_release,
	.unlocked_ioctl = turret_ioctl,
	.poll = turret_poll,
	.read    = hello_read,
	.write   = hello_write,
};

static struct miscdevice hello_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = "hello",
	.fops  = &hello_fops,
};

static int __init chardev_init(void)
{
	int ret;

	if (heartbeat_ms < 100 || heartbeat_ms > 60000)
		return -EINVAL;
	if (queue_size < 1 || queue_size > 1024)
		return -EINVAL;

	ret = kfifo_alloc(&cmd_fifo, queue_size, GFP_KERNEL);
	if (ret)
		return ret;

	allocs++;
	ret = misc_register(&hello_dev);
	if (ret)
		goto err_fifo;

	dbg_dir = debugfs_create_dir("turret", NULL);
	debugfs_create_u32("angle", 0444, dbg_dir, &cur_angle);

	ret = device_create_file(hello_dev.this_device, &dev_attr_angle);
	if (ret)
		goto err_misc;

	ret = sysfs_create_group(&hello_dev.this_device->kobj, &stats_group);
	if (ret)
		goto err_angle;

	pr_info("chardev: registered /dev/hello\n");
	return 0;

err_angle:
	device_remove_file(hello_dev.this_device, &dev_attr_angle);
err_misc:
	debugfs_remove_recursive(dbg_dir);
	misc_deregister(&hello_dev);
err_fifo:
	kfifo_free(&cmd_fifo);
	return ret;
}

static void __exit chardev_exit(void)
{
	cancel_delayed_work_sync(&hb_work);
	sysfs_remove_group(&hello_dev.this_device->kobj, &stats_group);
	device_remove_file(hello_dev.this_device, &dev_attr_angle);
	debugfs_remove_recursive(dbg_dir);
	misc_deregister(&hello_dev);
	kfifo_free(&cmd_fifo);
	frees++;
	pr_info("chardev: allocs=%u frees=%u\n", allocs, frees);
}

module_init(chardev_init);
module_exit(chardev_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("my first char device");
