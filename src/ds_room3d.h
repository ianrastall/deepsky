#ifndef DS_ROOM3D_H
#define DS_ROOM3D_H
#include "ds_wireframe.h"

/* The Win32 UI thread owns the rendering context. */
bool ds_room3d_draw(HDC target, RECT area, const DsWorld *w, double bearing, int x, int y, bool dark,
                    DsViewAnchors *anchors, unsigned exit_id, double approach);
void ds_room3d_close(void);
#endif
