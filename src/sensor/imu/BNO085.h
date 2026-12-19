#ifndef SLIMENRF_SENSOR_BNO085_H
#define SLIMENRF_SENSOR_BNO085_H

#include <stdbool.h>

int bno085_init(void);
void bno085_shutdown(void);
bool bno085_read(float quat[4], float accel[3]);

#endif
