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
    DS_HIT_LOCK_BLANK,
    DS_HIT_LOCK_PICK,
    DS_HIT_LOCK_SUBMIT,
    DS_HIT_SAVE_BTN,
    DS_HIT_RANDOM_BTN,
    DS_HIT_REFUEL,
    DS_HIT_PORT,
    DS_HIT_EXPAND,
    DS_HIT_BEARING
};

typedef struct {
    int32_t  left, top, right, bottom;
    uint8_t  kind;
    uint8_t  param0;
    uint16_t param1;
} DsHitRect;

typedef struct {
    bool     active;
    uint8_t  selected_blank;
    bool     all_ledger;
    int32_t  blank_vals[4];
    char     num_buf[8];
    uint8_t  num_len;
    char     status_msg[128];
} DsLockUi;

typedef struct {
    uint64_t start;
    uint32_t elapsed, turn_ms;
    int      quarters;
    uint8_t  exit_id;
    bool     active;
    DsHitRect viewport;
} DsWalk;

typedef struct {
    DsWorld    world;

    uint8_t    focused_hero;
    uint8_t    left_tab;
    uint8_t    right_page;
    uint8_t    rail_sec[6];
    uint8_t    sub_filter[6][6];
    uint8_t    zoom_tier;

    int8_t     pos_x, pos_y;
    uint8_t    facing;
    bool       expanded;
    uint8_t    hover_kind, hover_param;
    uint8_t    focus_kind, focus_param;
    DsWalk     walk;
    int        scroll, scroll_max;
    DsLockUi   lock_ui;
    char       banner_note[192];

    DsHitRect  hits[DS_HUD_MAX_HITS];
    uint32_t   hit_count;
} DsHudApp;

int ds_hud_run(const char *sys_dir, uint16_t system_id);

#ifdef __cplusplus
}
#endif
#endif /* DS_HUD_WIN32_H */
