#ifndef DS_WIREFRAME_H
#define DS_WIREFRAME_H

#include <windows.h>
#include "ds_world.h"

/* Distinct portal markings and compass points share the cardinal colors. */
static inline COLORREF ds_cardinal_color(unsigned bearing, bool dark) {
    static const COLORREF colors[2][4] = {
        {RGB(43, 94, 160), RGB(39, 122, 75), RGB(167, 57, 58), RGB(147, 93, 20)},
        {RGB(108, 174, 246), RGB(103, 203, 132), RGB(249, 125, 120), RGB(245, 186, 87)}};
    return colors[dark][bearing & 3];
}

/* The drawing and the type share the same paper and printing ink. */
#define DS_PAPER_DAY RGB(253,250,244)
#define DS_INK_DAY RGB(44,34,26)
#define DS_PAPER_NIGHT RGB(25,34,45)
#define DS_INK_NIGHT RGB(250,246,234)

/* Screen anchors for visible features. A zeroed point is absent. */
typedef struct {
    POINT exits[DS_WORLD_MAX_EXITS];
    POINT inspect, lock;
} DsViewAnchors;

void ds_resolve_2x(uint32_t *pixels, int width, int height);
void ds_view_close(void);

bool ds_wireframe_scene(HDC target, RECT area, const DsWorld *world, unsigned facing, int x, int y, bool dark,
                        DsViewAnchors *anchors);

/* A bearing is measured in clockwise quarter turns. Only visible doors have a bearing. */
int ds_door_bearing(const DsWorld *world, unsigned exit_id);
bool ds_wireframe_walk(HDC target, RECT area, const DsWorld *world, double bearing, int x, int y, bool dark,
                       unsigned exit_id, double approach);

/* Paint the current view with no mutation of world or simulation RNG. */
bool ds_wireframe_draw(HDC target, RECT area, const DsWorld *world, unsigned facing, int x, int y, bool dark);

#endif
