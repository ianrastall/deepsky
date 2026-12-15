/* ds_hud_win32.h — DeepSky v3 Live Rulebook HUD Bound to DsWorld (C17, Win11 x64) */
#ifndef DS_HUD_WIN32_H
#define DS_HUD_WIN32_H

#include "ds_world.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DS_HUD_MAX_HITS 160u

enum DsLeftTab {
    DS_LTAB_SCENE = 0, DS_LTAB_VIEW = 1, DS_LTAB_EXHIBIT = 2, DS_LTAB_WAYS = 3
};

enum DsRightPage {
    DS_RPAGE_RECORD = 0, DS_RPAGE_CHAR = 1, DS_RPAGE_MAP = 2,
    DS_RPAGE_GAZETTEER = 3, DS_RPAGE_HULL = 4, DS_RPAGE_MODULES = 5
};

enum DsHitKind {
    DS_HIT_NONE = 0,
    DS_HIT_HERO,
    DS_HIT_BREADCRUMB,
    DS_HIT_LEFT_TAB,
    DS_HIT_RIGHT_PAGE,
    DS_HIT_RAIL_SEC,
    DS_HIT_SUB_FILTER,
    DS_HIT_ACTION,
    DS_HIT_EXIT,
    DS_HIT_SAVE_BTN,
    DS_HIT_RANDOM_BTN,
    DS_HIT_REFUEL,
    DS_HIT_PORT,
    DS_HIT_EXPAND,
    DS_HIT_MAP_LEVEL,
    DS_HIT_MAP_ROOM,
    DS_HIT_CONFIRM,
    DS_HIT_CANCEL,
    DS_HIT_BEARING
};

typedef struct {
    int32_t  left, top, right, bottom;
    uint8_t  kind;
    uint8_t  param0;
    uint16_t param1;
} DsHitRect;

typedef struct {
    uint64_t start;
    uint32_t elapsed, turn_ms;
    int      quarters;
    uint8_t  exit_id;
    bool     active;
    double   approach_start;
    DsHitRect viewport;
} DsWalk;

typedef struct {
    DsWorld    world;

    uint8_t    viewed_hero; /* Character sheet only. Never determines who acts. */
    uint8_t    left_tab;
    uint8_t    right_page;
    uint8_t    rail_sec[6];
    uint8_t    sub_filter[6][6];
    uint8_t    zoom_tier;
    bool       browsing;
    uint16_t   map_level, map_room;
    uint8_t    pending, pending_id;
    char       prompt[160];

    int8_t     pos_x, pos_y;
    uint8_t    facing;
    uint8_t    hall_exit, hall_step; /* A nonzero step is an in-progress hallway crossing. */
    bool       expanded;
    uint8_t    hover_kind, hover_param;
    uint8_t    focus_kind, focus_param;
    DsWalk     walk;
    int        scroll, scroll_max;
    char       banner_note[192];

    DsHitRect  hits[DS_HUD_MAX_HITS];
    uint32_t   hit_count;
} DsHudApp;

int ds_hud_run(const char *sys_dir, uint16_t system_id);

#ifdef __cplusplus
}
#endif
#endif /* DS_HUD_WIN32_H */
