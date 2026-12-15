#ifndef DS_WIREFRAME_H
#define DS_WIREFRAME_H

#include <windows.h>
#include "ds_world.h"

/* Screen anchors for visible features. A zeroed point is absent. */
typedef struct {
    POINT exits[DS_WORLD_MAX_EXITS];
    POINT inspect, lock;
} DsViewAnchors;

bool ds_wireframe_scene(HDC target, RECT area, const DsWorld *world, unsigned facing, int step, bool dark,
                        DsViewAnchors *anchors);

/* A bearing is measured in clockwise quarter turns. Only visible doors have a bearing. */
int ds_door_bearing(const DsWorld *world, unsigned exit_id);
bool ds_wireframe_walk(HDC target, RECT area, const DsWorld *world, double bearing, int step, bool dark,
                       unsigned exit_id, double approach);

/* Paint the current view with no mutation of world or simulation RNG. */
bool ds_wireframe_draw(HDC target, RECT area, const DsWorld *world, unsigned facing, int step, bool dark);

#endif
