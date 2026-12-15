#ifndef DS_WIREFRAME_H
#define DS_WIREFRAME_H

#include <windows.h>
#include "ds_world.h"

/* Paint the current view with no mutation of world or simulation RNG. */
bool ds_wireframe_draw(HDC target, RECT area, const DsWorld *world, unsigned facing, int step, bool dark);

#endif
