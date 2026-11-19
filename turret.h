#ifndef TURRET_H
#define TURRET_H

#include <linux/ioctl.h>

#define TURRET_MAGIC     't'
#define TURRET_SET_ANGLE _IOW(TURRET_MAGIC, 1, int)
#define TURRET_GET_ANGLE _IOR(TURRET_MAGIC, 2, int)

#endif
