/* ds_hud_win32.c — DeepSky v3 Native Win11 x64 Live Rulebook HUD (C17, Full Per-Monitor DPI)
 *
 * build-system.ps1 compiles the verified world and icon into the executable.
 */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "ds_hud_win32.h"
#include "ds_party.h"
#include "ds_resources.h"
#include "ds_wireframe.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif
#ifndef VK_F9
#define VK_F9 0x78
#endif
#ifndef VK_OEM_PLUS
#define VK_OEM_PLUS 0xBB
#endif
#ifndef VK_OEM_MINUS
#define VK_OEM_MINUS 0xBD
#endif
#ifndef DT_END_ELLIPSIS
#define DT_END_ELLIPSIS 0x00008000
#endif

/* =========================================================================
 * Dual Palette: Warm Almanac Parchment (default) + Warm Dark Mode (F9)
 * ========================================================================= */

typedef struct {
    COLORREF bg, bg_alt, ribbon, tab_act, row_alt, callout;
    COLORREF border, accent, ink, muted, ok, water, water_fill;
} DsTheme;

static const DsTheme g_theme_parchment = {
    RGB(250, 246, 238), /* bg */
    DS_PAPER_DAY, /* bg_alt (map/wireframe canvas) */
    RGB(243, 235, 220), /* ribbon */
    RGB(238, 228, 210), /* tab_act */
    RGB(237, 229, 214), /* row_alt */
    RGB(242, 235, 221), /* callout */
    RGB(212, 198, 174), /* border */
    RGB(142,  58,  41), /* accent */
    DS_INK_DAY,
    RGB( 91,  78,  65), /* muted */
    RGB( 46, 108,  70), /* ok */
    RGB( 72, 118, 134), /* water */
    RGB(224, 236, 240)  /* water_fill */
};

static const DsTheme g_theme_dark = {
    RGB( 18,  24,  32), /* bg */
    DS_PAPER_NIGHT, /* bg_alt */
    RGB( 33,  44,  56), /* ribbon */
    RGB( 69,  52,  48), /* tab_act */
    RGB( 47,  60,  75), /* row_alt */
    RGB( 48,  44,  46), /* callout */
    RGB(100, 119, 137), /* border */
    RGB(255, 162, 117), /* accent */
    DS_INK_NIGHT,
    RGB(205, 216, 226), /* muted */
    RGB(132, 226, 162), /* ok */
    RGB(140, 212, 242), /* water */
    RGB( 30,  66,  79)  /* water_fill */
};

typedef struct {
    const char *title;
    uint8_t count, tab[4];
} PanePage;
static const PanePage action_pages[] = {
    {"Explore", 3, {DS_LTAB_VIEW, DS_LTAB_SCENE, DS_LTAB_DISPATCH}},
    {"Act", 2, {DS_LTAB_GOALS, DS_LTAB_EXHIBIT}},
    {"Travel", 2, {DS_LTAB_WAYS, DS_LTAB_PORT}}
};
static const PanePage archive_pages[] = {
    {"Atlas", 2, {DS_RPAGE_MAP, DS_RPAGE_GAZETTEER}},
    {"Records", 4, {DS_RPAGE_RECORD, DS_RPAGE_MODULES, DS_RPAGE_WORLDS, DS_RPAGE_SETTINGS}},
    {"Expedition", 2, {DS_RPAGE_CHAR, DS_RPAGE_HULL}}
};
static const char *g_left_tabs[] = {"Scene [S]", "Home [V]", "Encounter [E]", "Routes [W]", "Goals [1-4]", "Spaceport [H]",
                                    "Dispatch [J]"};
static const char *g_right_pages[] = { "Ledger [R]", "Characters [C]", "Map [M]", "Gazetteer [G]", "Ship",
                                      "Files [O]", "Worlds [F8]", "Settings [F10]" };
static const char *const policy_name[] = {"Engage, retreat if at risk", "Always engage", "Retreat when possible"};
static const char *const policy_description[] = {
    "When defeat looks likely, retreat if possible. Otherwise fight.",
    "Fight every encounter automatically.",
    "Take a safe way out whenever possible. Fight if retreat is blocked."};

static bool settings_path(wchar_t path[MAX_PATH], bool create) {
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", path, MAX_PATH);
    if (!length || length > MAX_PATH - _countof(L"\\DeepSky v3\\settings.ini") ||
        wcscat_s(path, MAX_PATH, L"\\DeepSky v3")) return false;
    if (create && !CreateDirectoryW(path, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    return wcscat_s(path, MAX_PATH, L"\\settings.ini") == 0;
}

static enum DsCombatPolicy load_combat_policy(void) {
    wchar_t path[MAX_PATH];
    if (!settings_path(path, false)) return DS_COMBAT_ADAPTIVE;
    UINT stored = GetPrivateProfileIntW(L"Party", L"Combat", DS_COMBAT_ADAPTIVE, path);
    return stored < DS_COMBAT_POLICY_COUNT ? (enum DsCombatPolicy)stored : DS_COMBAT_ADAPTIVE;
}

static void set_combat_policy(DsHudApp *app, unsigned policy) {
    if (policy >= DS_COMBAT_POLICY_COUNT) return;
    app->combat_policy = (enum DsCombatPolicy)policy;
    wchar_t path[MAX_PATH], value[2] = {(wchar_t)(L'0' + policy), L'\0'};
    bool saved = settings_path(path, true) && WritePrivateProfileStringW(L"Party", L"Combat", value, path);
    snprintf(app->banner_note, sizeof(app->banner_note), saved ? "Combat policy saved." : "Combat policy set for this session.");
}

static const char *g_rail_record[4] = { "LEDGER", "LAW-BOOK", "FACTIONS", "LOG" };
static const char *g_rail_char[5]   = { "CORE", "SKILLS", "TECHS", "GEAR", "FORM" };
static const char *g_rail_map[] = {"System", "Planet", "Zone", "Country", "Site", "Dungeon"};
static const uint8_t map_scales[] = {0, 1, 3, 4, 5, 6};
static const char *g_rail_routes[] = {"All routes", "On foot", "Flights"};
static const char *g_rail_encounter[] = {"Exchange", "Conditions", "Party"};
static const char *g_rail_scene[] = {"Room notes", "Evidence"};
static const char *g_sub_techs[4]   = { "All", "Combat", "Utility", "Reflex" };
static const char *g_sub_ledger[4]  = { "People", "Goods", "Marks", "Things" };
static const char *g_way_names[7]   = { "North", "East", "South", "West", "Up", "Down", "Cross" };
static const char *g_polity_lbl[7]  = { "Feudal", "Guild", "Conclave", "Theocracy", "Directorate", "Syndicate", "Commune" };
static const char *g_mode_lbl[5]    = { "Delve", "Voyage", "Expedition", "Facility", "Void" };

typedef struct {
    HDC            dc;
    HFONT          f_brand, f_title, f_h2, f_body, f_body_bold, f_italic, f_caps;
    HFONT          f_table, f_table_head, f_keys, f_num, f_mono;
    int            base_dpi;
    int            zoom_pct;   /* 80 .. 160 */
    int            eff_dpi;    /* base_dpi * zoom_pct / 100 */
    bool           dark_mode;
    const DsTheme *th;
} DsGfx;

static inline int sc(const DsGfx *g, int px) {
    return MulDiv(px, g->eff_dpi, 96);
}

static HFONT make_font(const wchar_t *face, int px, int weight) {
    return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static unsigned register_book_fonts(void) {
    static bool attempted;
    static unsigned loaded_faces;
    if (attempted) return loaded_faces;
    attempted=true;
    /* These private fonts are released by Windows when the process exits. */
    for (unsigned id=DS_FONT_BOOK;id<=DS_FONT_CINZEL;++id) {
        HRSRC resource=FindResourceW(NULL,MAKEINTRESOURCEW(id),MAKEINTRESOURCEW(10));
        if (!resource) continue;
        HGLOBAL data=LoadResource(NULL,resource);
        void *bytes=data ? LockResource(data) : NULL;
        if (bytes) {
            DWORD registered=0;
            if (AddFontMemResourceEx(bytes,SizeofResource(NULL,resource),NULL,&registered) && registered)
                ++loaded_faces;
        }
    }
    return loaded_faces;
}

static void gfx_free_fonts(DsGfx *g) {
    if (g->f_brand)     DeleteObject(g->f_brand);
    if (g->f_title)     DeleteObject(g->f_title);
    if (g->f_h2)        DeleteObject(g->f_h2);
    if (g->f_body)      DeleteObject(g->f_body);
    if (g->f_body_bold) DeleteObject(g->f_body_bold);
    if (g->f_italic)    DeleteObject(g->f_italic);
    if (g->f_table)     DeleteObject(g->f_table);
    if (g->f_table_head) DeleteObject(g->f_table_head);
    if (g->f_keys)      DeleteObject(g->f_keys);
    if (g->f_num)       DeleteObject(g->f_num);
    if (g->f_caps)      DeleteObject(g->f_caps);
    if (g->f_mono)      DeleteObject(g->f_mono);
    g->f_brand = g->f_title = g->f_h2 = g->f_body = g->f_body_bold = g->f_caps = g->f_mono = NULL;
    g->f_italic = g->f_table = g->f_table_head = g->f_keys = g->f_num = NULL;
}

static void gfx_rebuild_fonts(DsGfx *g, int base_dpi, int zoom_pct) {
    gfx_free_fonts(g);
    register_book_fonts();
    g->base_dpi = (base_dpi >= 72) ? base_dpi : 96;
    if (zoom_pct < 80)  zoom_pct = 80;
    if (zoom_pct > 160) zoom_pct = 160;
    g->zoom_pct = zoom_pct;
    g->eff_dpi  = MulDiv(g->base_dpi, g->zoom_pct, 100);
    if (g->eff_dpi < 72) g->eff_dpi = 72;

    g->f_brand     = make_font(L"Nodesto Caps Condensed", sc(g, 41), FW_NORMAL);
    g->f_title     = make_font(L"Mr Eaves SC Remake Medium", sc(g, 30), FW_NORMAL);
    g->f_h2        = make_font(L"Mr Eaves SC Remake Medium", sc(g, 23), FW_NORMAL);
    g->f_body      = make_font(L"Bookinsanity Remake", sc(g, 22), FW_NORMAL);
    g->f_body_bold = make_font(L"Bookinsanity Remake", sc(g, 21), FW_BOLD);
    g->f_italic    = CreateFontW(-sc(g,21),0,0,0,FW_NORMAL,TRUE,FALSE,FALSE,DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,
                               L"Bookinsanity Remake");
    g->f_caps      = make_font(L"Scaly Sans Remake", sc(g, 17), FW_BOLD);
    g->f_table     = make_font(L"Scaly Sans Remake", sc(g, 19), FW_NORMAL);
    g->f_table_head= make_font(L"Cinzel", sc(g, 18), FW_BOLD);
    g->f_keys      = make_font(L"Segoe UI", sc(g, 17), FW_SEMIBOLD);
    g->f_num       = make_font(L"Segoe UI", sc(g, 18), FW_NORMAL);
    g->f_mono      = make_font(L"Consolas", sc(g, 17), FW_NORMAL);
    g->th          = g->dark_mode ? &g_theme_dark : &g_theme_parchment;
}

static void draw_rect(HDC dc, int l, int t, int r, int b, COLORREF fill) {
    if (r <= l || b <= t) return;
    RECT rc = { l, t, r, b };
    HBRUSH br = CreateSolidBrush(fill);
    FillRect(dc, &rc, br);
    DeleteObject(br);
}

static void draw_frame(HDC dc, int l, int t, int r, int b, COLORREF col, int w) {
    if (r <= l || b <= t) return;
    HPEN pen = CreatePen(PS_SOLID, w, col);
    HGDIOBJ op = SelectObject(dc, pen);
    HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, l, t, r, b);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(pen);
}

static void draw_line(HDC dc, int x0, int y0, int x1, int y1, COLORREF col, int w) {
    HPEN pen = CreatePen(PS_SOLID, w, col);
    HGDIOBJ op = SelectObject(dc, pen);
    MoveToEx(dc, x0, y0, NULL); LineTo(dc, x1, y1);
    SelectObject(dc, op); DeleteObject(pen);
}

static int book_text(const char *utf8, wchar_t *out, int capacity) {
    int count=MultiByteToWideChar(CP_UTF8,0,utf8,-1,out,capacity);
    /* The Homebrew alphabet has bullets and hyphens without these variants. */
    for (int i=0;i<count-1;++i) {
        if (out[i]==0x00b7) out[i]=0x2022;
        else if (out[i]==0x2013) out[i]=L'-';
    }
    return count;
}

static int draw_text_u8(HDC dc, HFONT font, COLORREF col, int l, int t, int r, int b,
                        UINT fmt, const char *utf8) {
    if (r <= l || b <= t || !utf8 || !utf8[0]) return 0;
    wchar_t wbuf[512];
    int n = book_text(utf8,wbuf,_countof(wbuf));
    if (n <= 1) return 0;
    HGDIOBJ of = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, col);
    RECT rc = { l, t, r, b };
    int h = DrawTextW(dc, wbuf, n - 1, &rc, fmt | DT_NOPREFIX);
    SelectObject(dc, of);
    return h;
}

static int measure_text_w(HDC dc, HFONT font, const char *utf8) {
    if (!utf8 || !utf8[0]) return 0;
    wchar_t wbuf[256];
    int n = book_text(utf8,wbuf,_countof(wbuf));
    if (n <= 1) return 0;
    HGDIOBJ of = SelectObject(dc, font);
    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(dc, wbuf, n - 1, &sz);
    SelectObject(dc, of);
    return sz.cx;
}

typedef struct { const char *label; int percent; bool number; } DsColumn;

static void table_row(const DsGfx *g, int left, int top, int right, int bottom, int row,
                      const DsColumn *columns, const char *const *cells, unsigned count) {
    const DsTheme *th = g->th;
    draw_rect(g->dc, left, top, right, bottom, row < 0 ? th->ribbon : row & 1 ? th->row_alt : th->bg);
    int x = left, percent = 0, pad = sc(g, 8);
    for (unsigned i = 0; i < count; ++i) {
        percent += columns[i].percent;
        int edge = i + 1 == count ? right : left + (right - left) * percent / 100;
        UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | (columns[i].number ? DT_RIGHT : DT_LEFT);
        HFONT cell_font = row < 0 ? g->f_table_head : columns[i].number ? g->f_num : g->f_table;
        draw_text_u8(g->dc, cell_font, th->ink, x + pad, top, edge - pad, bottom,
                     fmt, row < 0 ? columns[i].label : cells[i]);
        draw_line(g->dc, x, top, x, bottom, th->border, 1);
        x = edge;
    }
    draw_line(g->dc, right - 1, top, right - 1, bottom, th->border, 1);
    draw_line(g->dc, left, bottom - 1, right, bottom - 1, th->border, 1);
}

static const DsColumn fact_columns[] = {{"Measure", 57, false}, {"Value", 43, true}};

static void table_cells(const DsGfx *g,int left,int top,int right,int bottom,unsigned row,
                        const char *name,const char *detail) {
    const char *cells[] = {name, detail};
    table_row(g, left, top, right, bottom, (int)row, fact_columns, cells, _countof(cells));
}

static int reading_column(const DsGfx *g,int left,int right) {
    int edge=left+sc(g,640);
    return edge<right ? edge : right;
}

static int archive_intro(const DsGfx *g,int left,int top,int right,int bottom,
                         const char *heading,const char *prose) {
    const DsTheme *th=g->th;
    draw_text_u8(g->dc,g->f_h2,th->accent,left,top,right,top+sc(g,28),
                 DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,heading);
    int y=top+sc(g,34);
    int height=draw_text_u8(g->dc,g->f_body,th->ink,left,y,right,bottom,
                            DT_WORDBREAK|DT_EXTERNALLEADING,prose);
    return y+height+sc(g,16);
}

static void archive_values(DsHudApp *app,const DsGfx *g,int left,int top,int right,int bottom,const char *heading,
                          const char *const *labels,const int *values,unsigned count,bool signed_values) {
    int row=sc(g,28), y=top;
    draw_text_u8(g->dc,g->f_table_head,g->th->ink,left,y,right,y+row,
                 DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,heading);
    y+=row;
    table_row(g,left,y,right,y+row,-1,fact_columns,NULL,_countof(fact_columns));
    y+=row;
    int capacity=(bottom-y)/row;
    if (capacity<1) return;
    app->scroll_max=(int)count>capacity ? (int)count-capacity : 0;
    if (app->scroll>app->scroll_max) app->scroll=app->scroll_max;
    for (unsigned i=(unsigned)app->scroll;i<count && y+row<=bottom;++i) {
        char value[32];
        snprintf(value,sizeof(value),signed_values ? "%+d" : "%d",values[i]);
        table_cells(g,left,y,right,y+row,i,labels[i],value);
        y+=row;
    }
}

static void add_hit(DsHudApp *app, int l, int t, int r, int b, uint8_t kind, uint8_t p0, uint16_t p1) {
    if (r <= l || b <= t || app->hit_count >= DS_HUD_MAX_HITS) return;
    DsHitRect *hr = &app->hits[app->hit_count++];
    hr->left = l; hr->top = t; hr->right = r; hr->bottom = b;
    hr->kind = kind; hr->param0 = p0; hr->param1 = p1;
}

/* =========================================================================
 * Live Actions Bound to DsWorld
 * ========================================================================= */

enum { WALK_TIMER = 1, COMBAT_TIMER, APPROACH_MS = 950, TURN_MS = 620,
       ENCOUNTER_INTRO_MS = 1450, COMBAT_SETUP_MS = 900, COMBAT_RESULT_MS = 1050, EXCHANGE_PAUSE_MS = 780 };
static const int grid_dx[] = {0, 1, 0, -1}, grid_dy[] = {-1, 0, 1, 0};

static bool on_room_grid(const DsSpaceRec *room, int x, int y) {
    return x >= -(room->width/2) && x <= (room->width-1)/2 &&
           y >= -(room->depth/2) && y <= (room->depth-1)/2;
}

static void show_combat(DsHudApp *app) {
    app->expanded = false;
    app->left_tab = DS_LTAB_EXHIBIT;
    app->action_section[DS_LTAB_EXHIBIT] = 0;
    app->book_side = DS_BOOK_ACTION;
    app->scroll = 0;
    app->focus_kind = DS_HIT_NONE;
}

static void follow_party(DsHudApp *app) {
    app->browsing = false;
    app->atlas_selected = false;
    app->pos_x = app->pos_y = 0;
    app->hall_step = 0;
    app->arrival_link = 0;
    app->hit_count = 0;
    app->combat = DS_COMBAT_NONE;
    app->exchanges = 0;
    app->combat_actors=0;
    app->combat_trace.count=0;
    app->combat_impact=false;
    app->combat_intro[0] = app->combat_log[0] = app->combat_line[0] = '\0';
    if (ds_party_threat(&app->world)) {
        app->combat = DS_COMBAT_ACTIVE;
        snprintf(app->combat_intro, sizeof(app->combat_intro), "%.111s", app->banner_note);
        show_combat(app);
        app->right_page = DS_RPAGE_MAP;
        app->zoom_tier = 6;
    }
}

static void remember_combat_line(DsHudApp *app) {
    if (!app->combat_line[0]) return;
    size_t n=strlen(app->combat_log), extra=strlen(app->combat_line);
    while (n && n+extra+2>sizeof(app->combat_log)) {
        char *next=strchr(app->combat_log,'\n');
        size_t cut=next ? (size_t)(next+1-app->combat_log) : n;
        memmove(app->combat_log,app->combat_log+cut,n-cut+1);
        n-=cut;
    }
    snprintf(app->combat_log+n,sizeof(app->combat_log)-n,"%s%s",n ? "\n" : "",app->combat_line);
}

static void finish_exchange(DsHudApp *app) {
    enum DsCombatStatus result=app->exchange_result;
    if (result==DS_COMBAT_RETREAT) {
        app->browsing=false;
        app->pos_x=app->pos_y=0;
        app->hall_step=0;
        app->arrival_link=0;
        snprintf(app->banner_note,sizeof(app->banner_note),"%s",app->combat_trace.beat[0].result);
    } else if (result==DS_COMBAT_VICTORY)
        snprintf(app->banner_note,sizeof(app->banner_note),"The party cleared the room.");
    else if (result==DS_COMBAT_DEFEAT)
        snprintf(app->banner_note,sizeof(app->banner_note),"The party can no longer fight.");
    app->combat=result;
    app->combat_trace.count=0;
    app->combat_line[0]='\0';
    app->combat_impact=false;
}

static void advance_combat(DsHudApp *app) {
    if (app->combat != DS_COMBAT_ACTIVE) return;
    DsCombatTrace *trace=&app->combat_trace;
    if (!trace->count) {
        app->combat_vitals=ds_party_combat_vitals(&app->world);
        app->combat_actors=app->world.vm.actor_count;
        char report[512]="";
        app->exchange_result=ds_party_combat_trace(&app->world,app->combat_policy,trace,report,sizeof(report));
        if (app->exchange_result!=DS_COMBAT_RETREAT && app->exchange_result!=DS_COMBAT_NONE) ++app->exchanges;
        app->combat_cursor=0;
        if (trace->count) snprintf(app->combat_line,sizeof(app->combat_line),"%s",trace->beat[0].setup);
        else {
            snprintf(app->combat_line,sizeof(app->combat_line),"%.135s",report);
            remember_combat_line(app);
            finish_exchange(app);
        }
    } else if (!app->combat_impact) {
        const DsCombatBeat *beat=&trace->beat[app->combat_cursor];
        app->combat_vitals=beat->after;
        app->combat_impact=true;
        snprintf(app->combat_line,sizeof(app->combat_line),"%s",beat->result);
    } else {
        remember_combat_line(app);
        app->combat_impact=false;
        if (++app->combat_cursor<trace->count)
            snprintf(app->combat_line,sizeof(app->combat_line),"%s",trace->beat[app->combat_cursor].setup);
        else finish_exchange(app);
    }
    app->hit_count=0;
}

static DsHeroState shown_hero(const DsHudApp *app,unsigned actor) {
    DsHeroState hero=app->world.vm.actors[actor].base;
    if (app->combat==DS_COMBAT_ACTIVE && actor<app->combat_actors && actor<DS_ENCOUNTER_ACTORS) {
        const DsCombatVitals *v=&app->combat_vitals;
        hero.hp=v->hp[actor];
        hero.focus=v->focus[actor];
        hero.hp_max=v->hp_max[actor];
        hero.focus_max=v->focus_max[actor];
        if (actor<DS_PARTY_SIZE) {
            hero.xp=v->xp[actor];
            hero.level=v->level[actor];
            hero.strain=v->strain[actor];
        }
    }
    return hero;
}

static void xp_progress(const DsHeroState *hero,char *label,size_t size) {
    uint32_t next=ds_vm_next_level_xp(hero->level);
    if (next) snprintf(label,size,"%u/%u",hero->xp,next);
    else snprintf(label,size,"%u",hero->xp);
}

static bool local_hallway(const DsWorld *w, const DsExitView *exit) {
    return w->cur_level && exit->to_body_id == DS_NONE_U16 && exit->to_site == w->cur_site->site_id &&
           exit->to_level == w->cur_level->level_id && exit->way < 4;
}

static void dispatch_arrival(DsHudApp *app, DsWorldCoord previous, const DsDispatch *before) {
    DsWorld *w = &app->world;
    DsDispatch lead;
    if (!ds_world_dispatch(w, &lead)) return;
    const DsWorldCoord *now = &w->vm.party_coord;
    bool same = previous.body_id == now->body_id && previous.site_id == now->site_id &&
                previous.level_id == now->level_id;
    if (lead.state == DS_DISPATCH_FOUND && !now->space_id) {
        snprintf(app->banner_note,sizeof(app->banner_note),"The party brings the original dispatch back. Both buyers are waiting.");
        app->left_tab = DS_LTAB_DISPATCH;
    } else if (lead.state == DS_DISPATCH_OPEN && same && (!before->seal_read || !before->thread_read)) {
        if (!before->seal_read && lead.seal_read)
            snprintf(app->banner_note,sizeof(app->banner_note),"%s names the %s seal.",lead.seal_source,
                     ds_dispatch_seal(lead.label[lead.target]));
        if (!before->thread_read && lead.thread_read)
            snprintf(app->banner_note,sizeof(app->banner_note),"%s names the %s thread.",lead.thread_source,
                     ds_dispatch_thread(lead.label[lead.target]));
    } else if (lead.state == DS_DISPATCH_OPEN && !same && !now->space_id)
        snprintf(app->banner_note,sizeof(app->banner_note),"The hub noticeboard carries a new lead, %s.",lead.title);
}

static void arrive(DsHudApp *app, uint32_t idx) {
    const DsWorld *w = &app->world;
    DsDispatch before;
    ds_world_dispatch(w, &before);
    DsWorldCoord old_coord = w->vm.party_coord;
    bool hallway = local_hallway(w, &w->exits[idx]);
    uint32_t link=w->exits[idx].link_id;
    uint16_t previous=w->cur_space->space_id;
    if (ds_party_journey(&app->world, DS_ROUTE, idx, app->banner_note, sizeof(app->banner_note))) {
        follow_party(app);
        if (hallway) {
            app->arrival_link=link+1u;
            app->arrival_room=previous;
            int bearing = app->facing & 3;
            int x = -grid_dx[bearing], y = -grid_dy[bearing];
            while (on_room_grid(w->cur_space,x,y)) {
                app->pos_x = (int8_t)x;
                app->pos_y = (int8_t)y;
                x -= grid_dx[bearing];
                y -= grid_dy[bearing];
            }
        }
        if (!ds_party_threat(w)) dispatch_arrival(app,old_coord,&before);
    }
}

static uint32_t approach_duration(const DsWalk *walk) {
    if (walk->exit_id == UINT8_MAX) return 0;
    return (uint32_t)(APPROACH_MS * (1 - walk->approach_start));
}

static void advance_walk(DsHudApp *app, uint64_t now) {
    DsWalk *walk = &app->walk;
    if (!walk->active) return;
    uint64_t elapsed = now - walk->start;
    if (elapsed < walk->turn_ms + approach_duration(walk)) {
        walk->elapsed = (uint32_t)elapsed;
        return;
    }
    walk->active = false;
    app->facing = (uint8_t)((app->facing + walk->quarters + 4) % 4);
    if (walk->exit_id == UINT8_MAX) return;
    arrive(app, walk->exit_id);
    if (walk->return_to_dispatch && !ds_party_threat(&app->world))
        app->left_tab = DS_LTAB_DISPATCH;
}

static void start_turn(DsHudApp *app, unsigned target) {
    if (app->combat == DS_COMBAT_ACTIVE || app->walk.active || app->hall_step) return;
    int turns = ((int)target + 4 - app->facing) % 4;
    if (turns == 3) turns = -1;
    app->left_tab = DS_LTAB_VIEW;
    if (!turns) return;
    app->walk = (DsWalk){.start=GetTickCount64(), .quarters=turns, .exit_id=UINT8_MAX,
                         .active=true, .turn_ms=turns == 2 ? 2*TURN_MS : TURN_MS};
    app->hit_count = 0;
}

static void travel(DsHudApp *app, uint32_t idx) {
    if (app->combat == DS_COMBAT_ACTIVE || app->walk.active || idx >= app->world.exit_count) return;

    const DsExitView *e = &app->world.exits[idx];
    if (e->to_body_id != DS_NONE_U16 && e->state != 1 && e->state != 2 &&
        app->world.vm.vessel.fuel >= e->fuel_cost) {
        app->pending = DS_HIT_EXIT;
        app->pending_id = (uint8_t)idx;
        snprintf(app->prompt, sizeof(app->prompt), "Fly to P%u?  %u fuel · %u ticks",
                 (unsigned)e->to_body_id + 1u,
                 e->fuel_cost, e->travel_ticks);
        return;
    }
    int target = ds_door_bearing(&app->world, idx);
    if (target < 0 || e->state == 1 || e->state == 2) {
        arrive(app, idx);
        return;
    }
    int turns = (target + 4 - app->facing) % 4;
    if (turns == 3) turns = -1;
    app->walk = (DsWalk){.start = GetTickCount64(), .quarters = turns, .exit_id = (uint8_t)idx,
                         .return_to_dispatch = app->left_tab == DS_LTAB_DISPATCH,
                         .active = true, .turn_ms = turns == 2 ? 1040u : turns ? TURN_MS : 0u};
    app->left_tab = DS_LTAB_VIEW;
    app->hit_count = 0;
    snprintf(app->banner_note, sizeof(app->banner_note), "Moving to %s    ·    Esc to skip", e->dest_label);
}

static double ease(double t) { return t * t * (3 - 2 * t); }

static int hallway_ahead(const DsHudApp *app) {
    const DsWorld *w = &app->world;
    int chosen = -1;
    for (unsigned i = 0; i < w->exit_count; ++i) {
        const DsExitView *exit = &w->exits[i];
        if (!local_hallway(w,exit) || exit->way != app->facing || exit->state == 1 || exit->state == 2) continue;
        if (chosen >= 0) return -1;
        chosen = (int)i;
    }
    return chosen;
}

static void take_step(DsHudApp *app, bool forward) {
    if (app->combat == DS_COMBAT_ACTIVE) return;
    if (app->hall_step) {
        if (!forward) {
            --app->hall_step;
            return;
        }
        unsigned squares = app->world.exits[app->hall_exit].squares;
        if (app->hall_step + 1u < squares) {
            ++app->hall_step;
            return;
        }
        double approach = (double)app->hall_step / squares;
        app->hall_step = 0;
        travel(app,app->hall_exit);
        if (app->walk.active) app->walk.approach_start = approach;
        return;
    }
    int bearing = app->facing & 3, sign = forward ? 1 : -1;
    int x = app->pos_x + sign*grid_dx[bearing], y = app->pos_y + sign*grid_dy[bearing];
    app->left_tab = DS_LTAB_VIEW;
    if (on_room_grid(app->world.cur_space,x,y)) {
        app->pos_x = (int8_t)x;
        app->pos_y = (int8_t)y;
    } else if (forward) {
        int exit = hallway_ahead(app);
        if (exit >= 0) {
            if (app->world.exits[exit].squares<=1) travel(app,(unsigned)exit);
            else {
                app->hall_exit=(uint8_t)exit;
                app->hall_step=1;
                app->hit_count=0;
            }
        }
        else snprintf(app->banner_note,sizeof(app->banner_note),"No open hallway ahead. See Ways for other routes.");
    }
}

static void sidestep(DsHudApp *app,bool right) {
    unsigned bearing=(app->facing+(right ? 1u : 3u))&3u;
    int x=app->pos_x+grid_dx[bearing], y=app->pos_y+grid_dy[bearing];
    app->left_tab=DS_LTAB_VIEW;
    if (on_room_grid(app->world.cur_space,x,y)) {
        app->pos_x=(int8_t)x;
        app->pos_y=(int8_t)y;
    }
}

static double camera_bearing(const DsHudApp *app) {
    const DsWalk *walk = &app->walk;
    if (!walk->active) return app->facing;
    double progress = walk->elapsed < walk->turn_ms ? ease((double)walk->elapsed / walk->turn_ms) : 1;
    return app->facing + walk->quarters * progress;
}

static bool draw_walk(HDC dc, RECT area, const DsHudApp *app, bool dark) {
    const DsWalk *walk = &app->walk;
    double approach = 0;
    uint32_t duration=approach_duration(walk);
    if (duration && walk->elapsed >= walk->turn_ms) {
        approach = walk->approach_start +
            (1-walk->approach_start)*ease((double)(walk->elapsed - walk->turn_ms) / duration);
    }
    return ds_wireframe_walk(dc, area, &app->world, camera_bearing(app), app->pos_x, app->pos_y,
                             dark, walk->exit_id, approach);
}

static void travel_to_port(DsHudApp *app) {
    if (app->combat == DS_COMBAT_ACTIVE) return;
    if (app->world.planet.body_id != 0 || ds_world_at_port(&app->world)) return;
    if (app->left_tab != DS_LTAB_PORT || app->expanded) {
        app->expanded = false;
        app->left_tab = DS_LTAB_PORT;

        return;
    }
    if (ds_party_journey(&app->world, DS_TO_PORT, 0, app->banner_note, sizeof(app->banner_note))) {
        follow_party(app);
        app->left_tab = DS_LTAB_VIEW;
    }
}

static void refuel(DsHudApp *app) {
    if (app->combat == DS_COMBAT_ACTIVE) return;
    DsVmState *vm = &app->world.vm;
    int amount = vm->vessel.fuel_max - vm->vessel.fuel;
    if (amount > 20) amount = 20;
    if (amount > vm->currency[0]) amount = vm->currency[0];
    if (amount > 0 && ds_world_at_port(&app->world)) {
        app->pending = DS_HIT_REFUEL;
        snprintf(app->prompt, sizeof(app->prompt), "Buy %d fuel?  %d coin · 1 tick", amount, amount);
        return;
    }
    app->expanded = false;
    app->left_tab = DS_LTAB_PORT;

    ds_party_journey(&app->world, DS_REFUEL, 0, app->banner_note, sizeof(app->banner_note));
}

static void request_drop(DsHudApp *app) {
    if (app->combat == DS_COMBAT_ACTIVE) return;
    app->pending = DS_HIT_RANDOM_BTN;
    snprintf(app->prompt, sizeof(app->prompt), "Leave this location for a random site on %s?", app->world.lex_seg[1]);
}

static void load_world_choice(DsHudApp *app);

static void use_dispatch(DsHudApp *app, enum DsDispatchAction action, bool confirmed) {
    if (app->combat==DS_COMBAT_ACTIVE || app->walk.active || app->hall_step || ds_party_threat(&app->world)) return;
    DsDispatch lead;
    if (!ds_world_dispatch(&app->world,&lead)) return;
    if (action != DS_DISPATCH_SEARCH && !confirmed) {
        if (lead.state != DS_DISPATCH_FOUND || app->world.cur_space->space_id) return;
        app->pending = DS_HIT_DISPATCH_ACTION;
        app->pending_id = (uint8_t)action;
        snprintf(app->prompt,sizeof(app->prompt),action == DS_DISPATCH_PUBLISH
                     ? "Give the original to the settlement for %u coin, up to 4 supplies and a safer floor?"
                     : "Sell the only original for %u coin? The floor stays unguarded.",
                 action == DS_DISPATCH_PUBLISH ? lead.bounty : lead.sale);
        return;
    }
    ds_party_dispatch(&app->world,action,app->banner_note,sizeof(app->banner_note));
}

static void answer_prompt(DsHudApp *app, bool accept) {
    uint8_t pending = app->pending;
    app->pending = DS_HIT_NONE;
    app->hit_count = 0;
    if (!accept) return;
    if (pending == DS_HIT_WORLD) load_world_choice(app);
    else if (pending == DS_HIT_DISPATCH_ACTION) use_dispatch(app,(enum DsDispatchAction)app->pending_id,true);
    else if (pending == DS_HIT_EXIT) arrive(app,app->pending_id);
    else if (pending == DS_HIT_RANDOM_BTN) {
        if (ds_world_random_drop(&app->world,app->banner_note,sizeof(app->banner_note))) follow_party(app);
    } else if (pending == DS_HIT_REFUEL) {
        app->expanded = false;
        app->left_tab = DS_LTAB_PORT;

        ds_party_journey(&app->world, DS_REFUEL, 0, app->banner_note, sizeof(app->banner_note));
    }
}

static const DsColumn route_columns[] = {{"Destination", 41, false}, {"Way", 16, false},
                                         {"Cost", 27, true}, {"Risk", 16, true}};

static bool is_hot(const DsHudApp *app, unsigned kind, unsigned id);

static void draw_route_row(DsHudApp *app, const DsGfx *g, int left, int y, int right, int row, int stripe,
                           unsigned exit_id) {
    const DsExitView *e = &app->world.exits[exit_id];
    bool flight = e->to_body_id != DS_NONE_U16;
    char cost[40], risk[24];
    if (flight) snprintf(cost,sizeof(cost),"%u fuel / %u ticks",e->fuel_cost,e->travel_ticks);
    else snprintf(cost,sizeof(cost),"%u sq",e->squares);
    unsigned chance = ds_encounter_chance(&app->world,exit_id);
    if (chance) snprintf(risk,sizeof(risk),"%u%%",chance);
    else snprintf(risk,sizeof(risk),"%s",e->state == 1 || e->state == 2 ? "Locked" : "—");
    const char *cells[] = {e->dest_label,flight ? "Flight" : g_way_names[e->way % 7],cost,risk};
    table_row(g,left,y,right,y+row,stripe,route_columns,cells,_countof(route_columns));
    if (is_hot(app,DS_HIT_EXIT,exit_id)) draw_frame(g->dc,left,y,right,y+row,g->th->accent,2);
    add_hit(app,left,y,right,y+row,DS_HIT_EXIT,(uint8_t)exit_id,0);
}

static void run_space_action(DsHudApp *app, uint8_t idx) {
    if (app->combat == DS_COMBAT_ACTIVE) {
        show_combat(app);
        return;
    }
    DsWorld *w = &app->world;
    if (idx >= DS_GOAL_COUNT) {
        travel(app, idx - DS_GOAL_COUNT);
        return;
    }

    bool fight = ds_party_threat(w);
    ds_party_act(w, idx, app->banner_note, sizeof(app->banner_note));
    if (idx == DS_CHALLENGE) app->left_tab = fight ? DS_LTAB_EXHIBIT : DS_LTAB_SCENE;
    if (idx == DS_INVESTIGATE) app->left_tab = w->cur_lock ? DS_LTAB_SCENE : DS_LTAB_WAYS;
    app->hit_count = 0;
}

/* =========================================================================
 * Perspective Wireframe & Live Map Renderers (100% DPI-Scaled)
 * ========================================================================= */

static void toggle_view(DsHudApp *app) {
    if (app->combat == DS_COMBAT_ACTIVE) return;
    app->left_tab = DS_LTAB_VIEW;
    app->expanded = !app->expanded;
    app->hit_count = 0;
}

static bool is_hot(const DsHudApp *app, unsigned kind, unsigned id) {
    if (app->focus_kind) return app->focus_kind == kind && app->focus_param == id;
    if (app->walk.active) return kind == DS_HIT_EXIT && id == app->walk.exit_id;
    return app->hover_kind == kind && app->hover_param == id;
}

static const char *exit_key(unsigned id) {
    static const char *keys[] = {"5","6","7","8","9","0"};
    return id < _countof(keys) ? keys[id] : "›";
}

static COLORREF choice_color(const DsGfx *g, int kind) {
    if (kind == DS_HIT_ACTION) return g->th->accent;
    return g->dark_mode ? RGB(115, 205, 199) : RGB(25, 91, 96);
}

static void scene_marker(DsHudApp *app, const DsGfx *g, RECT area, POINT pt, uint8_t kind, uint8_t id) {
    if (!pt.x && !pt.y) return;
    if (pt.x < area.left || pt.x >= area.right || pt.y < area.top || pt.y >= area.bottom) return;
    bool hot = is_hot(app, kind, id);
    char label[56];
    if (kind == DS_HIT_EXIT && id < app->world.exit_count) {
        const DsExitView *ev = &app->world.exits[id];
        const char *k = exit_key(id);
        if (hot)
            snprintf(label, sizeof(label), "%s \xC2\xB7 %s", k, ev->dest_label);
        else if (ev->to_body_id != DS_NONE_U16)
            snprintf(label, sizeof(label), "%s \xC2\xB7 P%u", k, (unsigned)ev->to_body_id + 1u);
        else if (ev->to_site != app->world.cur_site->site_id) {
            char scode[32];
            ds_world_site_label(&app->world, ev->to_site, scode, sizeof(scode));
            snprintf(label, sizeof(label), "%s \xC2\xB7 %s", k, scode);
        } else if (ev->to_level != app->world.cur_space->level_id)
            snprintf(label, sizeof(label), "%s \xC2\xB7 F%u / R%u", k, (unsigned)ev->to_level + 1u, (unsigned)ev->to_space + 1u);
        else
            snprintf(label, sizeof(label), "%s \xC2\xB7 R%u", k, (unsigned)ev->to_space + 1u);
    } else if (kind == DS_HIT_EXIT) {
        snprintf(label, sizeof(label), "%s", exit_key(id));
    } else {
        snprintf(label, sizeof(label), "%u \xC2\xB7 %s", id + 1u, id == 0 ? "Mech" : "Gate");
    }
    int half_h = sc(g, hot ? 15 : 13);
    int half_w = measure_text_w(g->dc, g->f_keys, label) / 2 + sc(g, 9);
    if (half_w < half_h) half_w = half_h;
    int max_w = (area.right - area.left) / 2 - sc(g, 6);
    if (max_w < half_h) return;
    if (half_w > max_w) half_w = max_w;
    int x = pt.x, y = pt.y;
    if (x < area.left + half_w + sc(g, 3)) x = area.left + half_w + sc(g, 3);
    if (x > area.right - half_w - sc(g, 3)) x = area.right - half_w - sc(g, 3);
    if (y < area.top + half_h + sc(g, 3)) y = area.top + half_h + sc(g, 3);
    if (y > area.bottom - half_h - sc(g, 3)) y = area.bottom - half_h - sc(g, 3);
    int l = x - half_w, r = x + half_w, t = y - half_h, b = y + half_h;
    if (t < area.top || b > area.bottom) return;
    COLORREF ink = choice_color(g, kind), paper = g->th->bg_alt;
    draw_rect(g->dc, l, t, r, b, hot ? paper : ink);
    draw_frame(g->dc, l, t, r, b, hot ? ink : paper, sc(g, 2));
    draw_text_u8(g->dc, g->f_keys, hot ? ink : paper, l + sc(g, 4), t, r - sc(g, 4), b,
                 DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS, label);
    add_hit(app, l, t, r, b, kind, id, 0);
}

static void room_compass(DsHudApp *app, const DsGfx *g, RECT box) {
    static const char *const points[] = {"N", "E", "S", "W"};
    static const char *const headings[] = {"North", "Northeast", "East", "Southeast",
                                           "South", "Southwest", "West", "Northwest"};
    const double quarter = acos(-1.0) / 2;
    double bearing = camera_bearing(app), angle = bearing * quarter;
    unsigned heading = (unsigned)((int)lround(bearing) + 4) & 3u;
    unsigned octant = (unsigned)((int)lround(2 * bearing) + 8) & 7u;
    COLORREF ink = ds_cardinal_color(heading, g->dark_mode);
    int x = (box.left + box.right) / 2, y = box.top + sc(g, 48), ring = sc(g, 23), label = sc(g, 35);
    draw_rect(g->dc, box.left, box.top, box.right, box.bottom, g->th->ribbon);
    draw_frame(g->dc, box.left, box.top, box.right, box.bottom, g->th->border, 1);
    draw_rect(g->dc, box.left + 1, box.top + 1, box.right - 1, box.top + sc(g, 3), ink);
    HGDIOBJ brush = SelectObject(g->dc, GetStockObject(HOLLOW_BRUSH));
    HPEN border = CreatePen(PS_SOLID, 1, g->th->border);
    HGDIOBJ old = SelectObject(g->dc, border);
    Ellipse(g->dc, x - ring, y - ring, x + ring + 1, y + ring + 1);
    SelectObject(g->dc, old);
    SelectObject(g->dc, brush);
    DeleteObject(border);
    for (unsigned i = 0; i < 8; ++i) {
        double a = i * quarter / 2;
        double dx = sin(a), dy = -cos(a);
        int inset = (i & 1u) ? sc(g, 4) : sc(g, 7);
        draw_line(g->dc, x + (int)lround(dx * (ring - inset)), y + (int)lround(dy * (ring - inset)),
                  x + (int)lround(dx * ring), y + (int)lround(dy * ring), g->th->muted, 1);
    }
    double dx = sin(angle), dy = -cos(angle);
    int point = sc(g, 18), wing = sc(g, 5), tail = sc(g, 12);
    POINT tip = {x + (int)lround(dx * point), y + (int)lround(dy * point)};
    POINT base = {x - (int)lround(dx * tail), y - (int)lround(dy * tail)};
    POINT sides[2] = {{x + (int)lround(dy * wing), y - (int)lround(dx * wing)},
                      {x - (int)lround(dy * wing), y + (int)lround(dx * wing)}};
    draw_line(g->dc, base.x, base.y, sides[0].x, sides[0].y, g->th->muted, 1);
    draw_line(g->dc, base.x, base.y, sides[1].x, sides[1].y, g->th->muted, 1);
    for (unsigned i = 0; i < 2; ++i)
        draw_line(g->dc, tip.x, tip.y, sides[i].x, sides[i].y, ink, 2);
    draw_line(g->dc, x, y, tip.x, tip.y, ink, 2);
    for (unsigned i = 0; i < 4; ++i) {
        int cx = x + grid_dx[i] * label, cy = y + grid_dy[i] * label, half = sc(g, 11);
        COLORREF color = ds_cardinal_color(i, g->dark_mode);
        if (2 * i == octant || is_hot(app, DS_HIT_VIEW_BEARING, i)) {
            draw_rect(g->dc, cx - half, cy - half, cx + half, cy + half, g->th->bg);
            draw_frame(g->dc, cx - half, cy - half, cx + half, cy + half, color, 1);
        }
        draw_text_u8(g->dc, g->f_table_head, color, cx - half, cy - half, cx + half, cy + half,
                     DT_CENTER | DT_SINGLELINE | DT_VCENTER, points[i]);
        if (!app->walk.active && !app->hall_step)
            add_hit(app, cx - half, cy - half, cx + half, cy + half, DS_HIT_VIEW_BEARING, (uint8_t)i, 0);
    }
    draw_text_u8(g->dc, g->f_keys, ink, box.left, y + sc(g, 47), box.right, box.bottom,
                 DT_CENTER | DT_SINGLELINE | DT_VCENTER, headings[octant]);
}

static int draw_room_features(DsHudApp *app, const DsGfx *g, int left, int top, int right) {
    const DsWorld *w = &app->world;
    struct { const char *label; uint8_t kind, id; } items[3];
    unsigned count = 0;
    unsigned room = w->cur_space->space_id;
    bool gate = w->cur_lock && w->cur_lock->level_id == w->cur_space->level_id && w->cur_lock->space_id == room;
    if (gate || w->clue_prose[0]) {
        items[count].label = gate ? (ds_world_lock_is_solved(w, w->cur_lock->lock_id) ? "Gate solved" : "Mystery gate")
                                  : "Read room clue";
        items[count].kind = DS_HIT_ROOM_NOTES;
        items[count++].id = 1;
    }
    if (w->cur_mech) {
        items[count].label = "Inspect mechanism";
        items[count].kind = DS_HIT_ROOM_NOTES;
        items[count++].id = 0;
    }
    DsDispatch lead;
    if (ds_world_dispatch(w, &lead)) {
        const char *label = NULL;
        if (!room)
            label = lead.state == DS_DISPATCH_OPEN ? "Dispatch noticeboard"
                  : lead.state == DS_DISPATCH_FOUND ? "Dispatch buyers" : NULL;
        else if (lead.state == DS_DISPATCH_OPEN &&
                 (room == lead.rooms[lead.seal_room] || room == lead.rooms[lead.thread_room]))
            label = "Read dispatch clue";
        if (label) {
            items[count].label = label;
            items[count].kind = DS_HIT_DISPATCH;
            items[count++].id = 0;
        }
    }
    if (!count) return top;
    int gap = sc(g, 8), row = sc(g, 36), usable = right - left + gap;
    int min_w = sc(g, 215);
    for (unsigned i = 0; i < count; ++i) {
        int needed = measure_text_w(g->dc, g->f_body_bold, items[i].label) + sc(g, 42);
        if (needed > min_w) min_w = needed;
    }
    int max_cols = usable / min_w;
    if (max_cols < 1) max_cols = 1;
    if (max_cols > (int)count) max_cols = (int)count;
    int width = usable / max_cols;
    int cap = min_w + sc(g, 24);
    if (cap < sc(g, 280)) cap = sc(g, 280);
    if (width > cap) width = cap;
    for (unsigned i = 0; i < count; ++i) {
        int x = left + ((int)i % max_cols) * width, y = top + ((int)i / max_cols) * row;
        int end = x + width - gap, bottom = y + row - sc(g, 6);
        bool hot = is_hot(app, items[i].kind, items[i].id);
        draw_rect(g->dc, x, y, end, bottom, hot ? g->th->tab_act : g->th->ribbon);
        draw_frame(g->dc, x, y, end, bottom, hot ? g->th->accent : g->th->border, hot ? 2 : 1);
        draw_text_u8(g->dc, g->f_body_bold, g->th->ink, x + sc(g, 10), y, end - sc(g, 22), bottom,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, items[i].label);
        draw_text_u8(g->dc, g->f_h2, g->th->accent, end - sc(g, 20), y, end - sc(g, 6), bottom,
                     DT_SINGLELINE | DT_RIGHT | DT_VCENTER, "\xE2\x80\xBA");
        add_hit(app, x, y, end, bottom, items[i].kind, items[i].id, 0);
    }
    return top + ((int)count + max_cols - 1) / max_cols * row;
}
static void draw_view(DsHudApp *app, const DsGfx *g, int l, int t, int r, int b) {
    const DsTheme *th = g->th;
    int bar = sc(g, 31);
    if (r<=l || b-t<=bar+sc(g,20)) return;
    RECT area = {l, t, r, b - bar};
    RECT rose = {r-sc(g,116),t+sc(g,9),r-sc(g,9),t+sc(g,132)};
    bool show_rose=r-l>=sc(g,260) && area.bottom-t>=sc(g,150);
    DsViewAnchors anchors;
    bool marked = !app->expanded && area.bottom - t >= sc(g, 104);
    if (app->walk.active) {
        app->walk.viewport = (DsHitRect){l, t, r, area.bottom};
        draw_walk(g->dc, area, app, g->dark_mode);
    } else if (app->hall_step) {
        double progress=(double)app->hall_step/app->world.exits[app->hall_exit].squares;
        ds_wireframe_walk(g->dc,area,&app->world,app->facing,app->pos_x,app->pos_y,g->dark_mode,
                          app->hall_exit,progress);
    } else if (!ds_wireframe_scene(g->dc, area, &app->world, app->facing, app->pos_x, app->pos_y, g->dark_mode,
                            marked ? &anchors : NULL)) {
        draw_rect(g->dc, l, t, r, area.bottom, th->bg_alt);
    } else if (marked) {
        RECT clear=rose;
        InflateRect(&clear,sc(g,13),sc(g,13));
        if (!show_rose || !PtInRect(&clear,anchors.inspect))
            scene_marker(app, g, area, anchors.inspect, DS_HIT_ACTION, 0);
        if (!ds_party_threat(&app->world) && (!show_rose || !PtInRect(&clear,anchors.lock)))
            scene_marker(app, g, area, anchors.lock, DS_HIT_ACTION, 2);
        for (uint8_t i = 0; i < app->world.exit_count; ++i)
            if (!show_rose || !PtInRect(&clear,anchors.exits[i]))
                scene_marker(app, g, area, anchors.exits[i], DS_HIT_EXIT, i);
    }
    if (show_rose) room_compass(app,g,rose);
    draw_frame(g->dc, l, t, r, area.bottom, th->border, 1);
    draw_rect(g->dc, l, area.bottom, r, b, th->ribbon);
    int right = r - sc(g, 8);
    const char *toggle = app->expanded ? "SPACE  /  RETURN" : "SPACE  /  EXPAND";
    int left = right - measure_text_w(g->dc, g->f_caps, toggle) - sc(g, 16);
    draw_rect(g->dc, left, area.bottom + sc(g, 3), right, b - sc(g, 3), th->tab_act);
    draw_frame(g->dc, left, area.bottom + sc(g, 3), right, b - sc(g, 3), th->accent, 1);
    draw_text_u8(g->dc, g->f_caps, th->accent, left, area.bottom, right, b, DT_SINGLELINE | DT_CENTER | DT_VCENTER,
                 toggle);
    char line[164];
    unsigned bearing = app->facing & 3;
    int passage = on_room_grid(app->world.cur_space, app->pos_x + grid_dx[bearing],
                               app->pos_y + grid_dy[bearing]) ? -1 : hallway_ahead(app);
    if (app->hall_step) {
        const DsExitView *exit=&app->world.exits[app->hall_exit];
        snprintf(line,sizeof(line),"Hallway %u / %u   ·   ↑ Forward   ↓ Back",app->hall_step,exit->squares);
    } else if (app->walk.active) {
        unsigned next=(unsigned)((int)app->facing+app->walk.quarters+4)&3u;
        snprintf(line,sizeof(line),"%s %s   ·   Esc to finish",
                 app->walk.elapsed<app->walk.turn_ms ? "Turning" : "Moving",g_way_names[next]);
    } else if (passage >= 0) {
        snprintf(line, sizeof(line), "%s   ·   ↑ through to %s", g_way_names[bearing],
                 app->world.exits[passage].dest_label);
    } else {
        snprintf(line, sizeof(line), "%s   ·   %u ways   ←/→ Turn   ↑/↓ Step   Shift+←/→ Slide",
                 g_way_names[bearing], app->world.exit_count);
        int available = left - l - sc(g, 16);
        if (measure_text_w(g->dc, g->f_keys, line) > available)
            snprintf(line, sizeof(line), "%s   ·   ←/→ Turn   ↑/↓ Step   Shift+←/→ Slide", g_way_names[bearing]);
        if (measure_text_w(g->dc, g->f_keys, line) > available)
            snprintf(line, sizeof(line), "%s   ·   Shift+←/→ Slide", g_way_names[bearing]);
    }
    draw_text_u8(g->dc, g->f_keys, th->ink, l + sc(g, 8), area.bottom, left - sc(g, 8), b,
                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, line);
    add_hit(app, left, area.bottom + sc(g, 3), right, b - sc(g, 3), DS_HIT_EXPAND, 0, 0);
    add_hit(app, l, t, r, b, DS_HIT_EXPAND, 0, 0);
}

static void draw_expanded(DsHudApp *app, const DsGfx *g, int width, int height) {
    DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    int pad = sc(g,14), title = sc(g,48), row = sc(g,64);
    int cols = width < sc(g,900) ? 3 : 6;
    int rows = ((int)w->exit_count + cols - 1)/cols;
    int y = height - pad - row*rows;
    char line[192];
    char stats_str[128];
    snprintf(stats_str,sizeof(stats_str),"WTR %u%%   LGT %u%%   PWR %u%%   FUEL %d   COIN %d",
             w->vm.space_ch[DS_SPCH_WATER],w->vm.space_ch[DS_SPCH_LIGHT],
             w->vm.space_ch[DS_SPCH_POWER],w->vm.vessel.fuel,w->vm.currency[0]);
    int stats_w = measure_text_w(g->dc, g->f_mono, stats_str) + sc(g, 18);
    int stats = width - pad - stats_w;
    if (stats < pad + sc(g, 180)) stats = pad + sc(g, 180);
    snprintf(line, sizeof(line), "%s   \xC2\xB7   %s   \xC2\xB7   %s",
             w->top_code, w->cur_level ? w->lex_seg[5] : w->lex_seg[6], w->space_name);
    draw_text_u8(g->dc,g->f_h2,th->ink,pad,0,stats-sc(g,10),title,DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,line);
    draw_text_u8(g->dc,g->f_mono,th->muted,stats,0,width-pad,title,DT_VCENTER | DT_RIGHT | DT_SINGLELINE,stats_str);
    int status = sc(g,34);
    int scene_top=draw_room_features(app,g,pad,title,width-pad);
    draw_view(app,g,pad,scene_top,width-pad,y-status);
    draw_text_u8(g->dc,g->f_body,th->ink,pad,y-status,width-pad,y,
                 DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,app->banner_note);
    for (int i=0; i<(int)w->exit_count; ++i) {
        const DsExitView *e=&w->exits[i];
        int row_cols = rows == 1 ? (int)w->exit_count : cols;
        if (row_cols < 1) row_cols = 1;
        int cell=(width-2*pad+sc(g,6))/row_cols;
        int x=pad+(i%cols)*cell, top=y+(i/cols)*row;
        int right=x+cell-sc(g,6), bot=top+row-sc(g,3);
        bool ahead=e->way==app->facing;
        draw_rect(g->dc,x,top,right,bot,ahead ? th->tab_act : th->ribbon);
        char key[12]="";
        if (i<6) snprintf(key,sizeof(key),"[%s]  ",exit_key(i));
        if (e->to_body_id!=DS_NONE_U16)
            snprintf(line,sizeof(line),"%s%u fuel  ·  %u ticks",key,e->fuel_cost,e->travel_ticks);
        else if (ds_encounter_chance(w,i))
            snprintf(line,sizeof(line),"%s%s  ·  %u%% risk",key,g_way_names[e->way%7],ds_encounter_chance(w,i));
        else
            snprintf(line,sizeof(line),"%s%s  ·  %u sq%s",key,g_way_names[e->way%7],e->squares,ahead ? "  ·  Ahead" : "");
        int mid=(top+bot)/2;
        UINT fmt=DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_VCENTER;
        COLORREF route = choice_color(g, DS_HIT_EXIT);
        draw_text_u8(g->dc,g->f_caps,route,x+3,top,right-3,mid,fmt,line);
        draw_text_u8(g->dc,g->f_body_bold,th->ink,x+3,mid,right-3,bot,fmt,e->dest_label);
        draw_frame(g->dc,x,top,right,bot,is_hot(app,DS_HIT_EXIT,i) ? route : th->border,2);
        add_hit(app,x,top,right,bot,DS_HIT_EXIT,(uint8_t)i,0);
    }
}

#include "ds_survey.inc"

static void draw_bearings(DsHudApp *app,const DsGfx *g,int left,int top,int right,int bottom,bool column) {
    static const char *const relative[]={"Left","Behind","Right"};
    int gap=sc(g,8), caption=sc(g,28);
    int tile_h=column ? (bottom-top-2*gap)/3 : bottom-top;
    int tile_w=column ? right-left : (right-left-2*gap)/3;
    if (tile_h<caption+sc(g,39) || tile_w<sc(g,83)) return;
    for (int i=0;i<3;++i) {
        uint8_t facing=(uint8_t)((app->facing+3-i)&3);
        int x=left+(column ? 0 : i*(tile_w+gap));
        int y=top+(column ? i*(tile_h+gap) : 0);
        RECT picture={x,y,x+tile_w,y+tile_h-caption};
        bool hot=is_hot(app,DS_HIT_VIEW_BEARING,facing);
        COLORREF ink=ds_cardinal_color(facing,g->dark_mode);
        if (!ds_wireframe_draw(g->dc,picture,&app->world,facing,app->pos_x,app->pos_y,g->dark_mode))
            draw_rect(g->dc,x,y,picture.right,picture.bottom,g->th->bg_alt);
        draw_rect(g->dc,x,picture.bottom,picture.right,y+tile_h,hot ? g->th->tab_act : g->th->ribbon);
        draw_frame(g->dc,x,y,picture.right,y+tile_h,hot ? ink : g->th->border,1);
        char label[44];
        snprintf(label,sizeof(label),"%s  ·  %s",relative[i],g_way_names[facing]);
        draw_text_u8(g->dc,g->f_caps,ink,x+sc(g,3),picture.bottom,picture.right-sc(g,3),y+tile_h,
                     DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,label);
        if (!app->walk.active && !app->hall_step)
            add_hit(app,x,y,picture.right,y+tile_h,DS_HIT_VIEW_BEARING,facing,0);
    }
}

static void draw_site_routes(DsHudApp *app,const DsGfx *g,uint32_t site,int left,int top,int right,int bottom) {
    const DsWorld *w=&app->world;
    const DsTheme *th=g->th;
    int width=right-left,height=bottom-top;
    if (width<sc(g,170) || height<sc(g,130)) return;
    int x=(left+right)/2,y=(top+bottom)/2;
    int half_width=plan_min(sc(g,96),(width-sc(g,36))/6),half_height=sc(g,22);
    int reach_x=plan_min(sc(g,250),width/2-half_width-sc(g,8));
    int reach_y=plan_min(sc(g,150),height/2-half_height-sc(g,28));
    UINT fmt=DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_END_ELLIPSIS;
    draw_text_u8(g->dc,g->f_keys,th->muted,left+sc(g,8),top+sc(g,5),right-sc(g,8),top+sc(g,28),
                 DT_SINGLELINE|DT_VCENTER,"↑ North  •  Routes out of this site");
    const DsSiteIndex *range=&w->planet.index[site];
    unsigned used=0;
    int crossing_y=bottom-sc(g,30);
    for (uint32_t i=range->links;i<range->mechs;++i) {
        const DsLinkRec *link=&w->planet.links[w->planet.refs[i]];
        if (link->to_body_id!=DS_NONE_U16 || link->from_site==link->to_site) continue;
        bool forward=link->from_site==site;
        unsigned way=forward ? link->way : link->back_way;
        uint32_t dest=forward ? link->to_site : link->from_site;
        char name[64];
        ds_world_site_label(w,dest,name,sizeof(name));
        unsigned state=ds_world_link_state(w,link);
        bool closed=state==1 || state==2;
        if (way>=4) {
            char crossing[120];
            snprintf(crossing,sizeof(crossing),"%s  •  %s  •  %u sq",
                     closed ? "Closed regional crossing" : "Regional crossing",name,link->squares);
            if (crossing_y>y+half_height) {
                draw_text_u8(g->dc,g->f_table,closed ? th->accent : th->ink,left+sc(g,8),crossing_y,
                             right-sc(g,8),crossing_y+sc(g,24),DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,crossing);
                crossing_y-=sc(g,26);
            }
            continue;
        }
        if (used&(1u<<way)) continue;
        used|=1u<<way;
        int tx=x+grid_dx[way]*reach_x,ty=y+grid_dy[way]*reach_y;
        POINT a={x+grid_dx[way]*half_width,y+grid_dy[way]*half_height};
        POINT b={tx-grid_dx[way]*half_width,ty-grid_dy[way]*half_height};
        draw_plan_passage(g,a,b,true,closed,link->back_way==0xff,false,false);
        draw_rect(g->dc,tx-half_width,ty-half_height,tx+half_width,ty+half_height,th->bg);
        draw_frame(g->dc,tx-half_width,ty-half_height,tx+half_width,ty+half_height,th->border,1);
        draw_text_u8(g->dc,g->f_caps,th->ink,tx-half_width+sc(g,4),ty-half_height,tx+half_width-sc(g,4),
                     ty+half_height,fmt,name);
    }
    draw_rect(g->dc,x-half_width,y-half_height,x+half_width,y+half_height,th->tab_act);
    draw_frame(g->dc,x-half_width,y-half_height,x+half_width,y+half_height,th->accent,2);
    char name[64];
    ds_world_site_label(w,site,name,sizeof(name));
    draw_text_u8(g->dc,g->f_caps,th->ink,x-half_width+sc(g,4),y-half_height,x+half_width-sc(g,4),y,fmt,name);
    draw_text_u8(g->dc,g->f_caps,th->accent,x-half_width,y,x+half_width,y+half_height,fmt,
                 site==w->cur_site->site_id ? "Party here" : "Selected site");
}

#include "ds_atlas.inc"

static void draw_live_map(DsHudApp *app, const DsGfx *g, int cx, int cy, int rr, int bot) {
    DsWorld *w = &app->world;
    HDC dc = g->dc;
    const DsTheme *th = g->th;

    int top = cy;
    int mw = rr - cx, mh = bot - top;
    draw_rect(dc, cx, top, rr, bot, th->bg_alt);
    draw_frame(dc, cx, top, rr, bot, th->border, 1);

    if (app->zoom_tier == 0u) {
        static const double angles[] = {2.62, 4.24, 5.42, .28, 2.34, 5.84};
        unsigned count=plan_min((int)w->sys.body_count,_countof(angles));
        if (!count || mw<sc(g,200) || mh<sc(g,160)) return;
        int x=cx+mw/2,y=top+mh/2+sc(g,12);
        int rx=mw/2-sc(g,93), ry=mh/2-sc(g,52);
        int bw=sc(g,66), bh=sc(g,23);
        unsigned farthest=1;
        for (unsigned i=0;i<count;++i)
            if (w->sys.bodies[i].orbit_au_x100>farthest) farthest=w->sys.bodies[i].orbit_au_x100;
        POINT nodes[6];
        HPEN pen=CreatePen(PS_SOLID,1,th->border);
        HGDIOBJ old_pen=SelectObject(dc,pen), old_brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
        for (unsigned i=0;i<count;++i) {
            double radius=sqrt(w->sys.bodies[i].orbit_au_x100/(double)farthest);
            int a=(int)lround(rx*radius), b=(int)lround(ry*radius);
            if (a>0 && b>0) Ellipse(dc,x-a,y-b,x+a,y+b);
            nodes[i]=(POINT){x+(int)lround(a*cos(angles[i])),y+(int)lround(b*sin(angles[i]))};
        }
        SelectObject(dc,old_brush);
        SelectObject(dc,old_pen);
        DeleteObject(pen);
        draw_rect(dc,x-sc(g,4),y-sc(g,4),x+sc(g,4),y+sc(g,4),th->accent);
        for (uint32_t i=0;i<w->sys.orbit_count;++i) {
            const DsOrbitalEdge *e=&w->sys.orbits[i];
            if (e->from_body>=count || e->to_body>=count) continue;
            POINT a=nodes[e->from_body],b=nodes[e->to_body];
            bool local=e->from_body==w->planet.body_id || (!(e->flags&1) && e->to_body==w->planet.body_id);
            COLORREF ink=local ? th->accent : th->muted;
            draw_line(dc,a.x,a.y,b.x,b.y,ink,local ? 2 : 1);
            if (e->flags&1) {
                POINT from={a.x+(b.x-a.x)/2,a.y+(b.y-a.y)/2};
                POINT toward={a.x+(b.x-a.x)*4/5,a.y+(b.y-a.y)*4/5};
                passage_chevron(g,from,toward,ink);
            }
            int mx=(a.x+b.x)/2,my=(a.y+b.y)/2-sc(g,14);
            char price[32];
            snprintf(price,sizeof(price),"%u fuel",e->fuel_cost);
            int half=measure_text_w(dc,g->f_keys,price)/2+sc(g,5);
            draw_rect(dc,mx-half,my-sc(g,10),mx+half,my+sc(g,10),th->bg_alt);
            draw_text_u8(dc,g->f_keys,ink,mx-half,my-sc(g,11),mx+half,my+sc(g,11),
                         DT_CENTER|DT_SINGLELINE|DT_VCENTER,price);
        }
        for (unsigned i=0;i<count;++i) {
            POINT p=nodes[i];
            bool here=i==w->planet.body_id;
            COLORREF ink=here ? th->accent : th->ink;
            draw_rect(dc,p.x-bw,p.y-bh,p.x+bw,p.y+bh,here ? th->tab_act : th->bg);
            draw_frame(dc,p.x-bw,p.y-bh,p.x+bw,p.y+bh,ink,here ? 2 : 1);
            draw_text_u8(dc,g->f_caps,ink,p.x-bw+sc(g,4),p.y-bh,p.x+bw-sc(g,4),p.y,
                         DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS,
                         ds_bin_str(&w->sys.bin,w->sys.bodies[i].name,NULL));
            char orbit[32];
            snprintf(orbit,sizeof(orbit),"%.2f AU",w->sys.bodies[i].orbit_au_x100/100.0);
            draw_text_u8(dc,g->f_table,ink,p.x-bw,p.y,p.x+bw,p.y+bh,DT_CENTER|DT_SINGLELINE|DT_VCENTER,orbit);
            if (here) add_hit(app,p.x-bw,p.y-bh,p.x+bw,p.y+bh,DS_HIT_MAP_SCALE,1,0);
        }
        draw_text_u8(dc,g->f_caps,th->muted,cx+sc(g,12),top+sc(g,6),rr-sc(g,12),top+sc(g,34),
                     DT_SINGLELINE|DT_VCENTER,"Orbital chart   ·   Distance from star   ·   Arrow marks a one-way route");
    } else if (app->zoom_tier <= 2u) {
        draw_planet_atlas(app,g,cx,top,rr,bot);
    } else if (app->zoom_tier == 3) {
        draw_country_atlas(app,g,cx,top,rr,bot);
    } else if (app->zoom_tier == 4) {
        draw_region_atlas(app,g,cx,top,rr,bot);
    } else if (app->zoom_tier==5) {
        draw_site_routes(app,g,atlas_site(app),cx,top,rr,bot);
    } else if (w->cur_level) {
        draw_survey(app, g, cx, top, rr, bot);
    } else {
        draw_text_u8(dc,g->f_body,th->muted,cx+sc(g,18),top+sc(g,18),rr-sc(g,18),bot-sc(g,18),
                     DT_WORDBREAK,"This site has no surveyed dungeon. Open Site to see its outgoing routes.");
    }
}

/* =========================================================================
 * Masthead, action tray and main paint pass
 * ========================================================================= */

static void draw_masthead(DsHudApp *app, const DsGfx *g, const DsWorld *w, int width, int t, int b, int pad) {
    const COLORREF navy = RGB(24, 47, 60), gold = RGB(246, 195, 114), cream = RGB(255, 249, 229);
    const COLORREF pill_bg = RGB(31, 58, 73), pill_hot = RGB(39, 71, 89), pill_act = RGB(45, 79, 98);
    const COLORREF pill_edge = RGB(74, 106, 124);
    int x = pad + sc(g, 20), y = (t + b) / 2, r = sc(g, 17);
    HDC dc = g->dc;
    draw_rect(dc, t, t, width - t, b, navy);
    draw_rect(dc, t, b, width - t, b + sc(g, 2), gold);
    HPEN pen = CreatePen(PS_SOLID, 1, gold);
    HGDIOBJ op = SelectObject(dc, pen), ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, x - r + 3, y - r + 3, x + r - 2, y + r - 2);
    for (int side = -1; side <= 1; side += 2) {
        for (int dy = -1; dy <= 1; dy += 2) {
            draw_line(dc, x + side * r, y, x + side * r / 4, y + dy * r / 4, gold, 1);
            draw_line(dc, x, y + dy * r, x + side * r / 4, y + dy * r / 4, gold, 1);
        }
    }
    SelectObject(dc, ob);
    SelectObject(dc, op);
    DeleteObject(pen);
    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
    x += r + sc(g, 12);
    int end = x + measure_text_w(dc, g->f_brand, "DEEPSKY") + sc(g, 8);
    draw_text_u8(dc, g->f_brand, cream, x, t, end, b, fmt, "DEEPSKY");
    draw_text_u8(dc, g->f_body_bold, gold, end, t, end + sc(g, 30), b, fmt, "v3");
    x = end + sc(g, 42);
    draw_line(dc, x, t + sc(g, 12), x, b - sc(g, 12), gold, 1);
    char place[64];
    snprintf(place, sizeof(place), "%s", w->top_code);
    x += sc(g, 18);
    end = x + measure_text_w(dc, g->f_h2, place) + sc(g, 8);
    draw_text_u8(dc, g->f_h2, cream, x, t, end, b, fmt, place);

    struct { const char *label; uint8_t hit; bool active; } btns[3] = {
        { "Worlds [F8]",   DS_HIT_MAST_WORLDS,   app->book_side == DS_BOOK_ARCHIVE && app->right_page == DS_RPAGE_WORLDS },
        { "Theme [F9]",    DS_HIT_MAST_THEME,    g->dark_mode },
        { "Settings [F10]",DS_HIT_MAST_SETTINGS, app->book_side == DS_BOOK_ARCHIVE && app->right_page == DS_RPAGE_SETTINGS }
    };
    int gap = sc(g, 8), inset = (b - t) >= sc(g, 50) ? sc(g, 10) : sc(g, 6);
    int by0 = t + inset, by1 = b - inset, right = width - pad;
    for (int i = 2; i >= 0; --i) {
        int bw = measure_text_w(dc, g->f_keys, btns[i].label) + sc(g, 20);
        int bx0 = right - bw;
        if (bx0 < end + sc(g, 16)) break;
        bool hot = is_hot(app, btns[i].hit, 0);
        COLORREF fill = btns[i].active ? pill_act : hot ? pill_hot : pill_bg;
        COLORREF edge = btns[i].active || hot ? gold : pill_edge;
        COLORREF txt  = btns[i].active ? gold : cream;
        draw_rect(dc, bx0, by0, right, by1, fill);
        draw_frame(dc, bx0, by0, right, by1, edge, 1);
        if (btns[i].active) draw_rect(dc, bx0 + 1, by1 - sc(g, 2), right - 1, by1, gold);
        draw_text_u8(dc, g->f_keys, txt, bx0, by0, right, by1, DT_SINGLELINE | DT_CENTER | DT_VCENTER, btns[i].label);
        add_hit(app, bx0, by0, right, by1, btns[i].hit, 0, 0);
        right = bx0 - gap;
    }
}
static unsigned page_for(const PanePage *pages, unsigned tab) {
    for (unsigned page=0; page<3; ++page)
        for (unsigned i=0;i<pages[page].count;++i)
            if (pages[page].tab[i]==tab) return page;
    return 0;
}

static void open_page(DsHudApp *app, bool archive, unsigned page) {
    const PanePage *pages=archive ? archive_pages : action_pages;
    uint8_t *tab=archive ? &app->right_page : &app->left_tab;
    uint8_t *memory=archive ? app->right_memory : app->left_memory;
    unsigned current=page_for(pages,*tab);
    for (uint8_t i=0;i<pages[current].count;++i)
        if (*tab==pages[current].tab[i]) memory[current]=i;
    *tab=pages[page].tab[memory[page]];
    app->book_side=archive ? DS_BOOK_ARCHIVE : DS_BOOK_ACTION;
}

static void switch_book_side(DsHudApp *app, enum DsBookSide side) {
    app->book_side=side;
    app->expanded=false;
    app->hit_count=0;
    app->focus_kind=DS_HIT_NONE;
    app->scroll=0;
}

static void show_dispatch(DsHudApp *app) {
    switch_book_side(app,DS_BOOK_ACTION);
    app->left_tab = DS_LTAB_DISPATCH;
}

static void chapter_tabs(DsHudApp *app, const DsGfx *g, int left, int right, int top, int bottom, bool archive) {
    const PanePage *pages = archive ? archive_pages : action_pages;
    unsigned active = page_for(pages, archive ? app->right_page : app->left_tab);
    bool current = archive == (app->book_side == DS_BOOK_ARCHIVE);
    uint8_t side_hit = archive ? DS_HIT_SIDE_ARCHIVE : DS_HIT_SIDE_ACTION;
    const char *side = archive ? "Archive [F7]" : "Action [F6]";
    int badge_w = measure_text_w(g->dc, g->f_keys, side) + sc(g, 18);
    if (right - left <= badge_w + sc(g, 240)) {
        side = archive ? "Archive" : "Action";
        badge_w = measure_text_w(g->dc, g->f_keys, side) + sc(g, 14);
    }
    if (right - left > badge_w + sc(g, 210)) {
        bool hot = is_hot(app, side_hit, 0);
        int bx1 = left + badge_w;
        draw_rect(g->dc, left, top, bx1, bottom, current ? g->th->ribbon : hot ? g->th->tab_act : g->th->bg);
        draw_frame(g->dc, left, top, bx1, bottom, current || hot ? g->th->accent : g->th->border, 1);
        if (current) draw_rect(g->dc, left, top, left + sc(g, 3), bottom, g->th->accent);
        draw_text_u8(g->dc, g->f_keys, current ? g->th->accent : g->th->muted, left + sc(g, 4), top, bx1 - sc(g, 4),
                     bottom, DT_SINGLELINE | DT_CENTER | DT_VCENTER, side);
        add_hit(app, left, top, bx1, bottom, side_hit, 0, 0);
        left = bx1 + sc(g, 6);
    }
    int gap = sc(g, 4), span = right - left + gap;
    for (unsigned i = 0; i < 3; ++i) {
        int x = left + (int)i * span / 3, end = left + (int)(i + 1) * span / 3 - gap;
        bool selected = current && active == i;
        draw_rect(g->dc, x, top, end, bottom, selected ? g->th->tab_act : current ? g->th->bg_alt : g->th->bg);
        draw_frame(g->dc, x, top, end, bottom, selected ? g->th->accent : g->th->border, 1);
        if (selected) draw_rect(g->dc, x, bottom - sc(g, 3), end, bottom, g->th->accent);
        draw_text_u8(g->dc, g->f_caps, selected ? g->th->ink : g->th->muted, x + sc(g, 4), top, end - sc(g, 4), bottom,
                     DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, pages[i].title);
        add_hit(app, x, top, end, bottom, archive ? DS_HIT_ARCHIVE_PAGE : DS_HIT_LEFT_PAGE, (uint8_t)i, 0);
    }
}

static COLORREF gauge_color(const DsGfx *g, unsigned idx, unsigned val) {
    const DsTheme *th = g->th;
    switch (idx) {
    case 0: return val >= 50u ? th->accent : th->water;
    case 1: return val <= 35u ? th->accent : th->ok;
    case 2: return val < 50u  ? th->accent : th->ok;
    case 3: return val == 0u  ? th->accent : val < 50u ? th->water : th->ok;
    default: return val >= 3u ? th->accent : val <= 1u ? th->ok : th->water;
    }
}

static void draw_sidebar_status(const DsHudApp *app, const DsGfx *g, int x, int edge, int y, int bottom) {
    const DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    int r = edge - sc(g, 8);
    if (r - x < sc(g, 118) || bottom - y < sc(g, 215)) return;
    y += sc(g, 10);
    draw_line(g->dc, x, y, r, y, th->border, 1);
    y += sc(g, 8);
    int hdr_h = sc(g, 20), row_h = sc(g, 18), bar_h = sc(g, 5);
    draw_text_u8(g->dc, g->f_table_head, th->muted, x + sc(g, 2), y, r, y + hdr_h,
                 DT_SINGLELINE | DT_VCENTER, "ROOM");
    y += hdr_h + sc(g, 4);
    const char *const names[4] = {"Water", "Light", "Air", "Power"};
    unsigned vals[4] = {w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_LIGHT],
                        w->vm.space_ch[DS_SPCH_AIR], w->vm.space_ch[DS_SPCH_POWER]};
    for (unsigned i = 0; i < 4u && y + row_h + bar_h + sc(g, 6) <= bottom; ++i) {
        char pct[12];
        snprintf(pct, sizeof(pct), "%u%%", vals[i]);
        COLORREF col = gauge_color(g, i, vals[i]);
        draw_text_u8(g->dc, g->f_caps, th->muted, x + sc(g, 2), y, r - sc(g, 38), y + row_h,
                     DT_SINGLELINE | DT_VCENTER, names[i]);
        draw_text_u8(g->dc, g->f_num, col, r - sc(g, 42), y, r, y + row_h,
                     DT_SINGLELINE | DT_RIGHT | DT_VCENTER, pct);
        y += row_h + sc(g, 1);
        int bw = r - (x + sc(g, 2));
        int fill = bw * (int)(vals[i] > 100u ? 100u : vals[i]) / 100;
        draw_rect(g->dc, x + sc(g, 2), y, r, y + bar_h, th->ribbon);
        if (fill > 0) draw_rect(g->dc, x + sc(g, 2), y, x + sc(g, 2) + fill, y + bar_h, col);
        y += bar_h + sc(g, 7);
    }
    if (y + row_h + sc(g, 6) <= bottom) {
        unsigned danger = w->cur_site ? w->cur_site->danger_tier : 0u;
        char tier[20];
        snprintf(tier, sizeof(tier), "Tier %u", danger);
        draw_text_u8(g->dc, g->f_caps, th->muted, x + sc(g, 2), y, r - sc(g, 46), y + row_h,
                     DT_SINGLELINE | DT_VCENTER, "Danger");
        draw_text_u8(g->dc, g->f_num, gauge_color(g, 4u, danger), r - sc(g, 52), y, r, y + row_h,
                     DT_SINGLELINE | DT_RIGHT | DT_VCENTER, tier);
        y += row_h + sc(g, 10);
    }
    DsDispatch lead;
    if (ds_world_dispatch(w, &lead) && y + sc(g, 74) <= bottom) {
        draw_line(g->dc, x, y, r, y, th->border, 1);
        y += sc(g, 8);
        draw_text_u8(g->dc, g->f_table_head, th->muted, x + sc(g, 2), y, r, y + hdr_h,
                     DT_SINGLELINE | DT_VCENTER, "DISPATCH");
        y += hdr_h + sc(g, 2);
        draw_text_u8(g->dc, g->f_caps, th->ink, x + sc(g, 2), y, r, y + row_h,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, lead.title);
        y += row_h + sc(g, 2);
        char status[36];
        COLORREF scol = th->muted;
        if (lead.state == DS_DISPATCH_OPEN) {
            unsigned found = (lead.seal_read ? 1u : 0u) + (lead.thread_read ? 1u : 0u);
            snprintf(status, sizeof(status), "Clues %u / 2", found);
            scol = found == 2u ? th->ok : th->accent;
        } else if (lead.state == DS_DISPATCH_FOUND) {
            snprintf(status, sizeof(status), "Original in hand");
            scol = th->ok;
        } else if (lead.state == DS_DISPATCH_PUBLISHED) {
            snprintf(status, sizeof(status), "Published \xC2\xB7 Watch");
            scol = th->ok;
        } else {
            snprintf(status, sizeof(status), "Sold for coin");
        }
        draw_text_u8(g->dc, g->f_keys, scol, x + sc(g, 2), y, r, y + row_h,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, status);
    }
}

static int book_sidebar(DsHudApp *app, const DsGfx *g, int x, int edge, int top, int bottom) {
    bool archive = app->book_side == DS_BOOK_ARCHIVE;
    const PanePage *pages = archive ? archive_pages : action_pages;
    unsigned selected = archive ? app->right_page : app->left_tab;
    const PanePage *page = &pages[page_for(pages,selected)];
    int step = sc(g,39), y = top;
    draw_line(g->dc,edge,top,edge,bottom,g->th->border,1);
    for (unsigned i=0;i<page->count;++i) {
        uint8_t tab = page->tab[i];
        const char *label = archive ? g_right_pages[tab] : g_left_tabs[tab];
        bool active = tab == selected;
        draw_rect(g->dc,x,y,edge-sc(g,4),y+step-sc(g,4),active ? g->th->tab_act : g->th->bg_alt);
        if (active) draw_rect(g->dc,x,y,x+sc(g,3),y+step-sc(g,4),g->th->accent);
        draw_text_u8(g->dc,g->f_caps,active ? g->th->ink : g->th->muted,x+sc(g,9),y,edge-sc(g,9),
                     y+step-sc(g,4),DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,label);
        add_hit(app,x,y,edge-sc(g,4),y+step-sc(g,4),archive ? DS_HIT_RIGHT_PAGE : DS_HIT_LEFT_TAB,tab,0);
        y += step;
    }
    if (archive && selected == DS_RPAGE_CHAR) {
        y += sc(g,14);
        int height = sc(g,32);
        for (uint8_t i=0;i<DS_PARTY_SIZE && y+height<=bottom;++i) {
            bool active = i == app->viewed_hero;
            char label[64];
            snprintf(label,sizeof(label),"%s [F%u]",app->world.vm.actors[i].base.name,i+1);
            if (active) draw_rect(g->dc,x,y,edge-sc(g,4),y+height,g->th->ribbon);
            draw_text_u8(g->dc,g->f_caps,active ? g->th->accent : g->th->ink,x+sc(g,9),y,edge-sc(g,9),
                         y+height,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,label);
            add_hit(app,x,y,edge-sc(g,4),y+height,DS_HIT_HERO,i,0);
            y += height;
        }
    } else if (!archive) {
        draw_sidebar_status(app, g, x, edge, y, bottom);
    }
    return y;
}

static int view_tabs(DsHudApp *app, const DsGfx *g, int left, int top, int right,
                     const char *const *labels, unsigned count, unsigned selected, uint8_t hit) {
    int gap = sc(g,4), height = sc(g,31), span = right-left+gap;
    for (unsigned i=0;i<count;++i) {
        int x = left+(int)i*span/(int)count, end = left+(int)(i+1)*span/(int)count-gap;
        bool active = i == selected;
        draw_rect(g->dc,x,top,end,top+height,active ? g->th->tab_act : g->th->bg_alt);
        draw_frame(g->dc,x,top,end,top+height,active ? g->th->accent : g->th->border,1);
        if (active) draw_rect(g->dc,x,top+height-sc(g,3),end,top+height,g->th->accent);
        draw_text_u8(g->dc,g->f_caps,active ? g->th->ink : g->th->muted,x+gap,top,end-gap,top+height,
                     DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_END_ELLIPSIS,labels[i]);
        add_hit(app,x,top,end,top+height,hit,(uint8_t)i,0);
    }
    return top + height + sc(g,13);
}

static const char *const *action_views(const DsHudApp *app, unsigned *count) {
    switch (app->left_tab) {
    case DS_LTAB_WAYS: *count=_countof(g_rail_routes); return g_rail_routes;
    case DS_LTAB_EXHIBIT: *count=_countof(g_rail_encounter); return g_rail_encounter;
    case DS_LTAB_SCENE:
        if (app->world.cur_lock || app->world.clue_prose[0]) {
            *count=_countof(g_rail_scene);
            return g_rail_scene;
        }
        break;
    }
    *count=0;
    return NULL;
}

static unsigned map_scale_index(const DsHudApp *app) {
    unsigned scale=0;
    while (scale+1 < _countof(map_scales) && map_scales[scale] < app->zoom_tier) ++scale;
    return scale;
}

static void cycle_book(DsHudApp *app, bool chapters, int direction) {
    bool archive=app->book_side==DS_BOOK_ARCHIVE;
    const PanePage *pages=archive ? archive_pages : action_pages;
    uint8_t *section=archive ? &app->right_page : &app->left_tab;
    unsigned page=page_for(pages,*section);
    if (chapters) {
        int next=((archive ? 3 : 0)+(int)page+6+direction)%6;
        open_page(app,next>=3,(unsigned)(next%3));
    } else {
        int count=pages[page].count;
        int i=0;
        while (i+1<count && pages[page].tab[i]!=*section) ++i;
        *section=pages[page].tab[(i+count+direction)%count];
    }
    switch_book_side(app,app->book_side);
}

static void cycle_view(DsHudApp *app, int direction) {
    uint8_t *selected;
    unsigned count=0;
    if (app->book_side==DS_BOOK_ACTION) {
        action_views(app,&count);
        selected=&app->action_section[app->left_tab];
    } else if (app->right_page==DS_RPAGE_MAP) {
        int n=(int)_countof(map_scales);
        app->zoom_tier=map_scales[((int)map_scale_index(app)+n+direction)%n];
        app->browsing=false;
        return;
    } else {
        if (app->right_page==DS_RPAGE_CHAR) count=_countof(g_rail_char);
        if (app->right_page==DS_RPAGE_RECORD) count=_countof(g_rail_record);
        selected=&app->rail_sec[app->right_page];
    }
    if (count) *selected=(uint8_t)(((int)*selected+(int)count+direction)%(int)count);
}

static void welcome(DsHudApp *app) {
    const DsWorld *w = &app->world;
    DsDispatch lead;
    if (!w->has_delta_file && ds_world_dispatch(w,&lead) && lead.state == DS_DISPATCH_OPEN) {
        snprintf(app->banner_note,sizeof(app->banner_note),"A notice on the hub board asks for help with %s.",
                 lead.title);
        return;
    }
    if (!w->has_delta_file && !ds_world_at_port(w)) {
        if (w->cur_level && w->cur_space && w->cur_space->space_id == 0u) {
            snprintf(app->banner_note, sizeof(app->banner_note),
                     "The party arrives at the hub room (%s) of %s.", w->space_name, w->lex_seg[5]);
        } else {
            snprintf(app->banner_note, sizeof(app->banner_note),
                     "The party arrives at %s.", w->lex_seg[5]);
        }
        return;
    }
    if (w->cur_level && w->cur_space && w->cur_space->space_id == 0u) {
        snprintf(app->banner_note, sizeof(app->banner_note), "The party %s the hub room (%s) of %s.",
                 w->has_delta_file ? "resumes at" : "arrives at", w->space_name, w->lex_seg[5]);
    } else {
        snprintf(app->banner_note, sizeof(app->banner_note), "The party %s %s.",
                 w->has_delta_file ? "resumes at" : "arrives at", w->space_name);
    }
}

static void load_world_choice(DsHudApp *app) {
    unsigned slot = app->pending_id;
    if (slot >= app->module_count) return;
    const DsModuleInfo *mod = &app->modules[slot];
    if (mod->system_id == app->world.system_id &&
        mod->content_hash == app->world.sys.bin.header->content_hash) return;
    DsHudApp *next = calloc(1, sizeof(*next));
    if (!next) {
        snprintf(app->banner_note, sizeof(app->banner_note), "Could not allocate the new journey.");
        return;
    }
    if (!ds_world_open_module(&next->world, mod->dir, mod->system_id, mod->name,
                              &next->viewed_hero, &next->pos_x, &next->pos_y, &next->facing)) {
        snprintf(app->banner_note, sizeof(app->banner_note), "Could not open %s. %.125s",
                 mod->name, next->world.last_err);
    } else if (ds_world_save_delta(&app->world, app->viewed_hero, app->pos_x, app->pos_y, app->facing) != DS_BIN_OK) {
        snprintf(app->banner_note, sizeof(app->banner_note), "Could not save the current journey. World change canceled.");
        ds_world_close(&next->world);
    } else {
        next->combat_policy = app->combat_policy;
        ds_world_close(&app->world);
        *app = *next;
        app->module_count = ds_world_scan_modules(app->modules, DS_MAX_MODULES);
        app->world.vm.datalog = &app->world.datalog;
        if (!app->world.cur_level) app->world.cur_space = &app->world.synth_space;
        app->left_tab = DS_LTAB_VIEW;
        app->right_page = DS_RPAGE_MAP;
        app->zoom_tier = 6;
        app->facing &= 3u;
        if (!on_room_grid(app->world.cur_space, app->pos_x, app->pos_y)) app->pos_x = app->pos_y = 0;
        welcome(app);
        if (ds_party_threat(&app->world)) {
            app->combat = DS_COMBAT_ACTIVE;
            snprintf(app->combat_intro, sizeof(app->combat_intro), "The encounter resumes.");
            show_combat(app);
        }
    }
    free(next);
}
/* Use the same colors and shortcut numbers in the scene and the tray. */
static void choice(DsHudApp *app, const DsGfx *g, int l, int t, int r, int b, uint8_t kind, uint8_t id,
                   const char *title, const char *detail) {
    const DsTheme *th = g->th;
    COLORREF color = choice_color(g, kind);
    bool hot = is_hot(app, kind, id);
    bool narrow = r - l < sc(g, 196);
    int badge = sc(g, r-l<sc(g,108) ? 22 : narrow ? 28 : 36), gap = sc(g, narrow ? 5 : 9);
    char key[8];
    if (kind == DS_HIT_REFUEL)
        strcpy(key, "F");
    else if (kind == DS_HIT_PORT)
        strcpy(key, "P");
    else if (kind == DS_HIT_EXIT)
        strcpy(key, exit_key(id));
    else
        snprintf(key, sizeof(key), "%u", id + 1u);
    draw_rect(g->dc, l, t, r, b, hot ? color : th->bg_alt);
    draw_rect(g->dc, l, t, l + badge, b, hot ? th->bg_alt : color);
    draw_frame(g->dc, l, t, r, b, color, hot ? sc(g, 3) : 1);
    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
    draw_text_u8(g->dc, g->f_h2, hot ? color : th->bg_alt, l, t, l + badge, b, DT_CENTER | fmt, key);
    int x = l + badge + gap, right = r - gap, mid = (t + b) / 2 + sc(g, 3);
    HFONT font = measure_text_w(g->dc, g->f_h2, title) <= right - x ? g->f_h2 : g->f_body_bold;
    if (measure_text_w(g->dc, font, title) > right - x) font = g->f_caps;
    draw_text_u8(g->dc, font, hot ? th->bg_alt : th->ink, x, t, right, mid,
                 DT_SINGLELINE | DT_END_ELLIPSIS | DT_BOTTOM, title);
    draw_text_u8(g->dc, g->f_caps, hot ? th->bg_alt : th->muted, x, mid, right, b, DT_SINGLELINE | DT_END_ELLIPSIS,
                 detail);
    add_hit(app, l, t, r, b, kind, id, 0);
}

static void draw_goals(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    int gap = sc(g, 9), height = sc(g, 64);
    if (right - left > sc(g, 720)) right = left + sc(g, 720);
    int capacity=(bottom-top+gap)/(height+gap);
    if (capacity < 1) return;
    app->scroll_max=capacity < DS_GOAL_COUNT ? DS_GOAL_COUNT-capacity : 0;
    if (app->focus_kind==DS_HIT_ACTION) {
        int selected=app->focus_param;
        if (app->scroll>selected) app->scroll=selected;
        else if (selected>=app->scroll+capacity) app->scroll=selected-capacity+1;
    }
    if (app->scroll>app->scroll_max) app->scroll=app->scroll_max;
    for (uint8_t i = (uint8_t)app->scroll; i < DS_GOAL_COUNT && top + height <= bottom; ++i) {
        char note[96];
        const char *label = ds_party_preview(&app->world, i, note, sizeof(note));
        choice(app,g,left,top,right,top+height,DS_HIT_ACTION,i,label,note);
        top += height + gap;
    }
}

static void draw_port(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    DsWorld *w=&app->world;
    int row=sc(g,28), y=top;
    char line[192];
    if (ds_world_at_port(w)) {
        if (y+row*2<=bottom) {
            choice(app,g,left,y,right,y+row*2,DS_HIT_REFUEL,0,"Refuel","Up to 20 units · 1 coin per unit · 1 tick");
            y+=row*2+sc(g,6);
        }
    } else if (w->planet.body_id==0) {
        if (app->combat == DS_COMBAT_ACTIVE) {
            draw_text_u8(g->dc,g->f_body,g->th->muted,left,y,right,y+row,DT_SINGLELINE,
                         "Finish the encounter before departing for the spaceport.");
            return;
        }
        uint32_t cost=ds_world_port_ticks(w);
        if (cost!=UINT32_MAX && y+row*2<=bottom) {
            int btn_r = plan_min(right, left + sc(g, 640));
            if (cost >= 1000u)
                snprintf(line,sizeof(line),"%u,%03u ticks overland \xC2\xB7 No fuel required",cost/1000u,cost%1000u);
            else
                snprintf(line,sizeof(line),"%u ticks \xC2\xB7 No fuel required",cost);
            choice(app,g,left,y,btn_r,y+row*2,DS_HIT_PORT,0,"Travel to spaceport",line);
        } else {
            draw_text_u8(g->dc,g->f_body,g->th->muted,left,y,right,y+row,DT_SINGLELINE,
                         cost==UINT32_MAX ? "No open route to the spaceport." : "Spaceport travel [P]");
        }
        return;
    } else {
        draw_text_u8(g->dc,g->f_body,g->th->muted,left,y,right,y+row,DT_SINGLELINE,"Flights depart from the primary hub.");
        return;
    }
    int shown = 0;
    for (unsigned i=0; i<w->exit_count && y+row<=bottom; ++i) {
        const DsExitView *exit=&w->exits[i];
        if (exit->to_body_id==DS_NONE_U16) continue;
        if (!shown) {
            if (y+2*row > bottom) break;
            table_row(g,left,y,right,y+row,-1,route_columns,NULL,_countof(route_columns));
            y += row;
        }
        draw_route_row(app,g,left,y,right,row,shown++,i);
        y += row;
    }
}

/* Count only rows that passed the current filter. */
static bool visible_row(DsHudApp *app, int index, int top, int end, int step) {
    int capacity = (end - top) / step;
    if (capacity < 1) return false;
    if (index >= capacity) app->scroll_max = index + 1 - capacity;
    return index >= app->scroll && index < app->scroll + capacity;
}

static void scroll_rows(DsHudApp *app, int delta) {
    app->scroll += delta;
    if (app->scroll < 0) app->scroll = 0;
    if (app->scroll > app->scroll_max) app->scroll = app->scroll_max;
}

static void draw_prompt(DsHudApp *app, const DsGfx *g, int W, int H) {
    if (!app->pending) return;
    app->hit_count = 0;
    int pad = sc(g,12), mid = W / 2, top = H / 2 - sc(g,62), bottom = top + sc(g,124);
    int left = mid - sc(g,300);
    if (left < pad) left = pad;
    int right = W - left, y = top + sc(g,62);
    int sh = sc(g, 6);
    draw_rect(g->dc,left+sh,top+sh,right+sh,bottom+sh,g->th->border);
    draw_rect(g->dc,left-sc(g,3),top-sc(g,3),right+sc(g,3),bottom+sc(g,3),g->th->bg);
    draw_rect(g->dc,left,top,right,bottom,g->th->bg_alt);
    draw_frame(g->dc,left,top,right,bottom,g->th->accent,3);
    draw_text_u8(g->dc,g->f_body_bold,g->th->ink,left+pad,top+pad,right-pad,y,DT_CENTER | DT_WORDBREAK,app->prompt);
    for (int i=0; i<2; ++i) {
        int a = i ? mid+pad/2 : left+pad, b = i ? right-pad : mid-pad/2;
        draw_rect(g->dc,a,y,b,bottom-pad,i ? g->th->accent : g->th->ribbon);
        draw_text_u8(g->dc,g->f_body_bold,i ? g->th->bg : g->th->ink,a,y,b,bottom-pad,
                     DT_CENTER|DT_VCENTER|DT_SINGLELINE,i ? "Confirm  [Enter]" : "Cancel  [Esc]");
        add_hit(app,a,y,b,bottom-pad,i ? DS_HIT_CONFIRM : DS_HIT_CANCEL,0,0);
    }
}

static void draw_settings(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    int y = top + sc(g, 32), row = sc(g, 84), pad = sc(g, 12);
    int fit = (bottom - y) / DS_COMBAT_POLICY_COUNT - sc(g, 6);
    if (fit < row) row = fit > sc(g,44) ? fit : sc(g,44);
    draw_text_u8(g->dc,g->f_h2,g->th->ink,left,top,right,y,DT_SINGLELINE|DT_VCENTER,"Automatic combat");
    for (unsigned i = 0; i < DS_COMBAT_POLICY_COUNT && y + row <= bottom; ++i) {
        bool selected = app->combat_policy == (enum DsCombatPolicy)i;
        COLORREF edge = selected ? g->th->accent : g->th->border;
        draw_rect(g->dc,left,y,right,y+row,i & 1 ? g->th->row_alt : g->th->bg_alt);
        draw_frame(g->dc,left,y,right,y+row,edge,selected ? 2 : 1);
        draw_text_u8(g->dc,g->f_body_bold,selected ? edge : g->th->ink,left+pad,y+sc(g,4),right-pad,y+sc(g,30),
                     DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,policy_name[i]);
        if (selected && right-left > sc(g,320)) draw_text_u8(g->dc,g->f_caps,edge,left+pad,y+sc(g,4),right-pad,y+sc(g,30),
                                   DT_SINGLELINE|DT_VCENTER|DT_RIGHT,"Selected");
        draw_text_u8(g->dc,g->f_body,g->th->ink,left+pad,y+sc(g,30),right-pad,y+row-sc(g,6),
                     DT_WORDBREAK|DT_WORD_ELLIPSIS,policy_description[i]);
        add_hit(app,left,y,right,y+row,DS_HIT_COMBAT_POLICY,(uint8_t)i,0);
        y += row + sc(g, 6);
    }
}

static void frame_combat_row(const DsHudApp *app,const DsGfx *g,unsigned actor,
                             int left,int top,int right,int bottom) {
    if (!app->combat_trace.count) return;
    const DsCombatBeat *beat=&app->combat_trace.beat[app->combat_cursor];
    if (beat->target==actor || beat->actor==actor)
        draw_frame(g->dc,left,top,right,bottom,beat->target==actor ? g->th->accent : g->th->ok,2);
}

static int draw_party_readout(const DsHudApp *app,const DsGfx *g,int left,int y,int right,int bottom,bool roster) {
    static const DsColumn party[] = {{"Companion", 37, false}, {"HP", 19, true}, {"Focus", 19, true},
                                     {"Lv", 8, true}, {"XP", 17, true}};
    static const DsColumn compact[] = {{"Companion", 48, false}, {"HP", 25, true}, {"Focus", 27, true}};
    static const DsColumn full[] = {{"Companion", 29, false}, {"HP", 16, true}, {"Focus", 16, true},
                                     {"Lv", 8, true}, {"XP", 18, true}, {"Strain", 13, true}};
    roster=roster && right-left>=sc(g,560);
    bool narrow=right-left<sc(g,420);
    const DsColumn *columns=roster ? full : narrow ? compact : party;
    unsigned count=roster ? _countof(full) : narrow ? _countof(compact) : _countof(party);
    int row=sc(g,29);
    if (y+row>bottom) return y;
    table_row(g,left,y,right,y+row,-1,columns,NULL,count);
    y+=row;
    for (unsigned i=0;i<DS_PARTY_SIZE && y+row<=bottom;++i) {
        if (!app->world.vm.actors[i].is_active) continue;
        DsHeroState h=shown_hero(app,i);
        char hp[20],focus[20],level[8],xp[24],strain[8];
        snprintf(hp,sizeof(hp),"%d/%d",h.hp,h.hp_max);
        snprintf(focus,sizeof(focus),"%d/%d",h.focus,h.focus_max);
        snprintf(level,sizeof(level),"%u",h.level);
        if (app->combat==DS_COMBAT_VICTORY && app->combat_trace.xp)
            snprintf(xp,sizeof(xp),"+%u",app->combat_trace.xp_award[i]);
        else xp_progress(&h,xp,sizeof(xp));
        snprintf(strain,sizeof(strain),"%u",h.strain);
        const char *cells[]={h.name,hp,focus,level,xp,strain};
        table_row(g,left,y,right,y+row,(int)i,columns,cells,count);
        frame_combat_row(app,g,i,left,y,right,y+row);
        y+=row;
    }
    return y;
}

static void draw_encounter(const DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    static const DsColumn columns[] = {{"Creature", 43, false}, {"HP", 19, true}, {"Guard", 21, true},
                                       {"Soak", 17, true}};
    static const DsColumn compact[] = {{"Creature", 69, false}, {"HP", 31, true}};
    const DsVmState *vm = &app->world.vm;
    unsigned count=app->combat==DS_COMBAT_ACTIVE && app->combat_actors ? app->combat_actors : vm->actor_count;
    right=plan_min(right,left+sc(g,1080));
    int row=sc(g,29), y=top;
    const char *playing=app->combat_line[0] ? app->combat_line :
                        app->combat==DS_COMBAT_ACTIVE && !app->exchanges ? app->combat_intro : "";
    if (*playing) {
        int height=sc(g,61);
        draw_rect(g->dc,left,y,right,y+height,g->th->callout);
        draw_rect(g->dc,left,y,left+sc(g,4),y+height,g->th->accent);
        draw_text_u8(g->dc,g->f_body_bold,g->th->ink,left+sc(g,12),y+sc(g,7),right-sc(g,8),y+height-sc(g,3),
                     DT_WORDBREAK|DT_WORD_ELLIPSIS,playing);
        y+=height+sc(g,13);
    }
    if (count > DS_PARTY_SIZE && y + row <= bottom) {
        int gap=sc(g,16);
        bool stacked=right-left<sc(g,525);
        int party_right=stacked ? right : left+(right-left-gap)*55/100;
        int creatures_left=stacked ? left : party_right+gap;
        int party_end=draw_party_readout(app,g,left,y,party_right,bottom,false);
        if (stacked) y=party_end+gap;
        bool narrow=right-creatures_left<sc(g,420);
        if (y+row<=bottom) {
            table_row(g,creatures_left,y,right,y+row,-1,narrow ? compact : columns,NULL,
                      narrow ? _countof(compact) : _countof(columns));
            y+=row;
        }
        for (uint8_t i=DS_PARTY_SIZE;i<count && y+row<=bottom;++i) {
            DsHeroState h=shown_hero(app,i);
            char hp[20],guard[12],soak[12];
            snprintf(hp,sizeof(hp),"%d/%d",h.hp,h.hp_max);
            snprintf(guard,sizeof(guard),"%u",h.guard);
            snprintf(soak,sizeof(soak),"%u",h.soak);
            const char *cells[]={h.name,hp,guard,soak};
            table_row(g,creatures_left,y,right,y+row,i-DS_PARTY_SIZE,narrow ? compact : columns,cells,
                      narrow ? _countof(compact) : _countof(columns));
            frame_combat_row(app,g,i,creatures_left,y,right,y+row);
            y+=row;
        }
        y=plan_max(y,party_end);
    } else if (app->combat == DS_COMBAT_NONE) {
        draw_text_u8(g->dc,g->f_body,g->th->muted,left,y,right,y+row,DT_SINGLELINE|DT_VCENTER,
                     "No encounter in this room.");
    }
    const char *log = app->combat_log[0] ? app->combat_log :
                      app->combat==DS_COMBAT_ACTIVE && !app->exchanges ? policy_name[app->combat_policy] : "";
    y += sc(g, 14);
    if (y>=bottom) return;
    int lines=1;
    for (const char *ch=log;*ch;++ch) lines+=*ch=='\n';
    int visible=plan_max(1,(bottom-y)/sc(g,26));
    while (lines-- > visible) log=strchr(log,'\n')+1;
    draw_text_u8(g->dc,g->f_body,g->th->ink,left,y,right,bottom,DT_WORDBREAK|DT_WORD_ELLIPSIS,log);
}

static int combat_banner(DsHudApp *app, const DsGfx *g, int left, int top, int right) {
    if (app->combat == DS_COMBAT_NONE) return top;
    static const char *const titles[] = {"", "COMBAT", "VICTORY", "RETREATED", "PARTY DOWN"};
    int bottom = top + sc(g, 38), pad = sc(g, 9);
    COLORREF ink = app->combat == DS_COMBAT_VICTORY ? g->th->ok : g->th->accent;
    draw_rect(g->dc,left,top,right,bottom,g->th->callout);
    draw_frame(g->dc,left,top,right,bottom,ink,2);
    int end = left + measure_text_w(g->dc,g->f_title,titles[app->combat]) + pad * 2;
    draw_text_u8(g->dc,g->f_title,ink,left+pad,top,end,bottom,DT_SINGLELINE|DT_VCENTER,titles[app->combat]);
    char detail[160];
    if (app->combat == DS_COMBAT_VICTORY) {
        if (app->combat_trace.leveled)
            snprintf(detail,sizeof(detail),"%u XP earned  ·  %u %s up",app->combat_trace.xp,
                     app->combat_trace.leveled,app->combat_trace.leveled == 1 ? "companion levels" : "companions level");
        else snprintf(detail,sizeof(detail),"%u XP earned  ·  %u exchange%s",app->combat_trace.xp,app->exchanges,
                      app->exchanges == 1 ? "" : "s");
    }
    else if (app->combat == DS_COMBAT_RETREAT) snprintf(detail,sizeof(detail),"%.159s",app->banner_note);
    else if (app->combat == DS_COMBAT_DEFEAT) snprintf(detail,sizeof(detail),"The party can no longer fight.");
    else if (app->exchanges)
        snprintf(detail,sizeof(detail),"Exchange %u  ·  %s",app->exchanges,app->combat_intro);
    else snprintf(detail,sizeof(detail),"%s",app->combat_intro);
    const char *open = "Encounter [E]";
    int link = right - measure_text_w(g->dc,g->f_caps,open) - pad;
    int story = link;
    DsDispatch lead;
    if (app->combat != DS_COMBAT_ACTIVE && ds_world_dispatch(&app->world,&lead)) {
        const char *dispatch = "Dispatch [J]";
        story -= measure_text_w(g->dc,g->f_caps,dispatch) + pad * 2;
        draw_text_u8(g->dc,g->f_caps,ink,story,top,link-pad,bottom,DT_SINGLELINE|DT_VCENTER,dispatch);
        add_hit(app,story,top,link,bottom,DS_HIT_DISPATCH,0,0);
    }
    draw_text_u8(g->dc,g->f_body_bold,g->th->ink,end,top,story-pad,bottom,
                 DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,detail);
    draw_text_u8(g->dc,g->f_caps,ink,link,top,right-pad,bottom,DT_SINGLELINE|DT_VCENTER,open);
    add_hit(app,link,top,right,bottom,DS_HIT_COMBAT,0,0);
    return bottom + sc(g, 5);
}

static int dispatch_banner(DsHudApp *app, const DsGfx *g, int left, int top, int right) {
    const DsWorld *w = &app->world;
    DsDispatch lead;
    bool has_lead = ds_world_dispatch(w, &lead);
    bool on_dispatch = app->book_side == DS_BOOK_ACTION &&
                       (app->left_tab == DS_LTAB_DISPATCH || app->left_tab == DS_LTAB_VIEW);
    int bottom = top + sc(g, 35), pad = sc(g, 10), end = right - pad;

    /* Detect important room features so the player cannot run past them unnoticed */
    const char *alert_badge = NULL;
    const char *alert_text = NULL;
    const char *btn_label = NULL;
    uint8_t btn_hit = DS_HIT_NONE, btn_param = 0;

    unsigned room = w->cur_space ? w->cur_space->space_id : 0u;
    bool in_locker = false;
    if (has_lead) {
        for (unsigned i = 0u; i < 4u; ++i) in_locker |= (room == lead.rooms[i]);
    }
    bool unsolved_gate = w->cur_lock && w->cur_space &&
                         w->cur_lock->level_id == w->cur_space->level_id &&
                         w->cur_lock->space_id == room &&
                         !ds_world_lock_is_solved(w, w->cur_lock->lock_id);

    if (app->book_side == DS_BOOK_ACTION && app->left_tab == DS_LTAB_VIEW && has_lead && lead.state == DS_DISPATCH_FOUND && room == 0u) {
        alert_badge = "DECISION READY";
        alert_text = "Original recovered \xE2\x80\x94 publish [Y] or sell [U] at the hub.";
        btn_label = "Decide [J]"; btn_hit = DS_HIT_DISPATCH; btn_param = 0;
    } else if (app->book_side == DS_BOOK_ACTION && app->left_tab == DS_LTAB_VIEW && has_lead && lead.state == DS_DISPATCH_OPEN && lead.seal_read && lead.thread_read && in_locker) {
        alert_badge = "LOCKER READY";
        alert_text = "Both clues match \xE2\x80\x94 check this locker to recover the original.";
        btn_label = "Check locker [Y]"; btn_hit = DS_HIT_DISPATCH_ACTION; btn_param = DS_DISPATCH_SEARCH;
    } else if (app->book_side == DS_BOOK_ACTION && app->left_tab == DS_LTAB_VIEW && unsolved_gate) {
        alert_badge = "MYSTERY GATE";
        alert_text = "A sealed mystery gate stands in this room.";
        btn_label = "Inspect [1]"; btn_hit = DS_HIT_ACTION; btn_param = 0;
    } else if (app->book_side == DS_BOOK_ACTION && app->left_tab == DS_LTAB_VIEW && w->cur_mech) {
        alert_badge = "MECHANISM";
        alert_text = "A bulkhead mechanism can be inspected or operated here.";
        btn_label = "Inspect [1]"; btn_hit = DS_HIT_ACTION; btn_param = 0;
    } else if (app->book_side == DS_BOOK_ACTION && app->left_tab == DS_LTAB_VIEW && w->clue_prose[0]) {
        alert_badge = "CLUE HERE";
        alert_text = "There is a clue to examine in this room.";
        btn_label = "Read clue [S]"; btn_hit = DS_HIT_ROOM_NOTES; btn_param = 1;
    } else if (has_lead && !on_dispatch) {
        btn_label = lead.state == DS_DISPATCH_FOUND ? "Dispatch in hand [J]" :
                    lead.state == DS_DISPATCH_OPEN ? "Follow the dispatch [J]" : "Dispatch outcome [J]";
        btn_hit = DS_HIT_DISPATCH; btn_param = 0;
    }

    bool is_alert = (alert_badge != NULL);
    draw_rect(g->dc, left, top, right, bottom, is_alert ? g->th->callout : g->th->ribbon);
    draw_frame(g->dc, left, top, right, bottom, is_alert ? g->th->accent : g->th->border, is_alert ? 2 : 1);

    if (btn_label && btn_hit != DS_HIT_NONE) {
        int inset = sc(g, 4);
        int x = right - measure_text_w(g->dc, g->f_caps, btn_label) - 2 * pad - inset;
        bool hot = is_hot(app, btn_hit, btn_param);
        draw_rect(g->dc, x, top + inset, right - inset, bottom - inset,
                  (hot || is_alert) ? g->th->accent : g->th->tab_act);
        draw_frame(g->dc, x, top + inset, right - inset, bottom - inset, g->th->accent, 1);
        draw_text_u8(g->dc, g->f_caps, (hot || is_alert) ? g->th->bg : g->th->accent,
                     x + pad, top + inset, right - inset - pad, bottom - inset,
                     DT_SINGLELINE | DT_CENTER | DT_VCENTER, btn_label);
        add_hit(app, x, top + inset, right - inset, bottom - inset, btn_hit, btn_param, 0);
        end = x - pad;
    }

    int text_left = left + pad;
    if (is_alert) {
        int inset = sc(g, 4);
        int bw = measure_text_w(g->dc, g->f_caps, alert_badge) + sc(g, 16);
        draw_rect(g->dc, left + inset, top + inset, left + inset + bw, bottom - inset, g->th->accent);
        draw_text_u8(g->dc, g->f_caps, g->th->bg, left + inset, top + inset, left + inset + bw, bottom - inset,
                     DT_SINGLELINE | DT_CENTER | DT_VCENTER, alert_badge);
        text_left = left + inset + bw + pad;
    }

    const char *note = is_alert ? alert_text : (app->banner_note[0] ? app->banner_note : w->space_name);
    draw_text_u8(g->dc, g->f_body_bold, g->th->ink, text_left, top, end, bottom,
                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, note);
    return bottom + sc(g, 6);
}

static void dispatch_button(DsHudApp *app, const DsGfx *g, int l, int t, int r, int b,
                            const char *label, uint8_t hit, uint8_t id) {
    bool hot = is_hot(app, hit, id);
    bool centered = strlen(label) <= 18;
    COLORREF edge = hit == DS_HIT_EXIT ? choice_color(g, DS_HIT_EXIT) : g->th->accent;
    draw_rect(g->dc, l, t, r, b, hot ? edge : g->th->tab_act);
    draw_frame(g->dc, l, t, r, b, edge, hot ? 2 : 1);
    draw_text_u8(g->dc, centered ? g->f_caps : g->f_body_bold, hot ? g->th->bg : g->th->ink,
                 l + sc(g, 6), t, r - sc(g, 6), b,
                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | (centered ? DT_CENTER : DT_LEFT), label);
    add_hit(app, l, t, r, b, hit, id, 0);
}

static int dispatch_exit(const DsWorld *w, uint16_t room) {
    for (unsigned i=0; i<w->exit_count; ++i) {
        const DsExitView *e = &w->exits[i];
        if (e->to_body_id == DS_NONE_U16 && e->to_site == w->cur_site->site_id &&
            e->to_level == w->cur_level->level_id && e->to_space == room && e->state != 1 && e->state != 2)
            return (int)i;
    }
    return -1;
}

static int draw_dispatch_testimony(const DsGfx *g, const DsDispatch *lead, int left, int top, int right,
                                   int bottom) {
    if (!lead->testimony || bottom - top < sc(g,52)) return top;
    int line = sc(g,25), pad = sc(g,9);
    char heading[96], quote[240];
    snprintf(heading,sizeof(heading),"Note from %s",lead->contact);
    snprintf(quote,sizeof(quote),"“%s”",lead->testimony);
    draw_line(g->dc,left,top,right,top,g->th->border,1);
    draw_text_u8(g->dc,g->f_table_head,g->th->accent,left+pad,top,right-pad,top+line,
                 DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,heading);
    int used = draw_text_u8(g->dc,g->f_italic,g->th->ink,left+pad,top+line,right-pad,bottom,
                            DT_WORDBREAK|DT_EXTERNALLEADING,quote);
    return top + line + used + pad;
}

static void draw_dispatch(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    const DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    DsDispatch lead;
    int title = sc(g, 36), row = sc(g, bottom - top < sc(g, 400) ? 26 : 32), gap = sc(g, 10);
    if (!ds_world_dispatch(w, &lead)) {
        draw_text_u8(g->dc, g->f_body, th->ink, left, top, right, bottom, DT_WORDBREAK,
                     "The local dispatch board is posted in a built hub.");
        return;
    }
    bool wide = (right - left) >= sc(g, 900);
    int gutter = sc(g, 28);
    int spread_r = wide ? plan_min(right, left + sc(g, 1140)) : reading_column(g, left, right);
    int col_r = wide ? left + (spread_r - left - gutter) / 2 : spread_r;
    int col2_l = wide ? col_r + gutter : left;
    int col2_r = spread_r;
    if (wide) draw_line(g->dc, col_r + gutter / 2, top + sc(g, 4), col_r + gutter / 2, bottom - sc(g, 8), th->border, 1);

    int heading_right = col_r;
    if (lead.state == DS_DISPATCH_OPEN && w->cur_space->space_id) {
        int back = dispatch_exit(w, 0);
        if (back >= 0) {
            char label[32];
            snprintf(label, sizeof(label), "Go to F%u / R1", (unsigned)w->cur_level->level_id + 1u);
            heading_right = col_r - measure_text_w(g->dc, g->f_caps, label) - sc(g, 22);
            dispatch_button(app, g, heading_right, top + sc(g, 4), col_r, top + title - sc(g, 4),
                            label, DS_HIT_EXIT, (uint8_t)back);
        }
    }
    draw_text_u8(g->dc, g->f_title, th->accent, left, top, heading_right, top + title,
                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, lead.title);
    int y = top + title + sc(g, 4);
    if (lead.state >= DS_DISPATCH_PUBLISHED) {
        const char *resolution = lead.state == DS_DISPATCH_PUBLISHED ? lead.published : lead.sold;
        y += draw_text_u8(g->dc, g->f_body, th->ink, left, y, col_r, bottom, DT_WORDBREAK, resolution) + gap;
        draw_text_u8(g->dc, g->f_body_bold, lead.state == DS_DISPATCH_PUBLISHED ? th->ok : th->accent,
                     left, y, col_r, bottom, DT_WORDBREAK,
                     lead.state == DS_DISPATCH_PUBLISHED ? "The watch halves encounter risk on this floor." :
                                                           "The buyer paid in coin. The floor remains unguarded.");
        if (wide) draw_dispatch_testimony(g, &lead, col2_l, top + sc(g, 6), col2_r, bottom);
        else draw_dispatch_testimony(g, &lead, left, y + sc(g, 36), col_r, bottom);
        return;
    }
    if (lead.state == DS_DISPATCH_FOUND) {
        bool at_hub = !w->cur_space->space_id;
        const char *text = at_hub ? "The settlement will make the document public. A private buyer offers four times "
                                    "the coin for the only copy." :
                                    "The party has the original. Take it to this floor's hub to decide what to do with it.";
        y += draw_text_u8(g->dc, g->f_body, th->ink, left, y, col_r, bottom, DT_WORDBREAK, text) + gap;
        bool note_drawn = false;
        if (wide) {
            draw_dispatch_testimony(g, &lead, col2_l, top + sc(g, 6), col2_r, bottom);
            note_drawn = true;
        } else if (bottom - y >= 2 * (row + gap) + sc(g, 124)) {
            y = draw_dispatch_testimony(g, &lead, left, y, col_r, bottom);
            note_drawn = true;
        }
        if (at_hub) {
            char label[96];
            snprintf(label, sizeof(label), "Publish [Y] \xC2\xB7 %u coin, supplies, a floor watch", lead.bounty);
            dispatch_button(app, g, left, y, col_r, y + row + gap, label, DS_HIT_DISPATCH_ACTION, DS_DISPATCH_PUBLISH);
            y += row + 2 * gap;
            snprintf(label, sizeof(label), "Sell [U] \xC2\xB7 %u coin", lead.sale);
            dispatch_button(app, g, left, y, col_r, y + row + gap, label, DS_HIT_DISPATCH_ACTION, DS_DISPATCH_SELL);
        } else {
            int back = dispatch_exit(w, 0);
            if (back >= 0) {
                char ret_lbl[32];
                snprintf(ret_lbl, sizeof(ret_lbl), "Go to F%u / R1", (unsigned)w->cur_level->level_id + 1u);
                dispatch_button(app, g, left, y, col_r, y + row + gap, ret_lbl, DS_HIT_EXIT, (uint8_t)back);
            } else draw_text_u8(g->dc, g->f_body, th->muted, left, y, col_r, y + row, DT_SINGLELINE | DT_VCENTER, "See Routes [W].");
        }
        if (!note_drawn) draw_dispatch_testimony(g, &lead, left, y + row + 2 * gap, col_r, bottom);
        return;
    }

    bool in_locker = false;
    for (unsigned i = 0; i < 4u; ++i) in_locker |= (w->cur_space->space_id == lead.rooms[i]);
    bool complete = lead.seal_read && lead.thread_read;

    y += draw_text_u8(g->dc, g->f_body, th->ink, left, y, col_r, bottom, DT_WORDBREAK, lead.request) + gap;
    static const DsColumn evidence[] = {{"Evidence", 52, false}, {"Clue or location", 48, false}};
    table_row(g, left, y, col_r, y + row, -1, evidence, NULL, _countof(evidence));
    y += row;
    char clue[72];
    for (unsigned i = 0; i < 2u; ++i) {
        bool found = i ? lead.thread_read : lead.seal_read;
        unsigned where = i ? lead.thread_room : lead.seal_room;
        if (found) snprintf(clue, sizeof(clue), "%s %s (Confirmed)",
                            i ? ds_dispatch_thread(lead.label[lead.target]) : ds_dispatch_seal(lead.label[lead.target]),
                            i ? "thread" : "seal");
        else snprintf(clue, sizeof(clue), "%s \xC2\xB7 F%u / R%u", g_way_names[where],
                      (unsigned)w->cur_level->level_id + 1u, (unsigned)lead.rooms[where] + 1u);
        int split = left + (col_r - left) * 52 / 100;
        int pad = sc(g, 8);
        draw_rect(g->dc, left, y, col_r, y + row, i & 1u ? th->row_alt : th->bg);
        draw_text_u8(g->dc, g->f_table, th->ink, left + pad, y, split - pad, y + row,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, i ? lead.thread_source : lead.seal_source);
        draw_text_u8(g->dc, found ? g->f_keys : g->f_num, found ? th->ok : th->ink, split + pad, y, col_r - pad, y + row,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, clue);
        draw_line(g->dc, left, y, left, y + row, th->border, 1);
        draw_line(g->dc, split, y, split, y + row, th->border, 1);
        draw_line(g->dc, col_r - 1, y, col_r - 1, y + row, th->border, 1);
        draw_line(g->dc, left, y + row - 1, col_r, y + row - 1, th->border, 1);
        y += row;
    }
    y += gap + sc(g, 4);

    if (in_locker && complete && y + row + sc(g, 6) <= bottom) {
        dispatch_button(app, g, left, y, col_r, y + row + sc(g, 4),
                        "Check this locker [Y] \xC2\xB7 Wrong locker costs 2 ticks",
                        DS_HIT_DISPATCH_ACTION, DS_DISPATCH_SEARCH);
        y += row + gap + sc(g, 6);
    } else if (y + sc(g, 50) <= bottom) {
        const char *hint = complete ? "Both clues confirmed. Travel to the matching locker and inspect it."
                                    : "Enter the marked rooms to read each note automatically, then eliminate non-matching lockers.";
        int ch = sc(g, 56);
        draw_rect(g->dc, left, y, col_r, y + ch, th->callout);
        draw_frame(g->dc, left, y, col_r, y + ch, th->border, 1);
        draw_text_u8(g->dc, g->f_italic, th->ink, left + sc(g, 12), y + sc(g, 6), col_r - sc(g, 12), y + ch - sc(g, 6),
                     DT_WORDBREAK | DT_VCENTER, hint);
        y += ch + gap;
    }

    int ly = wide ? top + sc(g, 6) : y;
    int lx = wide ? col2_l : left;
    int lr_end = wide ? col2_r : col_r;
    if (wide) {
        draw_text_u8(g->dc, g->f_table_head, th->ink, lx, ly, lr_end, ly + sc(g, 24),
                     DT_SINGLELINE | DT_VCENTER, "DISPATCH LOCKERS");
        ly += sc(g, 30);
    }
    static const DsColumn lockers[] = {{"Locker", 36, false}, {"Seal", 20, false},
                                       {"Thread", 22, false}, {"Travel", 22, false}};
    table_row(g, lx, ly, lr_end, ly + row, -1, lockers, NULL, _countof(lockers));
    ly += row;
    int w_tot = lr_end - lx;
    int c1 = lx + w_tot * 36 / 100;
    int c2 = lx + w_tot * 56 / 100;
    int c3 = lx + w_tot * 78 / 100;
    int pad = sc(g, 8);
    for (unsigned i = 0; i < 4u && ly + row <= bottom; ++i) {
        int route = dispatch_exit(w, lead.rooms[i]);
        bool here = w->cur_space->space_id == lead.rooms[i];
        bool seal_ok = !lead.seal_read || ((lead.label[i] & 1u) == (lead.label[lead.target] & 1u));
        bool thread_ok = !lead.thread_read || ((lead.label[i] & 2u) == (lead.label[lead.target] & 2u));
        bool ruled_out = !seal_ok || !thread_ok;
        bool matched = complete && seal_ok && thread_ok;
        COLORREF bg = matched ? th->water_fill : (i & 1u ? th->row_alt : th->bg);
        COLORREF txt = matched ? th->ok : ruled_out ? th->muted : th->ink;
        draw_rect(g->dc, lx, ly, lr_end, ly + row, bg);
        char location[48];
        snprintf(location, sizeof(location), "%s \xC2\xB7 F%u / R%u%s", g_way_names[i],
                 (unsigned)w->cur_level->level_id + 1u, (unsigned)lead.rooms[i] + 1u,
                 matched ? " (Match)" : "");
        draw_text_u8(g->dc, matched ? g->f_keys : g->f_num, txt, lx + pad, ly, c1 - pad, ly + row,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, location);
        draw_text_u8(g->dc, lead.seal_read && seal_ok ? g->f_keys : g->f_table,
                     lead.seal_read && seal_ok ? th->ok : txt, c1 + pad, ly, c2 - pad, ly + row,
                     DT_SINGLELINE | DT_VCENTER, ds_dispatch_seal(lead.label[i]));
        draw_text_u8(g->dc, lead.thread_read && thread_ok ? g->f_keys : g->f_table,
                     lead.thread_read && thread_ok ? th->ok : txt, c2 + pad, ly, c3 - pad, ly + row,
                     DT_SINGLELINE | DT_VCENTER, ds_dispatch_thread(lead.label[i]));
        draw_line(g->dc, lx, ly, lx, ly + row, th->border, 1);
        draw_line(g->dc, c1, ly, c1, ly + row, th->border, 1);
        draw_line(g->dc, c2, ly, c2, ly + row, th->border, 1);
        draw_line(g->dc, c3, ly, c3, ly + row, th->border, 1);
        draw_line(g->dc, lr_end - 1, ly, lr_end - 1, ly + row, th->border, 1);
        draw_line(g->dc, lx, ly + row - 1, lr_end, ly + row - 1, th->border, 1);
        if (here) {
            draw_text_u8(g->dc, g->f_keys, th->ok, c3 + sc(g, 4), ly, lr_end - sc(g, 4), ly + row,
                         DT_SINGLELINE | DT_CENTER | DT_VCENTER, "Here");
        } else if (route >= 0) {
            int bi = sc(g, 4), by = sc(g, 3);
            dispatch_button(app, g, c3 + bi, ly + by, lr_end - bi, ly + row - by, "Go", DS_HIT_EXIT, (uint8_t)route);
        } else {
            draw_text_u8(g->dc, g->f_keys, th->muted, c3 + sc(g, 4), ly, lr_end - sc(g, 4), ly + row,
                         DT_SINGLELINE | DT_CENTER | DT_VCENTER, "\xE2\x80\x94");
        }
        ly += row;
    }

    ly += gap + sc(g, 4);
    if (ly + sc(g, 74) <= bottom) {
        int card_h = sc(g, 74);
        draw_rect(g->dc, lx, ly, lr_end, ly + card_h, th->ribbon);
        draw_frame(g->dc, lx, ly, lr_end, ly + card_h, th->border, 1);
        draw_text_u8(g->dc, g->f_table_head, th->muted, lx + sc(g, 10), ly + sc(g, 4), lr_end - sc(g, 10),
                     ly + sc(g, 24), DT_SINGLELINE | DT_VCENTER, "STAKES UPON RECOVERY");
        char stake[128];
        snprintf(stake, sizeof(stake), "Publish at hub: +%u coin, up to +4 supplies, floor watch (half risk)", lead.bounty);
        draw_text_u8(g->dc, g->f_num, th->ok, lx + sc(g, 10), ly + sc(g, 26), lr_end - sc(g, 10),
                     ly + sc(g, 48), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, stake);
        snprintf(stake, sizeof(stake), "Sell privately: +%u coin (floor remains unguarded)", lead.sale);
        draw_text_u8(g->dc, g->f_num, th->ink, lx + sc(g, 10), ly + sc(g, 48), lr_end - sc(g, 10),
                     ly + sc(g, 70), DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, stake);
    }
}

static void draw_conditions(const DsWorld *w, const DsGfx *g, int left, int top, int right, int bottom) {
    const DsTheme *th = g->th;
    right = plan_min(right, left + sc(g, 840));
    int w_tot = right - left;
    int c1 = left + w_tot * 20 / 100;
    int c2 = left + w_tot * 46 / 100;
    int c3 = left + w_tot * 58 / 100;
    int hdr = sc(g, 28), row = sc(g, 38), pad = sc(g, 10);
    int y = top;
    draw_rect(g->dc, left, y, right, y + hdr, th->ribbon);
    draw_text_u8(g->dc, g->f_table_head, th->ink, left + pad, y, c1 - pad, y + hdr, DT_SINGLELINE | DT_VCENTER, "Condition");
    draw_text_u8(g->dc, g->f_table_head, th->ink, c1 + pad, y, c2 - pad, y + hdr, DT_SINGLELINE | DT_VCENTER, "Level");
    draw_text_u8(g->dc, g->f_table_head, th->ink, c2 + pad, y, c3 - pad, y + hdr, DT_SINGLELINE | DT_RIGHT | DT_VCENTER, "Reading");
    draw_text_u8(g->dc, g->f_table_head, th->ink, c3 + pad, y, right - pad, y + hdr, DT_SINGLELINE | DT_VCENTER, "Status");
    draw_frame(g->dc, left, y, right, y + hdr, th->border, 1);
    y += hdr;

    const char *const labels[5] = {"Water", "Light", "Air", "Power", "Danger tier"};
    unsigned values[5] = {w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_LIGHT],
                          w->vm.space_ch[DS_SPCH_AIR], w->vm.space_ch[DS_SPCH_POWER],
                          w->cur_site ? w->cur_site->danger_tier : 0u};
    bool watched = w->cur_site && ds_world_dispatch_published(w, w->cur_site->site_id,
                                                              w->cur_level ? w->cur_level->level_id : 0u);
    for (unsigned i = 0; i < 5u && y + row <= bottom; ++i) {
        COLORREF col = gauge_color(g, i, values[i]);
        draw_rect(g->dc, left, y, right, y + row, i & 1u ? th->row_alt : th->bg);
        draw_text_u8(g->dc, g->f_table, th->ink, left + pad, y, c1 - pad, y + row, DT_SINGLELINE | DT_VCENTER, labels[i]);
        int bl = c1 + pad, br = c2 - pad, bh = sc(g, 10), bt = y + (row - bh) / 2;
        if (i < 4u) {
            int pct = (int)(values[i] > 100u ? 100u : values[i]);
            int fill = (br - bl) * pct / 100;
            draw_rect(g->dc, bl, bt, br, bt + bh, th->ribbon);
            if (fill > 0) draw_rect(g->dc, bl, bt, bl + fill, bt + bh, col);
            draw_frame(g->dc, bl, bt, br, bt + bh, th->border, 1);
        } else {
            int gap = sc(g, 4), pip_w = (br - bl - 4 * gap) / 5;
            for (unsigned p = 0; p < 5u && pip_w > 2; ++p) {
                int px = bl + (int)p * (pip_w + gap);
                draw_rect(g->dc, px, bt, px + pip_w, bt + bh, p < values[i] ? col : th->ribbon);
                draw_frame(g->dc, px, bt, px + pip_w, bt + bh, th->border, 1);
            }
        }
        char reading[16];
        snprintf(reading, sizeof(reading), i < 4u ? "%u%%" : "%u / 5", values[i]);
        draw_text_u8(g->dc, g->f_num, col, c2 + pad, y, c3 - pad, y + row, DT_SINGLELINE | DT_RIGHT | DT_VCENTER, reading);
        const char *status = "";
        if (i == 0u) status = values[i] >= 50u ? "Flooded \xC2\xB7 Tech disrupted" : values[i] >= 25u ? "Standing water" : "Dry footing";
        else if (i == 1u) status = values[i] <= 25u ? "Pitch dark" : values[i] <= 50u ? "Dim visibility" : "Well lit";
        else if (i == 2u) status = values[i] < 40u ? "Suffocating" : values[i] < 80u ? "Thin air" : "Breathable";
        else if (i == 3u) status = values[i] == 0u ? "Offline \xC2\xB7 Conduits dead" : values[i] < 50u ? "Low current" : "Powered";
        else status = watched ? "Floor watch active \xC2\xB7 Half risk"
                    : values[i] >= 4u ? "Hostile territory"
                    : values[i] >= 3u ? "Hazardous \xC2\xB7 Frequent threats"
                    : values[i] >= 2u ? "Guarded" : "Calm";
        draw_text_u8(g->dc, g->f_table, col == th->accent ? th->accent : th->muted, c3 + pad, y, right - pad, y + row,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, status);
        draw_line(g->dc, left, y, left, y + row, th->border, 1);
        draw_line(g->dc, c1, y, c1, y + row, th->border, 1);
        draw_line(g->dc, c2, y, c2, y + row, th->border, 1);
        draw_line(g->dc, c3, y, c3, y + row, th->border, 1);
        draw_line(g->dc, right - 1, y, right - 1, y + row, th->border, 1);
        draw_line(g->dc, left, y + row - 1, right, y + row - 1, th->border, 1);
        y += row;
    }
}
static void draw_home_link(DsHudApp *app, const DsGfx *g, int right, int top, int bottom,
                           const char *label, uint8_t hit_kind, uint8_t param0) {
    int w = measure_text_w(g->dc, g->f_caps, label) + sc(g, 8);
    int x = right - w;
    bool hot = is_hot(app, hit_kind, param0);
    draw_text_u8(g->dc, g->f_caps, hot ? g->th->accent : g->th->water, x, top, right, bottom,
                 DT_SINGLELINE | DT_RIGHT | DT_VCENTER, label);
    add_hit(app, x, top, right, bottom, hit_kind, param0, 0);
}

static void run_next_step(DsHudApp *app) {
    DsNextStep step;
    if (!ds_world_next_step(&app->world, &step)) return;
    switch (step.kind) {
        case DS_NEXT_COMBAT:
            show_combat(app);
            break;
        case DS_NEXT_DISPATCH_ACT:
            use_dispatch(app, (enum DsDispatchAction)step.param0, false);
            break;
        case DS_NEXT_EXIT:
            travel(app, step.param0);
            break;
        case DS_NEXT_REFUEL:
            refuel(app);
            break;
        case DS_NEXT_WORLDS:
            app->book_side = DS_BOOK_ARCHIVE;
            app->right_page = DS_RPAGE_WORLDS;
            break;
        default:
            break;
    }
}

static void draw_mini_floor_survey(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom,
                                   uint16_t target_room) {
    const DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    HDC dc = g->dc;
    if (!w->cur_level || !w->planet.index) {
        draw_site_routes(app, g, w->cur_site->site_id, left, top, right, bottom);
        return;
    }
    const DsLevelRec *lv = w->cur_level;
    unsigned n = lv->space_count;
    if (!n || n > 64u) return;

    uint64_t seen = ds_world_visited(w, lv->level_id);
    uint8_t cells[64];
    int cols = (int)ds_floor_plan(lv, cells);
    if (!cols) {
        cols = ((int)n + 2) / 3;
        for (unsigned i = 0u; i < n; ++i) cells[i] = (uint8_t)i;
    }
    int rows = ((int)n + cols - 1) / cols;
    int pad = sc(g, 6);
    int w_avail = right - left - 2 * pad;
    int h_avail = bottom - top - 2 * pad;
    if (w_avail < sc(g, 60) || h_avail < sc(g, 48)) return;

    int pitch = plan_min(w_avail / cols, h_avail / rows);
    if (pitch < sc(g, 18)) return;
    int ox = left + pad + (w_avail - cols * pitch) / 2;
    int oy = top  + pad + (h_avail - rows * pitch) / 2;

    POINT centers[64];
    RECT boxes[64];
    for (unsigned i = 0u; i < n; ++i) {
        int r = cells[i] / cols, c = cells[i] % cols;
        centers[i] = (POINT){ox + c * pitch + pitch / 2, oy + r * pitch + pitch / 2};
        int hw = plan_max(sc(g, 7), pitch * 34 / 100);
        int hh = plan_max(sc(g, 6), pitch * 30 / 100);
        boxes[i] = (RECT){centers[i].x - hw, centers[i].y - hh, centers[i].x + hw, centers[i].y + hh};
    }

    /* Draw floor passages */
    const DsSiteIndex *idx = &w->planet.index[w->cur_site->site_id];
    for (uint32_t k = idx->links; k < idx->mechs; ++k) {
        const DsLinkRec *e = &w->planet.links[w->planet.refs[k]];
        if (e->to_body_id != DS_NONE_U16 || e->from_site != w->cur_site->site_id ||
            e->to_site != w->cur_site->site_id || e->from_level != lv->level_id ||
            e->to_level != lv->level_id || e->from_space >= n || e->to_space >= n) continue;
        bool s_a = (seen & (UINT64_C(1) << e->from_space)) != 0u;
        bool s_b = (seen & (UINT64_C(1) << e->to_space)) != 0u;
        if (!s_a && !s_b) continue;
        draw_line(dc, centers[e->from_space].x, centers[e->from_space].y,
                  centers[e->to_space].x, centers[e->to_space].y,
                  (s_a && s_b) ? th->border : th->ribbon, 1);
    }

    /* Draw room nodes */
    for (unsigned i = 0u; i < n; ++i) {
        bool visited = (seen & (UINT64_C(1) << i)) != 0u;
        bool here = (i == w->cur_space->space_id);
        bool is_target = (target_room != UINT16_MAX && i == target_room);
        if (!visited && !is_target) continue;

        COLORREF fill = here ? th->tab_act : is_target ? th->callout : th->bg_alt;
        COLORREF edge = here ? th->accent : is_target ? th->ok : th->border;
        draw_rect(dc, boxes[i].left, boxes[i].top, boxes[i].right, boxes[i].bottom, fill);
        draw_frame(dc, boxes[i].left, boxes[i].top, boxes[i].right, boxes[i].bottom, edge, (here || is_target) ? 2 : 1);

        char lbl[12];
        snprintf(lbl, sizeof(lbl), "R%u", i + 1u);
        draw_text_u8(dc, g->f_keys, here ? th->accent : is_target ? th->ok : th->ink,
                     boxes[i].left, boxes[i].top, boxes[i].right, boxes[i].bottom,
                     DT_SINGLELINE | DT_CENTER | DT_VCENTER, lbl);
    }
}

static int draw_home_plot_panel(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    const DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    HDC dc = g->dc;
    int hdr_h = sc(g, 20);
    int gap = sc(g, 8);
    DsDispatch lead;
    bool has_lead = ds_world_dispatch(w, &lead);

    char hdr[64];
    if (has_lead) {
        const char *status_tag = lead.state >= DS_DISPATCH_PUBLISHED ? "DISPATCH SETTLED"
                               : lead.state == DS_DISPATCH_FOUND ? "DISPATCH RECOVERED"
                               : (lead.seal_read && lead.thread_read) ? "LOCKER IDENTIFIED"
                               : (lead.seal_read || lead.thread_read) ? "DISPATCH INQUIRY"
                                                                      : "OPEN DISPATCH";
        snprintf(hdr, sizeof(hdr), "%s", status_tag);
    } else {
        snprintf(hdr, sizeof(hdr), "SITE BRIEF");
    }

    draw_text_u8(dc, g->f_caps, th->accent, left, top, right - sc(g, 110), top + hdr_h,
                 DT_SINGLELINE | DT_VCENTER, hdr);
    if (has_lead) {
        draw_home_link(app, g, right, top, top + hdr_h, "Full [J] \xE2\x80\xBA", DS_HIT_LEFT_TAB, DS_LTAB_DISPATCH);
    } else {
        draw_home_link(app, g, right, top, top + hdr_h, "Notes [S] \xE2\x80\xBA", DS_HIT_LEFT_TAB, DS_LTAB_SCENE);
    }
    int y = top + hdr_h + sc(g, 4);
    int body_bot = bottom;

    if (has_lead) {
        unsigned fl = (unsigned)w->cur_level->level_id + 1u;
        int th_h = sc(g, 28);
        draw_text_u8(dc, g->f_title, th->ink, left, y, right, y + th_h,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, lead.title);
        y += th_h + sc(g, 6);

        if (y + sc(g, 24) < body_bot) {
            int used = draw_text_u8(dc, g->f_body, th->ink, left, y, right, body_bot, DT_WORDBREAK, lead.situation);
            y += used + gap;
        }

        if (lead.state >= DS_DISPATCH_PUBLISHED) {
            const char *res = lead.state == DS_DISPATCH_PUBLISHED ? lead.published : lead.sold;
            if (y + sc(g, 24) < body_bot) {
                int used = draw_text_u8(dc, g->f_body, th->ink, left, y, right, body_bot, DT_WORDBREAK, res);
                y += used + gap;
            }
            if (lead.bearing_note && y + sc(g, 22) < body_bot) {
                y += draw_text_u8(dc, g->f_italic, th->ok, left, y, right, body_bot, DT_WORDBREAK, lead.bearing_note) + gap;
            }
        } else if (lead.state == DS_DISPATCH_FOUND) {
            if (y + sc(g, 24) < body_bot) {
                int used = draw_text_u8(dc, g->f_italic, th->accent, left, y, right, body_bot, DT_WORDBREAK, lead.second_note);
                y += used + gap;
            }
            if (y + sc(g, 24) < body_bot) {
                int used = draw_text_u8(dc, g->f_body, th->ink, left, y, right, body_bot, DT_WORDBREAK, lead.decision);
                y += used + gap;
            }
            bool at_hub = !w->cur_space->space_id;
            int btn_h = sc(g, 32);
            if (at_hub && y + btn_h <= body_bot) {
                int mid = left + (right - left - gap) / 2;
                char lbl[56];
                snprintf(lbl, sizeof(lbl), "Publish [Y] \xC2\xB7 %u + Watch", lead.bounty);
                dispatch_button(app, g, left, y, mid, y + btn_h, lbl, DS_HIT_DISPATCH_ACTION, DS_DISPATCH_PUBLISH);
                snprintf(lbl, sizeof(lbl), "Sell [U] \xC2\xB7 %u Coin", lead.sale);
                dispatch_button(app, g, mid + gap, y, right, y + btn_h, lbl, DS_HIT_DISPATCH_ACTION, DS_DISPATCH_SELL);
                y += btn_h + sc(g, 6);
            } else if (!at_hub && y + btn_h <= body_bot) {
                int back = dispatch_exit(w, 0);
                if (back >= 0) {
                    char ret_lbl[32];
                    snprintf(ret_lbl, sizeof(ret_lbl), "Return to F%u / R1", fl);
                    dispatch_button(app, g, left, y, right, y + btn_h, ret_lbl,
                                    DS_HIT_EXIT, (uint8_t)back);
                    y += btn_h + sc(g, 6);
                }
            }
        } else {
            if (lead.seal_read && y + sc(g, 22) < body_bot) {
                int used = draw_text_u8(dc, g->f_body, th->ok, left, y, right, body_bot, DT_WORDBREAK, lead.first_note);
                y += used + sc(g, 6);
            }
            if (lead.thread_read && y + sc(g, 22) < body_bot) {
                int used = draw_text_u8(dc, g->f_italic, th->accent, left, y, right, body_bot, DT_WORDBREAK, lead.second_note);
                y += used + sc(g, 6);
            }
            int row_h = sc(g, 21);
            for (unsigned i = 0u; i < 2u && y + row_h <= body_bot; ++i) {
                bool found = i ? lead.thread_read : lead.seal_read;
                unsigned where = i ? lead.thread_room : lead.seal_room;
                char line[128];
                if (found) {
                    snprintf(line, sizeof(line), "\xE2\x9C\x93  %s %s confirmed",
                             i ? ds_dispatch_thread(lead.label[lead.target]) : ds_dispatch_seal(lead.label[lead.target]),
                             i ? "thread" : "seal");
                } else {
                    snprintf(line, sizeof(line), "\xE2\x97\x8B  %s  \xC2\xB7  %s F%u / R%u",
                             i ? lead.thread_source : lead.seal_source,
                             g_way_names[where], fl, (unsigned)lead.rooms[where] + 1u);
                }
                draw_text_u8(dc, found ? g->f_keys : g->f_body, found ? th->ok : th->muted,
                             left, y, right, y + row_h, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, line);
                y += row_h;
            }
            y += sc(g, 6);
            bool in_locker = false;
            for (unsigned i = 0u; i < 4u; ++i) in_locker |= (w->cur_space->space_id == lead.rooms[i]);
            bool complete = lead.seal_read && lead.thread_read;
            int btn_h = sc(g, 30);
            if (in_locker && complete && y + btn_h <= body_bot) {
                dispatch_button(app, g, left, y, right, y + btn_h, "Check this locker [Y]",
                                DS_HIT_DISPATCH_ACTION, DS_DISPATCH_SEARCH);
                y += btn_h + sc(g, 6);
            }
        }
    } else {
        char brief[280];
        snprintf(brief, sizeof(brief), "%s. %s%s. %s%s",
                 w->lex_seg[5],
                 w->cur_society ? "Authority: " : "Unclaimed sector",
                 w->cur_society ? ds_bin_str(&w->planet.bin, w->cur_society->name, NULL) : "",
                 (w->vm.space_ch[DS_SPCH_WATER] >= 40u) ? "Standing water present." : "Footing is dry.",
                 w->cur_mech ? " Bulkhead mechanism online." : "");
        int used = draw_text_u8(dc, g->f_body, th->ink, left, y, right, body_bot, DT_WORDBREAK, brief);
        y += used + gap;
        if (w->clue_prose[0] && y + sc(g, 24) < body_bot) {
            y += draw_text_u8(dc, g->f_italic, th->accent, left, y, right, body_bot, DT_WORDBREAK, w->clue_prose) + gap;
        }
    }
    return y < body_bot ? y : body_bot;
}

static void draw_home_next_strip(DsHudApp *app, const DsGfx *g, const DsNextStep *step,
                                 int left, int top, int right, int bottom) {
    const DsTheme *th = g->th;
    HDC dc = g->dc;
    draw_line(dc, left, top, right, top, th->border, 1);
    int y = top + sc(g, 6);
    int btn_w = sc(g, 196);
    int btn_h = plan_min(sc(g, 32), bottom - y - sc(g, 4));
    if (btn_h < sc(g, 22)) return;

    int bx = right - btn_w;
    bool hot = is_hot(app, DS_HIT_NEXT_STEP, 0);
    draw_rect(dc, bx, y, right, y + btn_h, hot ? th->accent : th->tab_act);
    draw_frame(dc, bx, y, right, y + btn_h, th->accent, hot ? 2 : 1);
    draw_text_u8(dc, g->f_caps, hot ? th->bg : th->accent, bx + sc(g, 6), y, right - sc(g, 6), y + btn_h,
                 DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_END_ELLIPSIS, step->label);
    add_hit(app, bx, y, right, y + btn_h, DS_HIT_NEXT_STEP, 0, 0);

    draw_text_u8(dc, g->f_caps, th->accent, left, y, bx - sc(g, 10), y + sc(g, 15),
                 DT_SINGLELINE | DT_VCENTER, "NEXT FOCUS  \xC2\xB7  ENTER");
    draw_text_u8(dc, g->f_body, th->ink, left, y + sc(g, 16), bx - sc(g, 10), bottom,
                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, step->detail);
}

static void draw_home_exits_strip(DsHudApp *app, const DsGfx *g, const DsNextStep *step,
                                  int left, int top, int right, int bottom) {
    const DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    HDC dc = g->dc;
    int hdr_h = sc(g, 18);

    draw_text_u8(dc, g->f_caps, th->muted, left, top, right - sc(g, 84), top + hdr_h,
                 DT_SINGLELINE | DT_VCENTER, "ROUTES");
    draw_home_link(app, g, right, top, top + hdr_h, "Full [W] \xE2\x80\xBA", DS_HIT_LEFT_TAB, DS_LTAB_WAYS);

    int y = top + hdr_h + sc(g, 4);
    int avail_h = bottom - y;
    if (avail_h < sc(g, 22)) return;

    if (!w->exit_count) {
        draw_text_u8(dc, g->f_body, th->muted, left, y, right, bottom, DT_SINGLELINE | DT_VCENTER, "No outbound routes.");
        return;
    }

    int gap = sc(g, 5);
    int rows = (avail_h >= sc(g, 52) && w->exit_count > 3u) ? 2 : 1;
    int row_h = (rows == 2) ? (avail_h - gap) / 2 : plan_min(avail_h, sc(g, 28));
    unsigned cols = (rows == 2) ? (w->exit_count + 1u) / 2u : w->exit_count;
    if (cols < 1u) cols = 1u;
    unsigned max_cols = (right - left >= sc(g, 560)) ? 4u : 3u;
    if (cols > max_cols) cols = max_cols;
    int cell_w = (right - left - (int)(cols - 1u) * gap) / (int)cols;
    unsigned max_show = cols * (unsigned)rows;
    if (max_show > w->exit_count) max_show = w->exit_count;

    for (unsigned i = 0u; i < max_show; ++i) {
        const DsExitView *ev = &w->exits[i];
        int cx = left + (int)(i % cols) * (cell_w + gap);
        int cy = y + (int)(i / cols) * (row_h + gap);
        int cr = cx + cell_w;
        int cb = cy + row_h;
        bool hot = is_hot(app, DS_HIT_EXIT, i);
        bool recommended = (step && step->kind == DS_NEXT_EXIT && step->param0 == i);
        bool closed = (ev->state == 1u || ev->state == 2u);
        COLORREF edge = (hot || recommended) ? th->accent : closed ? th->border : th->water;
        draw_rect(dc, cx, cy, cr, cb, (hot || recommended) ? th->tab_act : th->bg_alt);
        draw_frame(dc, cx, cy, cr, cb, edge, (hot || recommended) ? 2 : 1);

        char chip[40];
        const char *k = exit_key(i);
        if (ev->to_body_id != DS_NONE_U16) {
            snprintf(chip, sizeof(chip), "%s \xC2\xB7 P%u", k, (unsigned)ev->to_body_id + 1u);
        } else if (ev->to_site != w->cur_site->site_id) {
            char scode[32];
            ds_world_site_label(w, ev->to_site, scode, sizeof(scode));
            snprintf(chip, sizeof(chip), "%s \xC2\xB7 %s", k, scode);
        } else if (ev->to_level != w->cur_space->level_id) {
            snprintf(chip, sizeof(chip), "%s \xC2\xB7 F%u / R%u", k, (unsigned)ev->to_level + 1u, (unsigned)ev->to_space + 1u);
        } else {
            snprintf(chip, sizeof(chip), "%s \xC2\xB7 R%u %s", k, (unsigned)ev->to_space + 1u,
                     g_way_names[ev->way % 7u]);
        }
        draw_text_u8(dc, g->f_keys, closed ? th->muted : (recommended || hot) ? th->accent : th->ink,
                     cx + sc(g, 5), cy, cr - sc(g, 5), cb,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, chip);
        add_hit(app, cx, cy, cr, cb, DS_HIT_EXIT, (uint8_t)i, 0);
    }
}

static void draw_home_actions_strip(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    const DsTheme *th = g->th;
    HDC dc = g->dc;
    draw_line(dc, left, top, right, top, th->border, 1);
    int hdr_t = top + sc(g, 5), hdr_h = sc(g, 18);
    draw_text_u8(dc, g->f_caps, th->muted, left, hdr_t, right - sc(g, 84), hdr_t + hdr_h,
                 DT_SINGLELINE | DT_VCENTER, "ACTIONS");
    draw_home_link(app, g, right, hdr_t, hdr_t + hdr_h, "Full [1-4] \xE2\x80\xBA", DS_HIT_LEFT_TAB, DS_LTAB_GOALS);

    int y = hdr_t + hdr_h + sc(g, 4);
    int avail_h = bottom - y;
    if (avail_h < sc(g, 24)) return;
    int gap = sc(g, 5);
    int row_h = (avail_h - gap) / 2;
    int cell_w = (right - left - gap) / 2;
    COLORREF act_col = choice_color(g, DS_HIT_ACTION);
    for (uint8_t i = 0; i < DS_GOAL_COUNT && i < 4u; ++i) {
        int cx = left + (int)(i % 2u) * (cell_w + gap);
        int cy = y + (int)(i / 2u) * (row_h + gap);
        int cr = cx + cell_w, cb = cy + row_h;
        bool hot = is_hot(app, DS_HIT_ACTION, i);
        char note[96], chip[96];
        const char *label = ds_party_preview(&app->world, i, note, sizeof(note));
        snprintf(chip, sizeof(chip), "%u \xC2\xB7 %s", (unsigned)i + 1u, label);
        draw_rect(dc, cx, cy, cr, cb, hot ? act_col : th->bg_alt);
        draw_frame(dc, cx, cy, cr, cb, hot ? act_col : th->border, hot ? 2 : 1);
        draw_text_u8(dc, g->f_keys, hot ? th->bg_alt : th->ink, cx + sc(g, 6), cy, cr - sc(g, 6), cb,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, chip);
        add_hit(app, cx, cy, cr, cb, DS_HIT_ACTION, i, 0);
    }
}

static void draw_room_page(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    const DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    HDC dc = g->dc;
    int width = right - left, height = bottom - top;
    DsNextStep next_step;
    bool has_next = ds_world_next_step(w, &next_step);

    if (width >= sc(g, 760) && height >= sc(g, 320)) {
        int gutter = sc(g, 20);
        int right_w = (width - gutter) * 38 / 100;
        if (right_w < sc(g, 320)) right_w = sc(g, 320);
        if (right_w > sc(g, 560)) right_w = sc(g, 560);
        int left_w = width - gutter - right_w;
        int col1_r = left + left_w;
        int col2_l = col1_r + gutter;

        /* Hairline vertical divider between main 3D viewport column and briefing/survey column */
        draw_line(dc, col1_r + gutter / 2, top, col1_r + gutter / 2, bottom, th->border, 1);

        /* Left column: commanding 3D room view (~78% height) + route chips strip below */
        int exits_h = sc(g, 84);
        int view_h  = height - exits_h - sc(g, 10);
        if (view_h < sc(g, 180)) view_h = sc(g, 180);
        draw_view(app, g, left, top, col1_r, top + view_h);

        int exits_t = top + view_h + sc(g, 10);
        draw_home_exits_strip(app, g, has_next ? &next_step : NULL, left, exits_t, col1_r, bottom);

        /* Right column: room feature actions + dispatch/site brief + mini floor survey + Actions [1-4] + Next Focus */
        int next_h   = has_next ? sc(g, 50) : 0;
        int act_h    = sc(g, 88);
        int plot_top = draw_room_features(app, g, col2_l, top, right);
        int next_top = bottom - next_h;
        int act_top  = next_top - act_h - sc(g, 6);
        int plot_max = plot_top + (act_top - plot_top) * 58 / 100;
        int plot_end = draw_home_plot_panel(app, g, col2_l, plot_top, right, plot_max);

        int map_t = plot_end + sc(g, 10);
        int map_b = act_top - sc(g, 8);
        if (map_b - map_t >= sc(g, 80)) {
            draw_line(dc, col2_l, map_t, right, map_t, th->border, 1);
            int mhdr_t = map_t + sc(g, 6);
            int mhdr_h = sc(g, 20);
            draw_text_u8(dc, g->f_caps, th->muted, col2_l, mhdr_t, right - sc(g, 92), mhdr_t + mhdr_h,
                         DT_SINGLELINE | DT_VCENTER, w->cur_level ? "FLOOR SURVEY" : "SITE ROUTES");
            draw_home_link(app, g, right, mhdr_t, mhdr_t + mhdr_h, "Atlas [M] \xE2\x80\xBA",
                           DS_HIT_RIGHT_PAGE, DS_RPAGE_MAP);
            draw_mini_floor_survey(app, g, col2_l, mhdr_t + mhdr_h + sc(g, 4), right, map_b,
                                   has_next ? next_step.target_room : UINT16_MAX);
        }

        draw_home_actions_strip(app, g, col2_l, act_top, right, next_top - sc(g, 4));

        if (has_next) {
            draw_home_next_strip(app, g, &next_step, col2_l, next_top, right, bottom);
        }
        return;
    }

    /* Compact window fallback */
    int gap = sc(g, 10);
    top = draw_room_features(app, g, left, top, right);
    height = bottom - top;
    if (height >= sc(g, 192) && width >= sc(g, 275)) {
        int preview = plan_min(sc(g, 137), height / 3 + sc(g, 5));
        int edge = bottom - preview - gap;
        draw_view(app, g, left, top, right, edge);
        draw_mini_floor_survey(app, g, left, edge + gap, right, bottom,
                               has_next ? next_step.target_room : UINT16_MAX);
    } else if (height >= sc(g, 90)) {
        draw_view(app, g, left, top, right, bottom);
    }
}

static void paint_hud(DsHudApp *app, const DsGfx *g, int W, int H) {
    app->hit_count = 0u;
    app->scroll_max = 0;
    HDC dc = g->dc;
    const DsTheme *th = g->th;
    DsWorld *w = &app->world;

    int frame_m = sc(g, 6);
    int pad     = sc(g, 14);

    draw_rect(dc, 0, 0, W, H, th->bg);
    if (app->expanded) {
        draw_expanded(app, g, W, H);
        draw_prompt(app,g,W,H);
        return;
    }
    draw_frame(dc, frame_m, frame_m, W - frame_m, H - frame_m, th->border, 1);

    bool compact = H < sc(g, 690);
    int split_x = W / 2;
    int masthead_bottom = frame_m + sc(g,compact ? 45 : 56);
    draw_masthead(app,g,w,W,frame_m,masthead_bottom,pad);
    int page_top = masthead_bottom + sc(g,6), page_bottom = page_top + sc(g,compact ? 27 : 33);
    chapter_tabs(app,g,pad,split_x-sc(g,7),page_top,page_bottom,false);
    chapter_tabs(app,g,split_x+sc(g,7),W-pad,page_top,page_bottom,true);
    draw_line(dc,split_x,page_top,split_x,page_bottom,th->border,1);

    bool action_visible = app->book_side == DS_BOOK_ACTION;
    bool archive_visible = !action_visible;
    int strip_end = page_bottom + sc(g,7);
    int body_top = app->combat != DS_COMBAT_NONE ? combat_banner(app,g,pad,strip_end,W-pad) :
                   dispatch_banner(app,g,pad,strip_end,W-pad);
    int archive_bottom = H-frame_m-sc(g,35), dock_y = archive_bottom-sc(g,8);
    int rail_edge = pad + sc(g,W < sc(g,850) ? 112 : 168);
    int rail_end = book_sidebar(app,g,pad,rail_edge,body_top,archive_bottom);
    int lx = rail_edge + sc(g,16), lr = W-pad, rx = lx, rr = lr;
    int bc_h = sc(g,19), title_y = body_top+bc_h+sc(g,3), title_h = sc(g,36);
    int ch_y = title_y+title_h+sc(g,2);
    int lbody_y = ch_y+sc(g,8);
    static const char *band_ch[3] = {"Front", "Mid", "Back"};

    if (action_visible) {
        const char *title = app->left_tab == DS_LTAB_GOALS ? "Party goals" :
                            app->left_tab == DS_LTAB_EXHIBIT ? "Encounter" :
                            app->left_tab == DS_LTAB_WAYS ? "Routes" :
                            app->left_tab == DS_LTAB_PORT ? "Spaceport" :
                            app->left_tab == DS_LTAB_DISPATCH ? "Dispatch" : w->space_name;
        char location[168];
        if (title == w->space_name) {
            snprintf(location, sizeof(location), "%s", w->cur_level ? w->lex_seg[5] : w->lex_seg[6]);
        } else if (w->cur_level) {
            snprintf(location, sizeof(location), "%s  \xC2\xB7  %s", w->lex_seg[5], w->space_name);
        } else {
            snprintf(location, sizeof(location), "%s", w->lex_seg[5]);
        }
        draw_text_u8(dc, g->f_keys, th->muted, lx, body_top, lr, body_top + bc_h,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, location);
        draw_text_u8(dc,g->f_title,th->ink,lx,title_y,lr,title_y+title_h,
                     DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,title);
        int content_left = lx;
        lbody_y = ch_y + sc(g,8);
        unsigned count;
        const char *const *views=action_views(app,&count);
        if (count)
            lbody_y = view_tabs(app,g,lx,lbody_y,lr,views,count,app->action_section[app->left_tab],
                                DS_HIT_ACTION_SECTION);
        int reading_edge=reading_column(g,content_left,lr);
        if (app->left_tab==DS_LTAB_SCENE && app->action_section[DS_LTAB_SCENE]==1 && (w->cur_lock || w->clue_prose[0])) {
            const char *evidence=w->clue_prose[0] ? w->clue_prose :
                                  "The party gathers evidence in F1 / R2–R5. Choose Solve mystery to review the case.";
            draw_text_u8(dc,g->f_h2,th->accent,content_left,lbody_y,reading_edge,lbody_y+sc(g,28),
                         DT_SINGLELINE|DT_VCENTER,"Evidence");
            draw_text_u8(dc,w->clue_prose[0] ? g->f_italic : g->f_body,th->ink,content_left,lbody_y+sc(g,34),
                         reading_edge,dock_y,DT_WORDBREAK|DT_EXTERNALLEADING,evidence);
        } else if (app->left_tab == DS_LTAB_GOALS) {
            draw_goals(app,g,content_left,lbody_y,lr,dock_y);
        } else if (app->left_tab == DS_LTAB_SCENE) {
            draw_text_u8(dc,g->f_h2,th->accent,content_left,lbody_y,reading_edge,lbody_y+sc(g,28),
                         DT_SINGLELINE|DT_VCENTER,"Room notes");
            int y=lbody_y+sc(g,34);
            char sdesc[320];
            snprintf(sdesc, sizeof(sdesc),
                     "This space lies in %s. %s%s. %s %s",
                     w->lex_seg[5],
                     w->cur_society ? "Local authority: " : "The site is unclaimed",
                     w->cur_society ? ds_bin_str(&w->planet.bin, w->cur_society->name, NULL) : "",
                     (w->vm.space_ch[DS_SPCH_WATER] >= 40u) ? "Standing water pools across the floor." : "The footing is dry.",
                     w->cur_mech ? "A heavy coupled mechanism stands fixed to the bulkhead." : "");
            int dh=draw_text_u8(dc,g->f_body,th->ink,content_left,y,reading_edge,dock_y-sc(g,20),
                                DT_WORDBREAK|DT_EXTERNALLEADING,sdesc);
            y+=dh+sc(g,18);

            if (w->clue_prose[0] && y + sc(g, 60) < dock_y) {
                int ch_box = sc(g, 58);
                draw_rect(dc, lx, y, reading_edge, y + ch_box, th->callout);
                draw_rect(dc, lx, y, lx + sc(g, 4), y + ch_box, th->accent);
                draw_text_u8(dc, g->f_italic, th->ink, lx + sc(g, 14), y + sc(g, 6), reading_edge - sc(g, 10), y + ch_box - sc(g, 4),
                             DT_WORDBREAK, w->clue_prose);
                y += ch_box + sc(g, 12);
            }
            if (w->cur_lock && !w->clue_prose[0] && y + sc(g, 26) < dock_y) {
                draw_text_u8(dc, g->f_caps, th->accent, lx, y, lr, y + sc(g, 22),
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                             ds_world_lock_is_solved(w, w->cur_lock->lock_id) ? "MYSTERY SOLVED" :
                             "The party gathers evidence in F1 / R2–R5. Choose Solve mystery to review the case.");
                y += sc(g, 26);
            }
            if (y + sc(g, 40) < dock_y) {
                draw_line(dc,content_left,y,reading_edge,y,th->border,1);
                draw_text_u8(dc,g->f_h2,th->accent,content_left,y+sc(g,4),reading_edge,y+sc(g,30),
                             DT_SINGLELINE|DT_VCENTER,"Latest");
                draw_text_u8(dc,g->f_body,th->ink,content_left,y+sc(g,34),reading_edge,dock_y-sc(g,8),
                             DT_WORDBREAK|DT_EXTERNALLEADING,app->banner_note);
            }
        } else if (app->left_tab == DS_LTAB_DISPATCH) {
            int clip = SaveDC(dc);
            if (clip) {
                IntersectClipRect(dc,content_left,lbody_y,lr,dock_y);
                draw_dispatch(app,g,content_left,lbody_y,lr,dock_y);
                RestoreDC(dc,clip);
            }
        } else if (app->left_tab == DS_LTAB_VIEW) {
            draw_room_page(app,g,content_left,lbody_y,lr,dock_y);
        } else if (app->left_tab == DS_LTAB_EXHIBIT && app->action_section[DS_LTAB_EXHIBIT]==1) {
            draw_conditions(w, g, content_left, lbody_y, lr, dock_y);
        } else if (app->left_tab == DS_LTAB_EXHIBIT && app->action_section[DS_LTAB_EXHIBIT]==2) {
            draw_party_readout(app,g,content_left,lbody_y,reading_edge,dock_y-sc(g,4),true);
        } else if (app->left_tab == DS_LTAB_EXHIBIT) {
            draw_encounter(app,g,content_left,lbody_y,lr,dock_y-sc(g,4));
        } else if (app->left_tab == DS_LTAB_PORT) {
            draw_port(app,g,lx,lbody_y,lr,dock_y);
        } else if (app->left_tab == DS_LTAB_WAYS) {
            int y=lbody_y;
            int rh=sc(g,30);
            unsigned filter=app->action_section[DS_LTAB_WAYS];
            table_row(g,content_left,y,lr,y+rh,-1,route_columns,NULL,_countof(route_columns));
            y += rh;
            int shown=0, matched=0, first=y;
            for (uint32_t i = 0u; i < w->exit_count; ++i) {
                const DsExitView *ev = &w->exits[i];
                bool flight=ev->to_body_id!=DS_NONE_U16;
                if ((filter==1 && flight) || (filter==2 && !flight)) continue;
                if (!visible_row(app,matched++,first,dock_y-sc(g,4),rh)) continue;
                draw_route_row(app,g,content_left,y,lr,rh,matched-1,i);
                y += rh;
                ++shown;
            }
            if (!shown) draw_text_u8(dc,g->f_body,th->muted,content_left,y,lr,y+rh,DT_SINGLELINE,
                                    "No routes in this section.");
        }

        /* =====================================================================
         * RIGHT PANE
         * ===================================================================== */
    }
    if (archive_visible) {
        const DsActor *fh = &w->vm.actors[app->viewed_hero];
        const char *heading = app->right_page == DS_RPAGE_CHAR ? fh->base.name :
                              app->right_page == DS_RPAGE_MAP ? "Atlas" :
                              app->right_page == DS_RPAGE_GAZETTEER ? "Gazetteer" :
                              app->right_page == DS_RPAGE_MODULES ? "World files" :
                              app->right_page == DS_RPAGE_WORLDS ? "Worlds" :
                              app->right_page == DS_RPAGE_HULL ? "Ship" :
                              app->right_page == DS_RPAGE_SETTINGS ? "Settings" : "Ledger";
        char where[152];
        if (app->right_page == DS_RPAGE_CHAR) {
            DsHeroState hero=shown_hero(app,app->viewed_hero);
            char xp[24];
            xp_progress(&hero,xp,sizeof(xp));
            snprintf(where,sizeof(where),"Character sheet  /  Level %u  ·  %s XP",hero.level,xp);
        } else if (w->cur_level) {
            snprintf(where, sizeof(where), "%s  \xC2\xB7  %s", w->lex_seg[5], w->space_name);
        } else {
            snprintf(where, sizeof(where), "%s", w->lex_seg[5]);
        }
        draw_text_u8(dc, g->f_keys, th->muted, rx, body_top, rr, body_top + bc_h,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, where);
        draw_text_u8(dc,g->f_title,th->ink,rx,title_y,rr,title_y+title_h,DT_SINGLELINE|DT_VCENTER,heading);
        int cx=rx, cy=ch_y+sc(g,8);
        if (app->right_page == DS_RPAGE_MAP) {
            cy=view_tabs(app,g,cx,cy,rr,g_rail_map,_countof(g_rail_map),map_scale_index(app),DS_HIT_MAP_SCALE);
            int compass_y=rail_end+sc(g,51);
            if (app->zoom_tier==6 && compass_y+sc(g,65)<archive_bottom)
                map_compass(g,(pad+rail_edge)/2,compass_y,app->facing);
        } else if (app->right_page == DS_RPAGE_RECORD) {
            cy=view_tabs(app,g,cx,cy,rr,g_rail_record,_countof(g_rail_record),app->rail_sec[DS_RPAGE_RECORD],DS_HIT_RAIL_SEC);
        } else if (app->right_page == DS_RPAGE_CHAR) {
            cy=view_tabs(app,g,cx,cy,rr,g_rail_char,_countof(g_rail_char),app->rail_sec[DS_RPAGE_CHAR],DS_HIT_RAIL_SEC);
        }

        if (app->right_page == DS_RPAGE_MAP) {
            draw_live_map(app, g, cx, cy, rr, archive_bottom - sc(g, 6));
        } else if (app->right_page == DS_RPAGE_CHAR) {
            uint8_t sec = app->rail_sec[DS_RPAGE_CHAR] % 5u;
            int foot_h = sc(g, 52);
            int foot_top = archive_bottom - foot_h - sc(g, 10);
            int hdr_h = sc(g, 20), rh = sc(g, 26);

            if (sec == 0u) {
                DsHeroState hero = shown_hero(app, app->viewed_hero);
                char xp_str[24];
                xp_progress(&hero, xp_str, sizeof(xp_str));
                bool two_col = (rr - cx) >= sc(g, 760);
                int gutter = sc(g, 20);
                int col1_r = two_col ? cx + (rr - cx - gutter) / 2 : rr;
                int col2_l = col1_r + gutter;

                /* Left column: Progression & Vitals + Attributes */
                int y = cy;
                draw_text_u8(dc, g->f_table_head, th->ink, cx, y, col1_r, y + hdr_h,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, "PROGRESSION & VITALS");
                y += hdr_h + sc(g, 6);
                static const DsColumn kv_cols[] = {{"Stat", 52, false}, {"Value", 48, true}};
                table_row(g, cx, y, col1_r, y + rh, -1, kv_cols, NULL, _countof(kv_cols));
                y += rh;
                char v_lvl[16], v_hp[20], v_foc[20], v_gs[24], v_tier[24];
                snprintf(v_lvl, sizeof(v_lvl), "%u", hero.level);
                snprintf(v_hp, sizeof(v_hp), "%d / %d", hero.hp, hero.hp_max);
                snprintf(v_foc, sizeof(v_foc), "%d / %d", hero.focus, hero.focus_max);
                snprintf(v_gs, sizeof(v_gs), "%u / %u", fh->base.guard, fh->base.soak);
                snprintf(v_tier, sizeof(v_tier), "Tier %u \xC2\xB7 %s", fh->base.tech_fam_tier, band_ch[fh->base.band % 3u]);
                const char *v_lbls[] = {"Level", "Experience (XP)", "Health (HP)", "Focus", "Guard / Soak", "Tech Tier & Band"};
                const char *v_vals[] = {v_lvl, xp_str, v_hp, v_foc, v_gs, v_tier};
                for (unsigned r = 0u; r < _countof(v_lbls) && y + rh <= foot_top; ++r) {
                    const char *cells[] = {v_lbls[r], v_vals[r]};
                    table_row(g, cx, y, col1_r, y + rh, (int)r, kv_cols, cells, _countof(kv_cols));
                    y += rh;
                }

                y += sc(g, 14);
                if (y + hdr_h + rh * 2 <= foot_top) {
                    static const DsColumn columns[] = {{"Attribute", 56, false}, {"Code", 21, false}, {"Score", 23, true}};
                    draw_text_u8(dc, g->f_table_head, th->ink, cx, y, col1_r, y + hdr_h,
                                 DT_LEFT | DT_VCENTER | DT_SINGLELINE, "ATTRIBUTES");
                    y += hdr_h + sc(g, 6);
                    table_row(g, cx, y, col1_r, y + rh, -1, columns, NULL, _countof(columns));
                    y += rh;
                    for (uint32_t k = 0u; k < w->core.attr_count && y + rh <= foot_top; ++k) {
                        char score[12];
                        snprintf(score, sizeof(score), "%u", fh->base.attrs[k]);
                        const char *cells[] = {ds_bin_str(&w->core.bin, w->core.attrs[k].name, NULL),
                                               ds_bin_str(&w->core.bin, w->core.attrs[k].abbrev, NULL), score};
                        table_row(g, cx, y, col1_r, y + rh, (int)k, columns, cells, _countof(columns));
                        y += rh;
                    }
                }

                /* Right column: Top Skills + Equipped Gear + Known Techniques summary */
                if (two_col) {
                    draw_line(dc, col1_r + gutter / 2, cy, col1_r + gutter / 2, foot_top - sc(g, 6), th->border, 1);
                    int ry = cy;
                    draw_text_u8(dc, g->f_table_head, th->ink, col2_l, ry, rr, ry + hdr_h,
                                 DT_LEFT | DT_VCENTER | DT_SINGLELINE, "ACTIVE SKILLS");
                    ry += hdr_h + sc(g, 6);
                    static const DsColumn sk_cols[] = {{"Skill", 52, false}, {"Attr.", 18, false},
                                                       {"Rank", 14, true}, {"Total", 16, true}};
                    table_row(g, col2_l, ry, rr, ry + rh, -1, sk_cols, NULL, _countof(sk_cols));
                    ry += rh;
                    int sk_shown = 0;
                    for (uint32_t k = 0u; k < w->core.skill_count && sk_shown < 6 && ry + rh <= foot_top; ++k) {
                        if (hero.level < ds_vm_skill_level(k)) continue;
                        const DsSkillDef *sd = &w->core.skills[k];
                        char rank[12], total[12];
                        snprintf(rank, sizeof(rank), "%u", hero.skills[k]);
                        snprintf(total, sizeof(total), "+%u", hero.attrs[sd->default_attr] + hero.skills[k]);
                        const char *cells[] = {ds_bin_str(&w->core.bin, sd->name, NULL),
                                               ds_bin_str(&w->core.bin, w->core.attrs[sd->default_attr].abbrev, NULL), rank, total};
                        table_row(g, col2_l, ry, rr, ry + rh, sk_shown++, sk_cols, cells, _countof(sk_cols));
                        ry += rh;
                    }

                    ry += sc(g, 14);
                    if (ry + hdr_h + rh * 2 <= foot_top) {
                        draw_text_u8(dc, g->f_table_head, th->ink, col2_l, ry, rr, ry + hdr_h,
                                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, "EQUIPPED GEAR");
                        ry += hdr_h + sc(g, 6);
                        static const DsColumn eq_cols[] = {{"Item", 64, false}, {"Tier", 18, true}, {"Load", 18, true}};
                        table_row(g, col2_l, ry, rr, ry + rh, -1, eq_cols, NULL, _countof(eq_cols));
                        ry += rh;
                        int eq_shown = 0;
                        for (int s = 0; s < 5 && ry + rh <= foot_top; ++s) {
                            uint16_t id = fh->base.equip_item[s];
                            if (id == DS_NONE_U16 || id >= w->core.item_count) continue;
                            const DsItemDef *it = &w->core.items[id];
                            char tier[12], load[12];
                            snprintf(tier, sizeof(tier), "%u", it->tech_tier);
                            snprintf(load, sizeof(load), "%u", it->load_slots);
                            const char *cells[] = {ds_bin_str(&w->core.bin, it->name, NULL), tier, load};
                            table_row(g, col2_l, ry, rr, ry + rh, eq_shown++, eq_cols, cells, _countof(eq_cols));
                            ry += rh;
                        }
                        if (!eq_shown && ry + rh <= foot_top) {
                            draw_text_u8(dc, g->f_body, th->muted, col2_l + sc(g, 8), ry, rr, ry + rh,
                                         DT_SINGLELINE | DT_VCENTER, "No gear equipped.");
                            ry += rh;
                        }
                    }

                    ry += sc(g, 14);
                    if (ry + hdr_h + rh * 2 <= foot_top) {
                        unsigned tech_total = 0u, tech_ready = 0u;
                        for (uint32_t i = 0u; i < w->core.tech_count; ++i) {
                            if ((fh->base.tech_bits[i / 32u] & (1u << (i % 32u))) == 0u) continue;
                            ++tech_total;
                            if (hero.level >= w->core.techs[i].tier) ++tech_ready;
                        }
                        char thdr[64];
                        snprintf(thdr, sizeof(thdr), "TECHNIQUES (%u READY / %u KNOWN)", tech_ready, tech_total);
                        draw_text_u8(dc, g->f_table_head, th->ink, col2_l, ry, rr, ry + hdr_h,
                                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, thdr);
                        ry += hdr_h + sc(g, 6);
                        static const DsColumn tc_cols[] = {{"Technique", 42, false}, {"Focus", 16, true}, {"Effect", 42, false}};
                        table_row(g, col2_l, ry, rr, ry + rh, -1, tc_cols, NULL, _countof(tc_cols));
                        ry += rh;
                        int tc_shown = 0;
                        for (uint32_t i = 0u; i < w->core.tech_count && tc_shown < 5 && ry + rh <= foot_top; ++i) {
                            if ((fh->base.tech_bits[i / 32u] & (1u << (i % 32u))) == 0u) continue;
                            const DsTechniqueDef *td = &w->core.techs[i];
                            char foc[12];
                            snprintf(foc, sizeof(foc), "%u", td->focus_cost);
                            const char *cells[] = {ds_bin_str(&w->core.bin, td->name, NULL), foc,
                                                   hero.level < td->tier ? "Locked" : ds_bin_str(&w->core.bin, td->summary, NULL)};
                            table_row(g, col2_l, ry, rr, ry + rh, tc_shown++, tc_cols, cells, _countof(tc_cols));
                            ry += rh;
                        }
                    }
                }
            } else if (sec == 1u) {
                static const DsColumn columns[] = {{"Skill", 46, false}, {"Attr.", 18, false},
                                                    {"Rank", 17, true}, {"Total", 19, true}};
                draw_text_u8(dc, g->f_table_head, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "Skills");
                int y = cy + hdr_h + sc(g, 6);
                int srh = rh;
                table_row(g,cx,y,rr,y+srh,-1,columns,NULL,_countof(columns));
                y+=srh;
                int first = y;
                for (uint32_t k = 0u; k < w->core.skill_count; ++k) {
                    if (!visible_row(app,(int)k,first,foot_top,srh)) continue;
                    const DsSkillDef *sd = &w->core.skills[k];
                    char rank[12], total[12];
                    unsigned required=ds_vm_skill_level(k);
                    DsHeroState hero=shown_hero(app,app->viewed_hero);
                    snprintf(rank,sizeof(rank),"%u",hero.skills[k]);
                    if (hero.level<required) snprintf(total,sizeof(total),"Lv %u",required);
                    else snprintf(total,sizeof(total),"+%u",hero.attrs[sd->default_attr]+hero.skills[k]);
                    const char *cells[] = {ds_bin_str(&w->core.bin,sd->name,NULL),
                                           ds_bin_str(&w->core.bin,w->core.attrs[sd->default_attr].abbrev,NULL),rank,total};
                    table_row(g,cx,y,rr,y+srh,(int)k,columns,cells,_countof(columns));
                    y += srh;
                }
            } else if (sec == 2u) {
                static const DsColumn columns[] = {{"Technique", 31, false}, {"Lv", 9, true}, {"AP", 9, true},
                                                    {"Focus", 13, true}, {"Effect", 38, false}};
                if (rr-cx > sc(g,420)) {
                    int tw = measure_text_w(dc, g->f_table_head, "TECHNIQUES") + sc(g, 12);
                    draw_text_u8(dc, g->f_table_head, th->ink, cx, cy, cx + tw, cy + hdr_h,
                                 DT_LEFT | DT_VCENTER | DT_SINGLELINE, "TECHNIQUES");
                }
                uint8_t flt = app->sub_filter[DS_RPAGE_CHAR][2] % 4u;
                int fx = rr;
                for (int f = 3; f >= 0; --f) {
                    int fw = measure_text_w(dc, g->f_caps, g_sub_techs[f]) + sc(g, 14);
                    fx -= fw;
                    bool act = (flt == (uint8_t)f);
                    draw_text_u8(dc, g->f_caps, act ? th->accent : th->muted, fx, cy, fx + fw, cy + hdr_h,
                                 DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_sub_techs[f]);
                    if (act) draw_line(dc, fx + sc(g, 4), cy + hdr_h, fx + fw - sc(g, 4), cy + hdr_h, th->accent, 1);
                    add_hit(app, fx, cy, fx + fw, cy + hdr_h + 2, DS_HIT_SUB_FILTER, (uint8_t)f, 0u);
                }
                int y = cy + hdr_h + sc(g, 8), shown = 0;
                table_row(g,cx,y,rr,y+rh,-1,columns,NULL,_countof(columns));
                y += rh;
                int first = y, matched = 0;
                for (uint32_t i = 0u; i < w->core.tech_count; ++i) {
                    if ((fh->base.tech_bits[i / 32u] & (1u << (i % 32u))) == 0u) continue;
                    const DsTechniqueDef *td = &w->core.techs[i];
                    if (flt == 1u && td->ap_cost == 0u) continue;
                    if (flt == 2u && (td->trigger == DS_TRG_ON_ALLY_HIT || td->trigger == DS_TRG_ON_ATTACKED)) continue;
                    if (flt == 3u && td->trigger != DS_TRG_ON_ALLY_HIT && td->trigger != DS_TRG_ON_ATTACKED) continue;
                    if (!visible_row(app,matched++,first,foot_top,rh)) continue;
                    char level[12], ap[12], focus[12];
                    DsHeroState hero=shown_hero(app,app->viewed_hero);
                    snprintf(level,sizeof(level),"%u",td->tier);
                    snprintf(ap,sizeof(ap),"%u",td->ap_cost);
                    snprintf(focus,sizeof(focus),"%u",td->focus_cost);
                    const char *cells[] = {ds_bin_str(&w->core.bin,td->name,NULL),level,ap,focus,
                                           hero.level<td->tier ? "Locked" : ds_bin_str(&w->core.bin,td->summary,NULL)};
                    table_row(g,cx,y,rr,y+rh,matched-1,columns,cells,_countof(columns));
                    y += rh; ++shown;
                }
                if (!shown && !matched) draw_text_u8(dc,g->f_body,th->muted,cx+sc(g,8),y,rr,y+rh,
                                                    DT_SINGLELINE|DT_VCENTER,"No techniques in this category.");
            } else if (sec == 3u) {
                static const DsColumn columns[] = {{"Item", 60, false}, {"Tier", 20, true}, {"Load", 20, true}};
                draw_text_u8(dc, g->f_table_head, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "EQUIPPED GEAR");
                int y = cy + hdr_h + sc(g, 8);
                table_row(g,cx,y,rr,y+rh,-1,columns,NULL,_countof(columns));
                y += rh;
                int first = y, matched = 0;
                for (int s = 0; s < 5; ++s) {
                    uint16_t id = fh->base.equip_item[s];
                    if (id == DS_NONE_U16 || id >= w->core.item_count) continue;
                    if (!visible_row(app,matched++,first,foot_top,rh)) continue;
                    const DsItemDef *it = &w->core.items[id];
                    char tier[12], load[12];
                    snprintf(tier,sizeof(tier),"%u",it->tech_tier);
                    snprintf(load,sizeof(load),"%u",it->load_slots);
                    const char *cells[] = {ds_bin_str(&w->core.bin,it->name,NULL),tier,load};
                    table_row(g,cx,y,rr,y+rh,matched-1,columns,cells,_countof(columns));
                    y += rh;
                }
            } else {
                static const DsColumn columns[] = {{"Companion", 52, false}, {"Band", 16, false},
                                                    {"Guard", 17, true}, {"Soak", 15, true}};
                draw_text_u8(dc, g->f_table_head, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "FORMATION");
                int y = cy + hdr_h + sc(g, 8);
                table_row(g,cx,y,rr,y+rh,-1,columns,NULL,_countof(columns));
                y += rh;
                int first = y;
                for (uint8_t i = 0u; i < 5u; ++i) {
                    if (!visible_row(app,i,first,foot_top,rh)) continue;
                    const DsHeroState *h = &w->vm.actors[i].base;
                    char name[48], guard[12], soak[12];
                    snprintf(name,sizeof(name),"F%u  %s",i+1,h->name);
                    snprintf(guard,sizeof(guard),"%u",h->guard);
                    snprintf(soak,sizeof(soak),"%u",h->soak);
                    const char *cells[] = {name,band_ch[h->band % 3u],guard,soak};
                    table_row(g,cx,y,rr,y+rh,i,columns,cells,_countof(columns));
                    y += rh;
                }
            }

            static const DsColumn status[] = {{"Level", 12, true}, {"XP", 16, true}, {"HP", 18, true}, {"Focus", 17, true},
                                              {"Guard", 14, true}, {"Soak", 12, true}, {"Tier", 11, true}};
            char values[7][24];
            DsHeroState hero=shown_hero(app,app->viewed_hero);
            snprintf(values[0],sizeof(values[0]),"%u",hero.level);
            xp_progress(&hero,values[1],sizeof(values[1]));
            snprintf(values[2],sizeof(values[2]),"%d/%d",hero.hp,hero.hp_max);
            snprintf(values[3],sizeof(values[3]),"%d/%d",hero.focus,hero.focus_max);
            snprintf(values[4],sizeof(values[4]),"%u",fh->base.guard);
            snprintf(values[5],sizeof(values[5]),"%u",fh->base.soak);
            snprintf(values[6],sizeof(values[6]),"%u",fh->base.tech_fam_tier);
            const char *cells[] = {values[0],values[1],values[2],values[3],values[4],values[5],values[6]};
            table_row(g,cx,foot_top,rr,foot_top+rh,-1,status,NULL,_countof(status));
            table_row(g,cx,foot_top+rh,rr,foot_top+2*rh,0,status,cells,_countof(status));
        } else if (app->right_page == DS_RPAGE_RECORD) {
            uint8_t sec = app->rail_sec[DS_RPAGE_RECORD] % 4u;
            int hdr_h = sc(g, 20), rh = sc(g, 25);
            if (sec == 0u) {
                static const DsColumn columns[] = {{"Term", 62, false}, {"First seen", 38, false}};
                if (rr-cx > sc(g,420)) {
                    int lw = measure_text_w(dc, g->f_table_head, "LEDGER TERMS") + sc(g, 12);
                    draw_text_u8(dc, g->f_table_head, th->ink, cx, cy, cx + lw, cy + hdr_h,
                                 DT_LEFT | DT_VCENTER | DT_SINGLELINE, "LEDGER TERMS");
                }
                uint8_t flt = app->sub_filter[DS_RPAGE_RECORD][0] % 4u;
                static const uint8_t kind_map[4] = { DS_TERM_PERSON, DS_TERM_GOOD, DS_TERM_MARK, DS_TERM_THING };
                int fx = rr;
                for (int f = 3; f >= 0; --f) {
                    int fw = measure_text_w(dc, g->f_caps, g_sub_ledger[f]) + sc(g, 14);
                    fx -= fw;
                    bool act = (flt == (uint8_t)f);
                    draw_text_u8(dc, g->f_caps, act ? th->accent : th->muted, fx, cy, fx + fw, cy + hdr_h,
                                 DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_sub_ledger[f]);
                    if (act) draw_line(dc, fx + sc(g, 4), cy + hdr_h, fx + fw - sc(g, 4), cy + hdr_h, th->accent, 1);
                    add_hit(app, fx, cy, fx + fw, cy + hdr_h + 2, DS_HIT_SUB_FILTER, (uint8_t)f, 0u);
                }
                int y = cy + hdr_h + sc(g, 8), shown = 0;
                table_row(g,cx,y,rr,y+rh,-1,columns,NULL,_countof(columns));
                y += rh;
                int first = y, matched = 0;
                for (uint32_t i = 0u; i < w->dterm_count; ++i) {
                    if (w->dterms[i].origin_body != w->planet.body_id || w->dterms[i].term_kind != kind_map[flt]) continue;
                    if (!visible_row(app,matched++,first,archive_bottom-sc(g,8),rh)) continue;
                    char site[64];
                    const DsWorldCoord *fs = &w->dterms[i].first_seen;
                    ds_world_format_code(w, fs->body_id, fs->site_id, fs->level_id, fs->space_id,
                                         (fs->flags & 0x02u) == 0u, site, sizeof(site));
                    const char *cells[] = {ds_world_term_name(w,w->dterms[i].term_id),site};
                    table_row(g,cx,y,rr,y+rh,matched-1,columns,cells,_countof(columns));
                    y += rh; ++shown;
                }
                if (shown == 0) draw_text_u8(dc, g->f_body, th->muted, cx, y + sc(g, 5), rr, y + sc(g, 60),
                                             DT_WORDBREAK, "No terms of this kind logged yet. Press 2 in a mystery site to survey clues.");
            } else if (sec == 1u) {
                int edge=reading_column(g,cx,rr);
                draw_text_u8(dc,g->f_h2,th->accent,cx,cy,edge,cy+sc(g,28),DT_SINGLELINE|DT_VCENTER,"Law book");
                int y=cy+sc(g,34);
                int lrh=sc(g,84);
                int first = y;
                for (uint32_t i = 0u; i < w->planet.law_count; ++i) {
                    if (!visible_row(app,(int)i,first,archive_bottom-sc(g,8),lrh+sc(g,4))) continue;
                    const DsLawRec *lw = &w->planet.laws[i];
                    bool known = false;
                    for (uint32_t k = 0u; k < w->vm.law_count; ++k) {
                        if (w->vm.laws[k].law_id == lw->law_id) { known = true; break; }
                    }
                    draw_rect(dc,cx,y,edge,y+lrh,(i&1u) ? th->row_alt : th->bg_alt);
                    int x=cx+sc(g,10), r=edge-sc(g,10), stamp=sc(g,66);
                    draw_text_u8(dc,g->f_h2,th->ink,x,y,r-stamp,y+sc(g,29),
                                 DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,
                                 ds_bin_str(&w->planet.bin,lw->name,NULL));
                    draw_text_u8(dc,g->f_caps,known ? th->ok : th->muted,r-stamp,y,r,y+sc(g,29),
                                 DT_RIGHT|DT_SINGLELINE|DT_VCENTER,known ? "Learned" : "Unseen");
                    draw_text_u8(dc,g->f_body,known ? th->ink : th->muted,x,y+sc(g,31),r,y+lrh-sc(g,5),
                                 DT_WORDBREAK|DT_EXTERNALLEADING|DT_WORD_ELLIPSIS,
                                 ds_bin_str(&w->planet.bin,lw->prose,NULL));
                    y += lrh + sc(g, 4);
                }
            } else if (sec == 2u) {
                int edge=reading_column(g,cx,rr);
                if (w->cur_society) {
                    const DsSocietyRec *s = w->cur_society;
                    char prose[160];
                    snprintf(prose,sizeof(prose),"The local polity is classified as %s. The ledger records a population of %u and technology tier %u.",
                             g_polity_lbl[s->polity_kind%7u],s->population,s->tech_tier);
                    int y=archive_intro(g,cx,cy,edge,archive_bottom,ds_bin_str(&w->planet.bin,s->name,NULL),prose);
                    const char *labels[]={"Order / Autonomy","Secrecy / Openness","Tradition / Innovation","Trade / Honour"};
                    int scores[]={s->val_order,s->val_secrecy,s->val_tradition,s->val_mercantile};
                    archive_values(app,g,cx,y,edge,archive_bottom,"Civic values",labels,scores,_countof(labels),true);
                } else {
                    archive_intro(g,cx,cy,edge,archive_bottom,"Local society","No local polity is listed for this site.");
                }
            } else {
                static const DsColumn columns[] = {{"Entry", 18, true}, {"Op", 18, true}, {"Template", 28, true},
                                                    {"Arg 0", 18, true}, {"Arg 1", 18, true}};
                draw_text_u8(dc, g->f_table_head, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "VM LOG");
                int y = cy + hdr_h + sc(g, 8);
                int lrh = sc(g, 26);
                table_row(g,cx,y,rr,y+lrh,-1,columns,NULL,_countof(columns));
                y += lrh;
                uint32_t st = (w->vm.log_count > 16u) ? (w->vm.log_count - 16u) : 0u;
                int first = y;
                for (uint32_t i = st; i < w->vm.log_count; ++i) {
                    if (!visible_row(app,(int)(i-st),first,archive_bottom-sc(g,8),lrh)) continue;
                    char values[5][16];
                    snprintf(values[0],sizeof(values[0]),"%u",i);
                    snprintf(values[1],sizeof(values[1]),"0x%02X",w->vm.logs[i].op_source);
                    snprintf(values[2],sizeof(values[2]),"%u",w->vm.logs[i].template_id);
                    snprintf(values[3],sizeof(values[3]),"%d",w->vm.logs[i].arg0);
                    snprintf(values[4],sizeof(values[4]),"%d",w->vm.logs[i].arg1);
                    const char *cells[] = {values[0],values[1],values[2],values[3],values[4]};
                    table_row(g,cx,y,rr,y+lrh,(int)(i-st),columns,cells,_countof(columns));
                    y += lrh;
                }
            }
        } else if (app->right_page == DS_RPAGE_WORLDS) {
            if (!app->module_count) {
                draw_text_u8(dc, g->f_body, th->muted, cx, cy, reading_column(g, cx, rr), archive_bottom, DT_WORDBREAK,
                             "No solar-system modules found in modules\\. Place system folders beside DeepSky.exe or run build-system.ps1.");
            } else {
                int gap = sc(g, 12), card_h = sc(g, 82);
                bool grid = (rr - cx) >= sc(g, 760);
                int cols = grid ? 2 : 1;
                int grid_r = grid ? plan_min(rr, cx + sc(g, 960)) : plan_min(rr, cx + sc(g, 700));
                int card_w = (grid_r - cx - (cols - 1) * gap) / cols;
                for (unsigned i = 0; i < app->module_count; ++i) {
                    int x = cx + (int)(i % (unsigned)cols) * (card_w + gap);
                    int y = cy + (int)(i / (unsigned)cols) * (card_h + gap);
                    if (y + card_h > archive_bottom) break;
                    const DsModuleInfo *mod = &app->modules[i];
                    bool active = mod->system_id == w->system_id &&
                                  mod->content_hash == w->sys.bin.header->content_hash;
                    bool hot = is_hot(app, DS_HIT_WORLD, i);
                    int inset = sc(g, 14);
                    COLORREF edge = active ? th->accent : hot ? th->water : th->border;
                    draw_rect(dc, x, y, x + card_w, y + card_h, active ? th->tab_act : hot ? th->ribbon : th->bg_alt);
                    draw_frame(dc, x, y, x + card_w, y + card_h, edge, active || hot ? 2 : 1);
                    if (active) draw_rect(dc, x, y, x + sc(g, 4), y + card_h, th->accent);
                    const char *badge = active ? "Current journey"
                                      : mod->has_save ? "Resume journey \xE2\x80\xBA"
                                                      : "Open journey \xE2\x80\xBA";
                    int bw = measure_text_w(dc, g->f_caps, badge) + sc(g, 16);
                    int bx = x + card_w - inset - bw, by = y + sc(g, 12), bb = by + sc(g, 24);
                    draw_rect(dc, bx, by, x + card_w - inset, bb, active ? th->accent : th->ribbon);
                    draw_frame(dc, bx, by, x + card_w - inset, bb, active ? th->accent : th->water, 1);
                    draw_text_u8(dc, g->f_caps, active ? th->bg : th->water, bx, by, x + card_w - inset, bb,
                                 DT_SINGLELINE | DT_CENTER | DT_VCENTER, badge);
                    draw_text_u8(dc, g->f_h2, th->ink, x + inset, y + sc(g, 8), bx - sc(g, 8), y + sc(g, 40),
                                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, mod->name);
                    char meta[96];
                    snprintf(meta, sizeof(meta), "%u bodies  \xC2\xB7  %.1f MB",
                             (unsigned)mod->body_count,
                             (double)mod->total_bytes / (1024.0 * 1024.0));
                    draw_text_u8(dc, g->f_num, th->muted, x + inset, y + sc(g, 44), x + card_w - inset, y + card_h - sc(g, 10),
                                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, meta);
                    if (!active) add_hit(app, x, y, x + card_w, y + card_h, DS_HIT_WORLD, (uint8_t)i, 0);
                }
            }        } else if (app->right_page == DS_RPAGE_SETTINGS) {
            draw_settings(app,g,cx,cy,reading_column(g,cx,rr),archive_bottom);
        } else if (app->right_page == DS_RPAGE_HULL) {
            const DsVesselState *v=&w->vm.vessel;
            int edge=reading_column(g,cx,rr),row=sc(g,28);
            int y=archive_intro(g,cx,cy,edge,archive_bottom,"Expedition vessel",
                                ds_world_at_port(w) ? "Docked at the spaceport." : "Away from the spaceport.");
            draw_text_u8(dc,g->f_table_head,th->ink,cx,y,edge,y+row,DT_SINGLELINE|DT_VCENTER,"Ship status");
            y+=row;
            table_row(g,cx,y,edge,y+row,-1,fact_columns,NULL,_countof(fact_columns));
            y+=row;
            const char *labels[]={"Hull","Fuel","Supplies","Coins","Salt","Journey ticks"};
            int current[]={v->hull,v->fuel,v->supply,w->vm.currency[0],w->vm.currency[1]};
            int limits[]={v->hull_max,v->fuel_max,v->supply_max};
            for (unsigned i=0;i<_countof(labels) && y+row<=archive_bottom;++i) {
                char value[32];
                if (i<_countof(limits)) snprintf(value,sizeof(value),"%d / %d",current[i],limits[i]);
                else if (i<_countof(current)) snprintf(value,sizeof(value),"%d",current[i]);
                else snprintf(value,sizeof(value),"%llu",(unsigned long long)w->vm.world_ticks);
                table_cells(g,cx,y,edge,y+row,i,labels[i],value);
                y+=row;
            }
        } else if (app->right_page == DS_RPAGE_MODULES) {
            static const DsColumn files[] = {{"File", 37, false}, {"Bytes", 23, true}, {"XXH64", 40, false}};
            int row = sc(g,28), y = cy;
            table_row(g,cx,y,rr,y+row,-1,files,NULL,_countof(files));
            y += row;
            char system[24];
            snprintf(system,sizeof(system),"system-%03u.bin",w->system_id);
            const char *names[] = {"core.bin",system,w->planet.filename};
            const DsFileHeader *headers[] = {w->core.bin.header,w->sys.bin.header,w->planet.bin.header};
            for (unsigned i=0;i<_countof(names);++i) {
                char bytes[24], hash[24];
                snprintf(bytes,sizeof(bytes),"%llu",(unsigned long long)headers[i]->total_bytes);
                snprintf(hash,sizeof(hash),"%016llX",(unsigned long long)headers[i]->content_hash);
                const char *cells[] = {names[i],bytes,hash};
                table_row(g,cx,y,rr,y+row,(int)i,files,cells,_countof(files));
                y += row;
            }
            y += sc(g,8);
            char display[64];
            snprintf(display,sizeof(display),"%d%% DPI / %d%% zoom",MulDiv(g->base_dpi,100,96),g->zoom_pct);
            table_cells(g,cx,y,rr,y+row,0,"Journey",w->has_delta_file ? "Saved" : "Unsaved");
            y += row;
            table_cells(g,cx,y,rr,y+row,1,"Display",display);
            y += row;
            table_cells(g,cx,y,rr,y+row,2,"Theme [F9]",g->dark_mode ? "Dark" : "Parchment");
            y += row;
            char counts[72];
            snprintf(counts,sizeof(counts),"%u bodies / %u sites / %u locks",
                     w->sys.body_count,w->planet.site_count,w->planet.lock_count);
            table_cells(g,cx,y,rr,y+row,3,"World totals",counts);
            y += row;
            snprintf(counts,sizeof(counts),"%u spaces / %u laws / %u terms",w->dspace_count,w->vm.law_count,w->dterm_count);
            table_cells(g,cx,y,rr,y+row,4,"Journey records",counts);
            y += row + sc(g,14);
            draw_text_u8(dc,g->f_table_head,th->ink,cx,y,rr,y+sc(g,24),DT_SINGLELINE|DT_VCENTER,"Type credits");
            draw_text_u8(dc,g->f_body,th->ink,cx,y+sc(g,30),reading_column(g,cx,rr),archive_bottom-sc(g,8),
                         DT_WORDBREAK|DT_EXTERNALLEADING,
                         "Homebrew fonts by Solbera and Ners (CC BY-SA 4.0). Cinzel by Natanael Gama (SIL OFL 1.1).");
        } else {
            int edge=reading_column(g,cx,rr);
            char prose[192];
            snprintf(prose,sizeof(prose),"Position %s. Planetary survey for %s in %s.",
                     w->loc_code,w->lex_seg[1],w->lex_seg[0]);
            int y=archive_intro(g,cx,cy,edge,archive_bottom,w->lex_seg[1],prose);
            const char *labels[]={"Strata","Zones","Countries","Sites","Built floors","Rooms","Polities","Mechanisms","Locks"};
            int totals[]={w->planet.domain_count,w->planet.zone_count,w->planet.region_count,w->planet.site_count,
                          w->planet.level_count,w->planet.space_count,w->planet.society_count,w->planet.mech_count,
                          w->planet.lock_count};
            archive_values(app,g,cx,y,edge,archive_bottom,"Survey totals",labels,totals,_countof(labels),false);
        }

    }

    draw_line(dc,pad,archive_bottom,W-pad,archive_bottom,th->border,1);
    int save_left=rr-measure_text_w(dc,g->f_caps,"Save journey [Ctrl+S]")-sc(g,18);
    draw_text_u8(dc,g->f_caps,th->ok,save_left,archive_bottom,rr,H-frame_m,
                 DT_SINGLELINE|DT_VCENTER|DT_CENTER,"Save journey [Ctrl+S]");
    add_hit(app,save_left,archive_bottom,rr,H-frame_m,DS_HIT_SAVE_BTN,0,0);
    if (action_visible && app->left_tab == DS_LTAB_WAYS && app->combat != DS_COMBAT_ACTIVE) {
        int drop=save_left-measure_text_w(dc,g->f_caps,"Random drop")-sc(g,20);
        draw_text_u8(dc,g->f_caps,choice_color(g,DS_HIT_EXIT),drop,archive_bottom,save_left,H-frame_m,
                     DT_SINGLELINE|DT_VCENTER|DT_CENTER,"Random drop");
        add_hit(app,drop,archive_bottom,save_left,H-frame_m,DS_HIT_RANDOM_BTN,0,0);
        save_left=drop;
    }
    if (app->scroll_max > 0) {
        char hint[80];
        snprintf(hint,sizeof(hint),"PgUp / PgDn    ·    %d / %d",app->scroll+1,app->scroll_max+1);
        draw_text_u8(dc,g->f_caps,th->muted,lx,archive_bottom,save_left,H-frame_m,
                     DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,hint);
    } else if (archive_visible &&
               (!strncmp(app->banner_note,"Journey saved",13) || !strncmp(app->banner_note,"Save failed",11))) {
        draw_text_u8(dc,g->f_caps,th->ink,lx,archive_bottom,save_left,H-frame_m,
                     DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,app->banner_note);
    } else {
        char foot[128];
        snprintf(foot, sizeof(foot), "Ticks %llu   \xC2\xB7   Coin %d   \xC2\xB7   Fuel %d/%d   \xC2\xB7   Supply %d/%d",
                 (unsigned long long)w->vm.world_ticks, w->vm.currency[0],
                 w->vm.vessel.fuel, w->vm.vessel.fuel_max, w->vm.vessel.supply, w->vm.vessel.supply_max);
        draw_text_u8(dc, g->f_num, th->muted, lx, archive_bottom, save_left - sc(g, 12), H - frame_m,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, foot);
    }

    draw_prompt(app,g,W,H);
}

/* =========================================================================
 * Win32 Window Loop & Input Router
 * ========================================================================= */

typedef struct {
    DsHudApp        app;
    DsGfx           gfx;
    bool            fullscreen;
    unsigned        shift_keys;
    WINDOWPLACEMENT saved_wp;
} DsWinState;

static void toggle_fullscreen(HWND hwnd, DsWinState *st) {
    DWORD style = (DWORD)GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (!st->fullscreen) {
        st->saved_wp.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwnd, &st->saved_wp);
        MONITORINFO mi; memset(&mi, 0, sizeof(mi)); mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongPtrW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            st->fullscreen = true;
        }
    } else {
        SetWindowLongPtrW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &st->saved_wp);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        st->fullscreen = false;
    }
}

static const DsHitRect *hit_at(const DsHudApp *app, int x, int y) {
    for (uint32_t i = 0u; i < app->hit_count; ++i) {
        const DsHitRect *h = &app->hits[i];
        if (x >= h->left && x < h->right && y >= h->top && y < h->bottom) return h;
    }
    return NULL;
}

static void handle_click(DsHudApp *app, int x, int y) {
    if (app->walk.active || app->hall_step) return;
    app->focus_kind = DS_HIT_NONE;
    const DsHitRect *h = hit_at(app,x,y);
    if (app->pending) {
        if (h && (h->kind == DS_HIT_CONFIRM || h->kind == DS_HIT_CANCEL))
            answer_prompt(app,h->kind == DS_HIT_CONFIRM);
        return;
    }
    if (h) {
        app->hover_kind = DS_HIT_NONE;
        app->scroll = 0;
        switch (h->kind) {
            case DS_HIT_HERO:
                app->viewed_hero=h->param0; app->right_page=DS_RPAGE_CHAR;
                app->book_side=DS_BOOK_ARCHIVE; break;
            case DS_HIT_MAP_LEVEL:
            case DS_HIT_MAP_ROOM:
                app->browsing = true;
                app->map_level = h->param1;
                app->map_room = h->kind == DS_HIT_MAP_ROOM ? h->param0 :
                    h->param1 == app->world.cur_space->level_id ? app->world.cur_space->space_id : UINT16_MAX;
                break;
            case DS_HIT_LEFT_PAGE:  open_page(app,false,h->param0); break;
            case DS_HIT_ARCHIVE_PAGE: open_page(app,true,h->param0); break;
            case DS_HIT_ACTION_SECTION: app->action_section[app->left_tab]=h->param0; break;
            case DS_HIT_VIEW_BEARING:
                start_turn(app,h->param0);
                break;
            case DS_HIT_ROOM_NOTES:
                app->expanded=false;
                app->left_tab=DS_LTAB_SCENE;
                app->action_section[DS_LTAB_SCENE]=h->param0;
                break;
            case DS_HIT_MAST_WORLDS:
                switch_book_side(app, DS_BOOK_ARCHIVE);
                app->right_page = DS_RPAGE_WORLDS;
                break;
            case DS_HIT_MAST_THEME:
                app->toggle_theme = true;
                break;
            case DS_HIT_MAST_SETTINGS:
                switch_book_side(app, DS_BOOK_ARCHIVE);
                app->right_page = DS_RPAGE_SETTINGS;
                break;
            case DS_HIT_SIDE_ACTION:
                switch_book_side(app, DS_BOOK_ACTION);
                break;
            case DS_HIT_SIDE_ARCHIVE:
                switch_book_side(app, DS_BOOK_ARCHIVE);
                break;
            case DS_HIT_MAP_SCALE: {
                app->zoom_tier=map_scales[h->param0];
                app->browsing=false;
                if (app->zoom_tier==6) app->atlas_selected=false;
                break;
            }
            case DS_HIT_ATLAS_COUNTRY: atlas_open_country(app,((uint32_t)h->param0<<16)|h->param1); break;
            case DS_HIT_ATLAS_REGION: atlas_open_region(app,((uint32_t)h->param0<<16)|h->param1,4,true); break;
            case DS_HIT_ATLAS_SITE: atlas_open_site(app,((uint32_t)h->param0<<16)|h->param1,5); break;
            case DS_HIT_WORLD:
                if (h->param0 < app->module_count) {
                    app->pending = DS_HIT_WORLD;
                    app->pending_id = h->param0;
                    snprintf(app->prompt, sizeof(app->prompt), "Save this journey and open %s?",
                             app->modules[h->param0].name);
                }
                break;
            case DS_HIT_COMBAT: show_combat(app); break;
            case DS_HIT_COMBAT_POLICY: set_combat_policy(app,h->param0); break;
            case DS_HIT_DISPATCH:
                app->expanded=false;
                show_dispatch(app);
                break;
            case DS_HIT_DISPATCH_ACTION: use_dispatch(app,(enum DsDispatchAction)h->param0,false); break;
            case DS_HIT_LEFT_TAB:
                app->book_side = DS_BOOK_ACTION;
                app->left_tab = h->param0;
                break;
            case DS_HIT_RIGHT_PAGE:
                app->book_side = DS_BOOK_ARCHIVE;
                app->right_page = h->param0;
                break;
            case DS_HIT_RAIL_SEC:   app->rail_sec[app->right_page] = h->param0; break;
            case DS_HIT_SUB_FILTER: app->sub_filter[app->right_page][app->rail_sec[app->right_page] % 6u] = h->param0; break;
            case DS_HIT_ACTION:     run_space_action(app, h->param0); break;
            case DS_HIT_EXIT:       travel(app, h->param0); break;
            case DS_HIT_REFUEL:     refuel(app); break;
            case DS_HIT_PORT:       travel_to_port(app); break;
            case DS_HIT_EXPAND:     toggle_view(app); break;
            case DS_HIT_SAVE_BTN: {
                int rc = ds_world_save_delta(&app->world, app->viewed_hero, app->pos_x, app->pos_y, app->facing);
                if (rc == DS_BIN_OK) {
                    snprintf(app->banner_note, sizeof(app->banner_note),
                             "Journey saved (XXH64 0x%016llX).",
                             (unsigned long long)app->world.last_save_hash);
                } else {
                    snprintf(app->banner_note, sizeof(app->banner_note), "Save failed (rc=%d).", rc);
                }
                break;
            }
            case DS_HIT_RANDOM_BTN:
                request_drop(app);
                break;
            case DS_HIT_NEXT_STEP:
                run_next_step(app);
                break;
            default: break;
        }
        if (!app->pending) app->hit_count=0; /* Wait for the selected page's hit targets. */
        return;
    }
}

/* Traverse logical choices once, even when an exit also has a map cell and a marker. */
static void select_choice(DsHudApp *app, int direction) {
    const DsWorld *w = &app->world;
    int actions = app->expanded ? 0 : 4;
    bool fuel = !app->expanded && ds_world_at_port(w);
    bool port = !app->expanded && !fuel && w->planet.body_id == 0 && app->left_tab == DS_LTAB_PORT &&
                ds_world_port_ticks(&app->world) != UINT32_MAX;
    int end = actions + (int)w->exit_count;
    int count = end + fuel + port;
    if (!count) return;
    int n = direction > 0 ? -1 : 0;
    if (app->focus_kind == DS_HIT_ACTION) n = app->focus_param;
    else if (app->focus_kind == DS_HIT_EXIT) n = actions + app->focus_param;
    else if (app->focus_kind) n = end;
    n = (n + count + direction) % count;
    app->focus_kind = n < actions ? DS_HIT_ACTION : n < end ? DS_HIT_EXIT : fuel ? DS_HIT_REFUEL : DS_HIT_PORT;
    app->focus_param = (uint8_t)(n < actions ? n : n < end ? n - actions : 0);
    if (app->expanded) return;
    app->left_tab=app->focus_kind==DS_HIT_ACTION ? DS_LTAB_GOALS :
                  app->focus_kind==DS_HIT_EXIT ? DS_LTAB_WAYS : DS_LTAB_PORT;
    if (app->left_tab==DS_LTAB_WAYS) app->action_section[DS_LTAB_WAYS]=0;
}

static bool choice_key(DsHudApp *app, WPARAM key, bool shift, bool repeat) {
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) key = key - VK_NUMPAD0 + '0';
    bool digit = key >= '0' && key <= '9';
    int arrow = key == VK_LEFT || key == VK_UP ? -1 : key == VK_RIGHT || key == VK_DOWN ? 1 : 0;
    if (key == VK_TAB || (arrow && app->focus_kind)) {
        app->book_side=DS_BOOK_ACTION;
        select_choice(app, arrow ? arrow : shift ? -1 : 1);
        return true;
    }
    if (repeat && (digit || key == VK_RETURN)) return true;
    uint8_t kind = app->focus_kind, id = app->focus_param;
    app->focus_kind = DS_HIT_NONE;
    if (key == VK_ESCAPE && kind) return true;
    if (key == VK_RETURN) {
        if (!kind && app->book_side == DS_BOOK_ACTION && app->left_tab == DS_LTAB_VIEW && !app->expanded) {
            run_next_step(app);
            return true;
        }
        app->book_side=DS_BOOK_ACTION;
        if (!kind) select_choice(app, 1);
        else if (kind == DS_HIT_ACTION) run_space_action(app, id);
        else if (kind == DS_HIT_EXIT) travel(app, id);
        else if (kind == DS_HIT_REFUEL) refuel(app);
        else if (kind == DS_HIT_PORT) travel_to_port(app);
        return true;
    }
    if (!digit) return false;
    app->book_side=DS_BOOK_ACTION;
    uint8_t idx = key == '0' ? 9 : (uint8_t)(key - '1');
    if (idx < DS_GOAL_COUNT) {
        app->expanded = false;
        app->left_tab = DS_LTAB_GOALS;
    }

    run_space_action(app, idx);
    return true;
}

static void start_timers(HWND hwnd, DsHudApp *app) {
    if (app->walk.active && !SetTimer(hwnd, WALK_TIMER, 16, NULL))
        advance_walk(app, UINT64_MAX);
    bool viewing_combat = app->book_side == DS_BOOK_ACTION && app->left_tab == DS_LTAB_EXHIBIT && !app->expanded;
    if (app->combat == DS_COMBAT_ACTIVE && viewing_combat) {
        UINT delay=app->combat_trace.count ? (app->combat_impact ? COMBAT_RESULT_MS : COMBAT_SETUP_MS) :
                   (app->exchanges ? EXCHANGE_PAUSE_MS : ENCOUNTER_INTRO_MS);
        if (!app->combat_timer) app->combat_timer=SetTimer(hwnd,COMBAT_TIMER,delay,NULL)!=0;
    } else {
        KillTimer(hwnd, COMBAT_TIMER);
        app->combat_timer = false;
    }
}

static RECT walk_area(const DsHudApp *app) {
    const DsHitRect *v = &app->walk.viewport;
    return (RECT){v->left, v->top, v->right, v->bottom};
}

static LRESULT CALLBACK hud_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DsWinState *st = (DsWinState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
            st = (DsWinState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            gfx_rebuild_fonts(&st->gfx, (int)GetDpiForWindow(hwnd), 100);
            start_timers(hwnd,&st->app);
            return 0;
        }
        case WM_DPICHANGED: {
            if (st) {
                int new_dpi = (int)HIWORD(wp);
                gfx_rebuild_fonts(&st->gfx, new_dpi, st->gfx.zoom_pct);
                const RECT *r = (const RECT *)lp;
                if (r) {
                    SetWindowPos(hwnd, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_SETFOCUS:
            if (st) st->shift_keys = ((GetKeyState(VK_LSHIFT) & 0x8000) ? 1u : 0u) |
                                     ((GetKeyState(VK_RSHIFT) & 0x8000) ? 2u : 0u);
            return 0;
        case WM_KILLFOCUS:
            if (st) st->shift_keys = 0;
            return 0;
        case WM_TIMER:
            if (st && wp == WALK_TIMER && st->app.walk.active) {
                advance_walk(&st->app, GetTickCount64());
                RECT area = walk_area(&st->app);
                if (!st->app.walk.active) {
                    KillTimer(hwnd, WALK_TIMER);
                    start_timers(hwnd,&st->app);
                }
                InvalidateRect(hwnd, st->app.walk.active && !IsRectEmpty(&area) ? &area : NULL, FALSE);
            }
            if (st && wp == COMBAT_TIMER && st->app.combat == DS_COMBAT_ACTIVE && !st->app.pending) {
                KillTimer(hwnd,COMBAT_TIMER);
                st->app.combat_timer=false;
                advance_combat(&st->app);
                start_timers(hwnd,&st->app);
                InvalidateRect(hwnd,NULL,FALSE);
            }
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st && st->app.walk.active) {
                RECT area = walk_area(&st->app);
                if (EqualRect(&area, &ps.rcPaint) && draw_walk(hdc, area, &st->app, st->gfx.dark_mode)) {
                    EndPaint(hwnd, &ps);
                    return 0;
                }
            }
            RECT rc; GetClientRect(hwnd, &rc);
            int w = rc.right - rc.left, h = rc.bottom - rc.top;
            if (st && w > 0 && h > 0) {
                HDC mem = CreateCompatibleDC(hdc);
                HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
                HGDIOBJ old = SelectObject(mem, bmp);
                st->gfx.dc = mem;
                paint_hud(&st->app, &st->gfx, w, h);
                BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
                SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_SIZE:
            if (st) st->app.scroll = 0;
            return 0;
        case WM_MOUSEWHEEL:
            if (st && !st->app.walk.active && st->app.scroll_max) {
                scroll_rows(&st->app, GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -1 : 1);
                InvalidateRect(hwnd,NULL,FALSE);
            }
            return 0;
        case WM_MOUSEMOVE:
        case WM_MOUSELEAVE:
            if (st && !st->app.walk.active) {
                DsHudApp *app = &st->app;
                const DsHitRect *hit = msg == WM_MOUSEMOVE ?
                    hit_at(app, (int)(short)LOWORD(lp), (int)(short)HIWORD(lp)) : NULL;
                if (hit) SetCursor(LoadCursorW(NULL, MAKEINTRESOURCEW(32649)));
                uint8_t kind = hit && (hit->kind==DS_HIT_EXIT || hit->kind==DS_HIT_ACTION ||
                                       hit->kind==DS_HIT_ATLAS_SITE || hit->kind==DS_HIT_REFUEL ||
                                       hit->kind==DS_HIT_PORT || hit->kind==DS_HIT_VIEW_BEARING ||
                                       hit->kind==DS_HIT_ROOM_NOTES || hit->kind==DS_HIT_DISPATCH ||
                                       hit->kind==DS_HIT_NEXT_STEP || hit->kind==DS_HIT_DISPATCH_ACTION ||
                                       hit->kind==DS_HIT_COMBAT_POLICY || hit->kind==DS_HIT_SAVE_BTN ||
                                       hit->kind==DS_HIT_RANDOM_BTN || hit->kind==DS_HIT_CONFIRM ||
                                       hit->kind==DS_HIT_CANCEL || hit->kind==DS_HIT_WORLD ||
                                       hit->kind==DS_HIT_MAST_WORLDS || hit->kind==DS_HIT_MAST_THEME ||
                                       hit->kind==DS_HIT_MAST_SETTINGS || hit->kind==DS_HIT_SIDE_ACTION ||
                                       hit->kind==DS_HIT_SIDE_ARCHIVE) ?
                               hit->kind : DS_HIT_NONE;
                uint32_t id = kind == DS_HIT_ATLAS_SITE ? ((uint32_t)hit->param0<<16)|hit->param1 :
                              kind ? hit->param0 : 0;
                if (app->hover_kind != kind || app->hover_param != id) {
                    if (kind && !app->hover_kind) {
                        TRACKMOUSEEVENT track = { sizeof(track), TME_LEAVE, hwnd, 0 };
                        TrackMouseEvent(&track);
                    }
                    app->hover_kind = kind;
                    app->hover_param = id;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return 0;
        case WM_LBUTTONDOWN:
            if (st && !st->app.walk.active) {
                SetFocus(hwnd);
                handle_click(&st->app, (int)(short)LOWORD(lp), (int)(short)HIWORD(lp));
                if (st->app.toggle_theme) {
                    st->app.toggle_theme = false;
                    st->gfx.dark_mode = !st->gfx.dark_mode;
                    st->gfx.th = st->gfx.dark_mode ? &g_theme_dark : &g_theme_parchment;
                }
                start_timers(hwnd, &st->app);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case WM_KEYUP:
            if (st && wp == VK_SHIFT) st->shift_keys &= ~(LOBYTE(HIWORD(lp)) == 0x36 ? 2u : 1u);
            return 0;
        case WM_KEYDOWN: {
            if (!st) return 0;
            DsHudApp *app = &st->app;
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (wp == VK_SHIFT) {
                st->shift_keys |= LOBYTE(HIWORD(lp)) == 0x36 ? 2u : 1u;
                return 0;
            }
            if (wp == VK_CONTROL) return 0;
            if (app->pending) {
                if (!(lp & (1L << 30)) && (wp == VK_RETURN || wp == VK_ESCAPE)) {
                    answer_prompt(app,wp == VK_RETURN);
                    start_timers(hwnd,app);
                    InvalidateRect(hwnd,NULL,FALSE);
                }
                return 0;
            }
            if (app->walk.active) {
                if (wp != VK_ESCAPE && !(ctrl && wp == 'S')) return 0;
                advance_walk(app, UINT64_MAX);
                KillTimer(hwnd, WALK_TIMER);
                start_timers(hwnd,app);
                InvalidateRect(hwnd, NULL, FALSE);
                if (wp == VK_ESCAPE) return 0;
            }
            if (app->hall_step) {
                if (!(lp & (1L << 30))) {
                    if (wp == VK_UP || wp == VK_DOWN) take_step(app,wp == VK_UP);
                    else if (wp == VK_ESCAPE) app->hall_step=0;
                    start_timers(hwnd,app);
                    InvalidateRect(hwnd,NULL,FALSE);
                }
                return 0;
            }
            app->hover_kind = DS_HIT_NONE;
            if (wp == VK_PRIOR || wp == VK_NEXT) {
                scroll_rows(app,wp == VK_PRIOR ? -3 : 3);
                InvalidateRect(hwnd,NULL,FALSE);
                return 0;
            }
            if ((wp >= 'A' && wp <= 'Z') || (wp >= '0' && wp <= '9') || (wp >= VK_NUMPAD0 && wp <= VK_NUMPAD9) ||
                (wp >= VK_F1 && wp <= VK_F5) || wp == VK_ESCAPE || wp == VK_SPACE ||
                wp == VK_OEM_4 || wp == VK_OEM_6 || wp == VK_OEM_COMMA || wp == VK_OEM_PERIOD || ctrl)
                app->scroll = 0;
            if (wp == VK_F11) { toggle_fullscreen(hwnd, st); return 0; }
            if (wp == VK_F6 || wp == VK_F7) {
                if (!(lp & (1L << 30))) {
                    switch_book_side(app,wp==VK_F6 ? DS_BOOK_ACTION : DS_BOOK_ARCHIVE);
                    InvalidateRect(hwnd,NULL,FALSE);
                }
                return 0;
            }
            if (wp == VK_F8) {
                app->right_page=DS_RPAGE_WORLDS;
                app->expanded=false;
                app->book_side=DS_BOOK_ARCHIVE;
                app->hit_count=0;
                app->focus_kind=DS_HIT_NONE;
                InvalidateRect(hwnd,NULL,FALSE);
                return 0;
            }
            if (wp == VK_F9)  {
                st->gfx.dark_mode = !st->gfx.dark_mode;
                st->gfx.th = st->gfx.dark_mode ? &g_theme_dark : &g_theme_parchment;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (wp == VK_F10) {
                app->right_page = DS_RPAGE_SETTINGS;
                app->book_side=DS_BOOK_ARCHIVE;
                app->expanded = false;
                app->focus_kind = DS_HIT_NONE;
                InvalidateRect(hwnd,NULL,FALSE);
                return 0;
            }
            if (ctrl && (wp == VK_OEM_PLUS || wp == VK_ADD)) {
                gfx_rebuild_fonts(&st->gfx, st->gfx.base_dpi, st->gfx.zoom_pct + 10);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && (wp == VK_OEM_MINUS || wp == VK_SUBTRACT)) {
                gfx_rebuild_fonts(&st->gfx, st->gfx.base_dpi, st->gfx.zoom_pct - 10);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && wp == '0') {
                gfx_rebuild_fonts(&st->gfx, st->gfx.base_dpi, 100);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (wp >= VK_F1 && wp <= VK_F5) {
                app->viewed_hero = (uint8_t)(wp - VK_F1);
                app->right_page = DS_RPAGE_CHAR;
                app->book_side=DS_BOOK_ARCHIVE;
                app->expanded = false;
                app->focus_kind = DS_HIT_NONE;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && wp == 'S') {
                int rc = ds_world_save_delta(&app->world, app->viewed_hero, app->pos_x, app->pos_y, app->facing);
                if (rc == DS_BIN_OK) {
                    snprintf(app->banner_note, sizeof(app->banner_note),
                             "Journey saved (XXH64 0x%016llX).",
                             (unsigned long long)app->world.last_save_hash);
                } else {
                    snprintf(app->banner_note, sizeof(app->banner_note), "Save failed (rc=%d).", rc);
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && wp == 'D') {
                app->focus_kind = DS_HIT_NONE;
                if (!(lp & (1L << 30))) request_drop(app);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && app->book_side==DS_BOOK_ARCHIVE && app->right_page==DS_RPAGE_SETTINGS && wp>='1' && wp<='3') {
                if (!(lp & (1L << 30))) set_combat_policy(app,(unsigned)(wp-'1'));
                InvalidateRect(hwnd,NULL,FALSE);
                return 0;
            }
            if (ctrl && (wp==VK_LEFT || wp==VK_RIGHT || wp==VK_UP || wp==VK_DOWN)) {
                cycle_book(app,wp==VK_LEFT || wp==VK_RIGHT,wp==VK_LEFT || wp==VK_UP ? -1 : 1);
                InvalidateRect(hwnd,NULL,FALSE);
                return 0;
            }
            if (ctrl) return 0;
            bool shift=st->shift_keys!=0;
            if (shift && (wp==VK_LEFT || wp==VK_RIGHT)) {
                if (!(lp&(1L<<30))) {
                    app->book_side=DS_BOOK_ACTION;
                    app->focus_kind=DS_HIT_NONE;
                    sidestep(app,wp==VK_RIGHT);
                    InvalidateRect(hwnd,NULL,FALSE);
                }
                return 0;
            }
            if (choice_key(app, wp, shift, (lp & (1L << 30)) != 0)) {
                start_timers(hwnd, app);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (app->expanded && wp >= 'A' && wp <= 'Z' && wp != 'P') app->expanded = false;
            switch (wp) {
                case 'R': case 'C': case 'M': case 'G': case 'O':
                    app->book_side=DS_BOOK_ARCHIVE; break;
                case 'S': case 'V': case 'E': case 'W': case 'H': case 'P': case 'F':
                case 'J':
                case VK_UP: case VK_DOWN: case VK_LEFT: case VK_RIGHT: case VK_SPACE:
                    app->book_side=DS_BOOK_ACTION; break;
            }
            switch (wp) {
                case VK_SPACE: if (!(lp & (1L << 30))) toggle_view(app); break;
                case VK_ESCAPE:
                    if (app->expanded) {
                        app->expanded = false;
                    } else if (app->book_side != DS_BOOK_ACTION || app->left_tab != DS_LTAB_VIEW) {
                        app->book_side = DS_BOOK_ACTION;
                        app->left_tab = DS_LTAB_VIEW;
                    }
                    break;
                case 'S': app->left_tab = DS_LTAB_SCENE; break;
                case 'V': app->left_tab = DS_LTAB_VIEW; break;
                case 'E': show_combat(app); break;
                case 'J': show_dispatch(app); break;
                case 'Y': case 'U':
                    if (app->book_side == DS_BOOK_ACTION &&
                        (app->left_tab == DS_LTAB_DISPATCH || app->left_tab == DS_LTAB_VIEW) &&
                        !(lp & (1L << 30))) {
                        DsDispatch lead;
                        if (ds_world_dispatch(&app->world,&lead)) {
                            if (wp == 'U') use_dispatch(app,DS_DISPATCH_SELL,false);
                            else use_dispatch(app,lead.state == DS_DISPATCH_OPEN ? DS_DISPATCH_SEARCH :
                                              DS_DISPATCH_PUBLISH,false);
                        }
                    }
                    break;
                case 'W': app->left_tab = DS_LTAB_WAYS; break;
                case 'R': app->right_page = DS_RPAGE_RECORD; break;
                case 'C': app->right_page = DS_RPAGE_CHAR; break;
                case 'M':
                    app->browsing=false; app->atlas_selected=false; app->zoom_tier=6; app->right_page=DS_RPAGE_MAP;
                    break;
                case 'G': app->right_page = DS_RPAGE_GAZETTEER; break;
                case 'H': app->left_tab = DS_LTAB_PORT; break;
                case 'P': if (!(lp & (1L << 30))) travel_to_port(app); break;
                case 'F': if (!(lp & (1L << 30))) refuel(app); break;
                case 'O': app->right_page = DS_RPAGE_MODULES; break;
                case VK_OEM_4: cycle_view(app,-1); break;
                case VK_OEM_6: cycle_view(app,1); break;
                case VK_OEM_COMMA: {
                    uint8_t rs = app->rail_sec[app->right_page] % 6u;
                    app->sub_filter[app->right_page][rs] = (uint8_t)((app->sub_filter[app->right_page][rs] + 3u) % 4u); break;
                }
                case VK_OEM_PERIOD: {
                    uint8_t rs = app->rail_sec[app->right_page] % 6u;
                    app->sub_filter[app->right_page][rs] = (uint8_t)((app->sub_filter[app->right_page][rs] + 1u) % 4u); break;
                }
                case VK_UP:
                case VK_DOWN:
                    if (!(lp & (1L << 30))) take_step(app, wp == VK_UP);
                    start_timers(hwnd,app);
                    break;
                case VK_LEFT:
                case VK_RIGHT:
                    if (!(lp & (1L << 30))) start_turn(app,(app->facing+(wp==VK_LEFT ? 3u : 1u))&3u);
                    start_timers(hwnd,app);
                    break;
                default: break;
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_DESTROY:
            ds_view_close();
            if (st) { gfx_free_fonts(&st->gfx); ds_world_close(&st->app.world); }
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

#ifdef DS_HUD_MAIN
static int hud_run(const char *sys_dir, uint16_t system_id, bool use_catalog) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    DsWinState *st = (DsWinState *)calloc(1u, sizeof(DsWinState));
    if (!st) return 1;

    DsHudApp *app = &st->app;
    bool opened = use_catalog ? ds_world_open_default(&app->world, &app->viewed_hero, &app->pos_x,
                                                      &app->pos_y, &app->facing)
                              : ds_world_open(&app->world, sys_dir, system_id, &app->viewed_hero, &app->pos_x,
                                              &app->pos_y, &app->facing);
    if (!opened) {
        char emsg[1280];
        snprintf(emsg, sizeof(emsg),
                 "DeepSky v3 could not open world data.\n\nDirectory: %s\nSystem: %u\nDetail: %s",
                 sys_dir ? sys_dir : "modules\\ (auto-discovery)", use_catalog ? app->world.system_id : system_id,
                 st->app.world.last_err[0] ? st->app.world.last_err : "unknown error");
        MessageBoxA(NULL, emsg, "DeepSky v3", MB_ICONERROR);
        free(st);
        return 1;
    }

    app->module_count = ds_world_scan_modules(app->modules, DS_MAX_MODULES);
    st->app.zoom_tier = 6u;
    st->app.facing &= 3u;
    if (!on_room_grid(st->app.world.cur_space,st->app.pos_x,st->app.pos_y))
        st->app.pos_x = st->app.pos_y = 0;
    st->app.left_tab = DS_LTAB_VIEW;
    st->app.right_page = DS_RPAGE_MAP;
    welcome(&st->app);
    app->combat_policy = load_combat_policy();
    if (ds_party_threat(&app->world)) {
        app->combat = DS_COMBAT_ACTIVE;
        snprintf(app->combat_intro,sizeof(app->combat_intro),"The encounter resumes.");
        show_combat(app);
    }

    HINSTANCE hinst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc; memset(&wc, 0, sizeof(wc)); wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = hud_wndproc;
    wc.hInstance = hinst;
    wc.hIcon = (HICON)LoadImageW(hinst, MAKEINTRESOURCEW(DS_APP_ICON), IMAGE_ICON,
                                GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    wc.hIconSm = (HICON)LoadImageW(hinst, MAKEINTRESOURCEW(DS_APP_ICON), IMAGE_ICON,
                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512)); /* IDC_ARROW */
    wc.lpszClassName = L"DeepSkyV3LiveHud";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0u, wc.lpszClassName, L"DeepSky v3",
                                WS_OVERLAPPEDWINDOW,
                                CW_USEDEFAULT, CW_USEDEFAULT, 1440, 860, NULL, NULL, hinst, st);
    if (!hwnd) { ds_world_close(&st->app.world); free(st); return 1; }
    ShowWindow(hwnd, SW_SHOWMAXIMIZED);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0u, 0u) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    free(st);
    return 0;
}

int WINAPI wWinMain(HINSTANCE h, HINSTANCE p, LPWSTR cmd, int show) {
    (void)h; (void)p; (void)cmd; (void)show;
    if (__argc == 1) return hud_run(NULL, 0, true);
    if (__argc==3 && !wcscmp(__wargv[1],L"--world")) {
        wchar_t *end=NULL;
        unsigned long id=wcstoul(__wargv[2],&end,10);
        if (end!=__wargv[2] && !*end && id<=UINT16_MAX) return hud_run(NULL,(uint16_t)id,false);
        return 1;
    }

    /* Explicit world folders keep their original journey.delta. */
    unsigned long sid = 1;
    if (__argc >= 3) {
        wchar_t *end;
        sid = wcstoul(__wargv[2], &end, 10);
        if (__argc > 3 || __wargv[2][0] < L'0' || __wargv[2][0] > L'9' || *end || sid > UINT16_MAX) {
            MessageBoxW(NULL, L"Usage: DeepSky.exe [directory [system-id]]", L"DeepSky v3", MB_ICONERROR);
            return 1;
        }
    }
    char dir[1024];
    if (!WideCharToMultiByte(CP_UTF8, 0, __wargv[1], -1, dir, sizeof(dir), NULL, NULL)) return 1;
    return hud_run(dir, (uint16_t)sid, false);
}
#endif
