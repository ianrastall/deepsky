/* ds_hud_win32.h — DeepSky v3 Live Rulebook HUD Bound to DsWorld (C17, Win11 x64) */
#ifndef DS_HUD_WIN32_H
#define DS_HUD_WIN32_H

#include "ds_party.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DS_HUD_MAX_HITS 640u

enum DsLeftTab {
    DS_LTAB_SCENE, DS_LTAB_VIEW, DS_LTAB_EXHIBIT, DS_LTAB_WAYS, DS_LTAB_GOALS, DS_LTAB_PORT, DS_LTAB_DISPATCH
};

enum DsRightPage {
    DS_RPAGE_RECORD = 0, DS_RPAGE_CHAR = 1, DS_RPAGE_MAP = 2,
    DS_RPAGE_GAZETTEER = 3, DS_RPAGE_HULL = 4, DS_RPAGE_MODULES = 5, DS_RPAGE_WORLDS = 6, DS_RPAGE_SETTINGS
};

enum DsBookSide { DS_BOOK_ACTION, DS_BOOK_ARCHIVE };

enum DsHitKind {
    DS_HIT_NONE = 0,
    DS_HIT_HERO,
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
    DS_HIT_LEFT_PAGE,
    DS_HIT_ARCHIVE_PAGE,
    DS_HIT_ACTION_SECTION,
    DS_HIT_MAP_SCALE,
    DS_HIT_ATLAS_COUNTRY,
    DS_HIT_ATLAS_REGION,
    DS_HIT_ATLAS_SITE,
    DS_HIT_WORLD,
    DS_HIT_VIEW_BEARING,
    DS_HIT_COMBAT,
    DS_HIT_COMBAT_POLICY,
    DS_HIT_DISPATCH,
    DS_HIT_DISPATCH_ACTION,
    DS_HIT_ROOM_NOTES,
    DS_HIT_MAST_WORLDS,
    DS_HIT_MAST_THEME,
    DS_HIT_MAST_SETTINGS,
    DS_HIT_SIDE_ACTION,
    DS_HIT_SIDE_ARCHIVE,
    DS_HIT_NEXT_STEP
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
    bool     return_to_dispatch;
    double   approach_start;
    DsHitRect viewport;
} DsWalk;

typedef struct {
    DsWorld      world;
    DsModuleInfo modules[DS_MAX_MODULES];
    unsigned     module_count;

    uint8_t    viewed_hero; /* Character sheet only. Never determines who acts. */
    uint8_t    left_tab;
    uint8_t    right_page;
    enum DsBookSide book_side;
    uint8_t    left_memory[3], right_memory[3]; /* Last inner tab in each top-level page. */
    uint8_t    action_section[DS_LTAB_DISPATCH + 1];
    uint8_t    rail_sec[DS_RPAGE_SETTINGS + 1];
    uint8_t    sub_filter[DS_RPAGE_SETTINGS + 1][6];
    uint8_t    zoom_tier;
    bool       browsing;
    uint16_t   map_level, map_room;
    bool       atlas_selected;
    uint32_t   atlas_zone, atlas_region, atlas_site;
    uint32_t   arrival_link; /* Last same-floor link ID plus one. */
    uint16_t   arrival_room;
    uint8_t    pending, pending_id;
    char       prompt[160];

    int8_t     pos_x, pos_y;
    uint8_t    facing;
    uint8_t    hall_exit, hall_step; /* A nonzero step is an in-progress hallway crossing. */
    bool       expanded;
    bool       toggle_theme;
    uint8_t    hover_kind;
    uint32_t   hover_param;
    uint8_t    focus_kind, focus_param;
    DsWalk     walk;
    int        scroll, scroll_max;
    char       banner_note[192];
    enum DsCombatPolicy combat_policy;
    enum DsCombatStatus combat;
    bool       combat_timer;
    unsigned   exchanges;
    char       combat_intro[112], combat_log[512];
    DsCombatTrace combat_trace;
    DsCombatVitals combat_vitals;
    enum DsCombatStatus exchange_result;
    unsigned   combat_cursor;
    uint8_t    combat_actors;
    bool       combat_impact;
    char       combat_line[136];

    DsHitRect  hits[DS_HUD_MAX_HITS];
    uint32_t   hit_count;
} DsHudApp;


#ifdef __cplusplus
}
#endif
#endif /* DS_HUD_WIN32_H */
