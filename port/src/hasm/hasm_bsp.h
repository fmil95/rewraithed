#ifndef REWRAITHED_HASM_BSP_H
#define REWRAITHED_HASM_BSP_H

#include "common.h"

/* Can the camera see any of the sphere? */
int hasm_sphere_in_view(const Position *centre, int radius, const CameraCore *camera);

#endif
