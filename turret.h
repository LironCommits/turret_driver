#ifndef TURRET_H
#define TURRET_H

#include <linux/ioctl.h>

#define TURRET_MAGIC     't'
#define TURRET_SET_ANGLE _IOW(TURRET_MAGIC, 1, int)
#define TURRET_GET_ANGLE _IOR(TURRET_MAGIC, 2, int)

#define TURRET_QUEUE_ANGLE _IOW(TURRET_MAGIC, 3, int)
#define TURRET_NEXT_ANGLE  _IOR(TURRET_MAGIC, 4, int)

#define TURRET_COUNT _IOR(TURRET_MAGIC, 5, int)
#define TURRET_CLEAR _IO(TURRET_MAGIC, 6)
#endif
