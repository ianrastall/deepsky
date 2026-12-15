/* ds_hud_win32.c — DeepSky v3 Native Win11 x64 Live Rulebook HUD (C17, Full Per-Monitor DPI)
 *
 * build-system.ps1 compiles the verified world and icon into the executable.
 */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "ds_hud_win32.h"
#include "ds_resources.h"
#include "ds_wireframe.h"
#include <stdio.h>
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
    RGB(253, 250, 244), /* bg_alt (map/wireframe canvas) */
    RGB(243, 235, 220), /* ribbon */
    RGB(238, 228, 210), /* tab_act */
    RGB(246, 241, 231), /* row_alt */
    RGB(242, 235, 221), /* callout */
    RGB(212, 198, 174), /* border */
    RGB(142,  58,  41), /* accent */
    RGB( 44,  34,  26), /* ink */
    RGB( 91,  78,  65), /* muted */
    RGB( 46, 108,  70), /* ok */
    RGB( 72, 118, 134), /* water */
    RGB(224, 236, 240)  /* water_fill */
};

static const DsTheme g_theme_dark = {
    RGB( 18,  24,  32), /* bg */
    RGB( 25,  34,  45), /* bg_alt */
    RGB( 33,  44,  56), /* ribbon */
    RGB( 69,  52,  48), /* tab_act */
    RGB( 47,  60,  75), /* row_alt */
    RGB( 48,  44,  46), /* callout */
    RGB(100, 119, 137), /* border */
    RGB(255, 162, 117), /* accent */
    RGB(250, 246, 234), /* ink */
    RGB(205, 216, 226), /* muted */
    RGB(132, 226, 162), /* ok */
    RGB(140, 212, 242), /* water */
    RGB( 30,  66,  79)  /* water_fill */
};

static const char *g_left_tabs[4]   = { "SCENE  S", "VIEW  V", "EXHIBIT  E", "WAYS  W" };
static const char *g_right_pages[6] = { "RECORD  R", "CHAR  C", "MAP  M", "GAZ  G", "HULL  H", "MOD  O" };
static const char *g_rail_record[4] = { "LEDGER", "LAW-BOOK", "FACTIONS", "LOG" };
static const char *g_rail_char[5]   = { "CORE", "SKILLS", "TECHS", "GEAR", "FORM" };
static const char *g_sub_techs[4]   = { "All", "Combat", "Utility", "Reflex" };
static const char *g_sub_ledger[4]  = { "People", "Goods", "Marks", "Things" };
static const char *g_way_names[7]   = { "North", "East", "South", "West", "Up", "Down", "Cross" };
static const char *g_polity_lbl[7]  = { "Feudal", "Guild", "Conclave", "Theocracy", "Directorate", "Syndicate", "Commune" };
static const char *g_mode_lbl[5]    = { "Delve", "Voyage", "Expedition", "Facility", "Void" };

typedef struct {
    HDC            dc;
    HFONT          f_brand, f_title, f_h2, f_body, f_body_bold, f_caps, f_mono;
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

static void gfx_free_fonts(DsGfx *g) {
    if (g->f_brand)     DeleteObject(g->f_brand);
    if (g->f_title)     DeleteObject(g->f_title);
    if (g->f_h2)        DeleteObject(g->f_h2);
    if (g->f_body)      DeleteObject(g->f_body);
    if (g->f_body_bold) DeleteObject(g->f_body_bold);
    if (g->f_caps)      DeleteObject(g->f_caps);
    if (g->f_mono)      DeleteObject(g->f_mono);
    g->f_brand = g->f_title = g->f_h2 = g->f_body = g->f_body_bold = g->f_caps = g->f_mono = NULL;
}

static void gfx_rebuild_fonts(DsGfx *g, int base_dpi, int zoom_pct) {
    gfx_free_fonts(g);
    g->base_dpi = (base_dpi >= 72) ? base_dpi : 96;
    if (zoom_pct < 80)  zoom_pct = 80;
    if (zoom_pct > 160) zoom_pct = 160;
    g->zoom_pct = zoom_pct;
    g->eff_dpi  = MulDiv(g->base_dpi, g->zoom_pct, 100);
    if (g->eff_dpi < 72) g->eff_dpi = 72;

    g->f_brand     = make_font(L"Georgia",  sc(g, 34), FW_BOLD);
    g->f_title     = make_font(L"Georgia",  sc(g, 25), FW_BOLD);
    g->f_h2        = make_font(L"Segoe UI", sc(g, 20), FW_BOLD);
    g->f_body      = make_font(L"Segoe UI", sc(g, 17), FW_NORMAL);
    g->f_body_bold = make_font(L"Segoe UI", sc(g, 17), FW_SEMIBOLD);
    g->f_caps      = make_font(L"Segoe UI", sc(g, 14), FW_SEMIBOLD);
    g->f_mono      = make_font(L"Consolas", sc(g, 15), FW_NORMAL);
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

static int draw_text_u8(HDC dc, HFONT font, COLORREF col, int l, int t, int r, int b,
                        UINT fmt, const char *utf8) {
    if (r <= l || b <= t || !utf8 || !utf8[0]) return 0;
    wchar_t wbuf[512];
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, 512);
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
    int n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wbuf, 256);
    if (n <= 1) return 0;
    HGDIOBJ of = SelectObject(dc, font);
    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(dc, wbuf, n - 1, &sz);
    SelectObject(dc, of);
    return sz.cx;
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

static void reset_lock_ui(DsHudApp *app) {
    memset(&app->lock_ui, 0, sizeof(app->lock_ui));
    for (int i = 0; i < 4; ++i) app->lock_ui.blank_vals[i] = -1;
}

enum { WALK_TIMER = 1, APPROACH_MS = 680 };

static void arrive(DsHudApp *app, uint32_t idx) {
    if (ds_world_travel_exit(&app->world, idx, app->banner_note, sizeof(app->banner_note))) {
        reset_lock_ui(app);
        app->pos_x = app->pos_y = 0;
        app->hit_count = 0;
    }
}

static void advance_walk(DsHudApp *app, uint64_t now) {
    DsWalk *walk = &app->walk;
    if (!walk->active) return;
    uint64_t elapsed = now - walk->start;
    if (elapsed < walk->turn_ms + APPROACH_MS) {
        walk->elapsed = (uint32_t)elapsed;
        return;
    }
    walk->active = false;
    app->facing = (uint8_t)((app->facing + walk->quarters + 4) % 4);
    arrive(app, walk->exit_id);
}

static void travel(DsHudApp *app, uint32_t idx) {
    if (app->walk.active || idx >= app->world.exit_count) return;
    const DsExitView *e = &app->world.exits[idx];
    int target = ds_door_bearing(&app->world, idx);
    if (target < 0 || e->state == 1 || e->state == 2) {
        arrive(app, idx);
        return;
    }
    int turns = (target + 4 - app->facing) % 4;
    if (turns == 3) turns = -1;
    app->walk = (DsWalk){.start = GetTickCount64(), .quarters = turns, .exit_id = (uint8_t)idx,
                         .active = true, .turn_ms = turns == 2 ? 1040u : turns ? 620u : 0u};
    app->left_tab = DS_LTAB_VIEW;
    app->hit_count = 0;
    snprintf(app->banner_note, sizeof(app->banner_note), "Moving to %s    ·    Esc to skip", e->dest_label);
}

static double ease(double t) { return t * t * (3 - 2 * t); }

static bool draw_walk(HDC dc, RECT area, const DsHudApp *app, bool dark) {
    const DsWalk *walk = &app->walk;
    double bearing = app->facing, approach = 0;
    if (walk->elapsed < walk->turn_ms)
        bearing += walk->quarters * ease((double)walk->elapsed / walk->turn_ms);
    else {
        bearing += walk->quarters;
        approach = ease((double)(walk->elapsed - walk->turn_ms) / APPROACH_MS);
    }
    return ds_wireframe_walk(dc, area, &app->world, bearing, app->pos_y, dark, walk->exit_id, approach);
}

static void travel_to_port(DsHudApp *app) {
    if (app->lock_ui.active || app->world.planet.body_id != 0 || ds_world_at_port(&app->world)) return;
    if (app->right_page != DS_RPAGE_HULL || app->expanded) {
        app->expanded = false;
        app->right_page = DS_RPAGE_HULL;
        return;
    }
    if (ds_world_travel_to_port(&app->world, app->banner_note, sizeof(app->banner_note))) {
        app->pos_x = app->pos_y = 0;
        app->left_tab = DS_LTAB_VIEW;
        app->hit_count = 0;
    }
}

static void refuel(DsHudApp *app) {
    app->expanded = false;
    app->right_page = DS_RPAGE_HULL;
    ds_world_refuel(&app->world, app->banner_note, sizeof(app->banner_note));
}

static void exit_label(const DsExitView *ev, char *buf, size_t cap) {
    if (ev->to_body_id != DS_NONE_U16) {
        snprintf(buf, cap, "%s   /   %u fuel   /   %u ticks", ev->dest_label, ev->fuel_cost, ev->travel_ticks);
    } else {
        snprintf(buf, cap, "%-7s  %-26s  %u sq", g_way_names[ev->way % 7u], ev->dest_label, ev->squares);
    }
}

static void run_space_action(DsHudApp *app, uint8_t idx) {
    DsWorld *w = &app->world;
    if (idx == 0u) {
        if (w->cur_mech) ds_world_operate_mech(w, app->focused_hero, app->banner_note, sizeof(app->banner_note));
        else             ds_world_inspect_space(w, app->focused_hero, app->banner_note, sizeof(app->banner_note));
    } else if (idx == 1u) {
        ds_world_inspect_space(w, app->focused_hero, app->banner_note, sizeof(app->banner_note));
    } else if (idx == 2u) {
        app->expanded = false;
        if (w->cur_lock) {
            bool was = app->lock_ui.active;
            reset_lock_ui(app);
            app->lock_ui.active = !was;
            snprintf(app->banner_note, sizeof(app->banner_note),
                     "Lock opened for %s. Pick candidate or press Enter to submit.", w->lex_seg[5]);
        } else {
            DsExecCtx ctx; memset(&ctx, 0, sizeof(ctx));
            ctx.actor_idx = app->focused_hero; ctx.target_idx = 5u;
            const DsTechniqueDef *td = &w->core.techs[22];
            ctx.active_channel = td->channel;
            ds_vm_exec(&w->vm, &ctx, &w->core.ops[td->op_offset], td->op_count);
            app->left_tab = DS_LTAB_EXHIBIT;
            snprintf(app->banner_note, sizeof(app->banner_note),
                     "Arc Discharge (%s) -> Sentry1 %d/22 HP, Sentry2 %d/22 HP.",
                     (ctx.outcome & DS_OUT_ANY_PASS) ? "HIT" : "MISS",
                     w->vm.actors[5].base.hp, w->vm.actors[6].base.hp);
        }
    } else if (idx == 3u) {
        DsExecCtx ctx; memset(&ctx, 0, sizeof(ctx));
        ctx.actor_idx = app->focused_hero;
        DsEffectOp rest = { DS_OP_APPLY_REST, DS_TGT_ALL_ALLIES, 0, 0, 1, 1, 0 };
        if (!ds_vm_exec(&w->vm, &ctx, &rest, 1u) || ctx.outcome != DS_OUT_SUCCESS) {
            snprintf(app->banner_note, sizeof(app->banner_note), "Short rest requires 1 supply.");
            return;
        }
        snprintf(app->banner_note, sizeof(app->banner_note),
                 "Short rest taken. Focus restored, Supply %d/%d.",
                 w->vm.vessel.supply, w->vm.vessel.supply_max);
    } else if (idx >= 4u && (uint32_t)(idx - 4u) < w->exit_count) {
        travel(app, idx - 4u);
    }
}

/* =========================================================================
 * Perspective Wireframe & Live Map Renderers (100% DPI-Scaled)
 * ========================================================================= */

static void toggle_view(DsHudApp *app) {
    if (app->lock_ui.active) return;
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
    bool hot = is_hot(app, kind, id);
    int radius = sc(g, hot ? 18 : 15);
    if (pt.x < area.left || pt.x >= area.right || pt.y < area.top || pt.y >= area.bottom) return;
    int x = pt.x, y = pt.y;
    if (x < area.left + radius) x = area.left + radius;
    if (x > area.right - radius) x = area.right - radius;
    int l = x - radius, r = x + radius, t = y - radius, b = y + radius;
    if (t < area.top || b > area.bottom) return;
    char number[8];
    if (kind == DS_HIT_EXIT) strcpy(number, exit_key(id));
    else snprintf(number, sizeof(number), "%u", id + 1u);
    COLORREF ink = choice_color(g, kind), paper = g->th->bg_alt;
    draw_rect(g->dc, l, t, r, b, hot ? paper : ink);
    draw_frame(g->dc, l, t, r, b, hot ? ink : paper, sc(g, 2));
    draw_text_u8(g->dc, g->f_h2, hot ? ink : paper, l, t, r, b, DT_SINGLELINE | DT_CENTER | DT_VCENTER, number);
    add_hit(app, l, t, r, b, kind, id, 0);
}

static void draw_view(DsHudApp *app, const DsGfx *g, int l, int t, int r, int b) {
    const DsTheme *th = g->th;
    int bar = sc(g, 26);
    RECT area = {l, t, r, b - bar};
    DsViewAnchors anchors;
    bool marked = !app->expanded && !app->lock_ui.active && area.bottom - t >= sc(g, 104);
    if (app->walk.active) {
        app->walk.viewport = (DsHitRect){l, t, r, area.bottom};
        draw_walk(g->dc, area, app, g->dark_mode);
    } else if (!ds_wireframe_scene(g->dc, area, &app->world, app->facing, app->pos_y, g->dark_mode,
                            marked ? &anchors : NULL)) {
        draw_rect(g->dc, l, t, r, area.bottom, th->bg_alt);
    } else if (marked) {
        scene_marker(app, g, area, anchors.inspect, DS_HIT_ACTION, 0);
        scene_marker(app, g, area, anchors.lock, DS_HIT_ACTION, 2);
        for (uint8_t i = 0; i < app->world.exit_count; ++i)
            scene_marker(app, g, area, anchors.exits[i], DS_HIT_EXIT, i);
    }
    draw_frame(g->dc, l, t, r, area.bottom, th->border, 1);
    draw_rect(g->dc, l, area.bottom, r, b, th->ribbon);
    int right = r - sc(g, 8);
    const char *toggle = app->expanded ? "SPACE   /   RETURN" : "SPACE   /   EXPAND";
    int left = right - measure_text_w(g->dc, g->f_caps, toggle);
    draw_text_u8(g->dc, g->f_caps, th->accent, left, area.bottom, right, b, DT_SINGLELINE | DT_RIGHT | DT_VCENTER,
                 toggle);
    char line[164];
    snprintf(line, sizeof(line), "%s   ·   %u ways      ← →  Turn      ↑ ↓  Step", g_way_names[app->facing & 3u],
             app->world.exit_count);
    if (measure_text_w(g->dc, g->f_caps, line) > left - l - sc(g, 16))
        snprintf(line, sizeof(line), "%s   ← → Turn   ↑ ↓ Step", g_way_names[app->facing & 3u]);
    draw_text_u8(g->dc, g->f_caps, th->ink, l + sc(g, 8), area.bottom, left - sc(g, 8), b,
                 DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, line);
    if (!app->lock_ui.active) add_hit(app, l, t, r, b, DS_HIT_EXPAND, 0, 0);
}

static void draw_expanded(DsHudApp *app, const DsGfx *g, int width, int height) {
    DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    int pad = sc(g,14), title = sc(g,48), row = sc(g,64);
    int cols = width < sc(g,900) ? 3 : 6;
    int rows = ((int)w->exit_count + cols - 1)/cols;
    int y = height - pad - row*rows;
    char line[192];
    snprintf(line,sizeof(line),"%s   /   %s   /   %s", w->lex_seg[1], w->lex_seg[5], w->space_name);
    int stats = width - pad - sc(g, 300);
    draw_text_u8(g->dc,g->f_h2,th->ink,pad,0,stats,title,DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,line);
    snprintf(line,sizeof(line),"WTR %u%%   LGT %u%%   PWR %u%%   FUEL %d   COIN %d",
             w->vm.space_ch[DS_SPCH_WATER],w->vm.space_ch[DS_SPCH_LIGHT],
             w->vm.space_ch[DS_SPCH_POWER],w->vm.vessel.fuel,w->vm.currency[0]);
    draw_text_u8(g->dc,g->f_mono,th->muted,stats,0,width-pad,title,DT_VCENTER | DT_RIGHT | DT_SINGLELINE,line);
    int status = sc(g,34);
    draw_view(app,g,pad,title,width-pad,y-status);
    draw_text_u8(g->dc,g->f_body,th->ink,pad,y-status,width-pad,y,
                 DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,app->banner_note);
    for (int i=0; i<(int)w->exit_count; ++i) {
        const DsExitView *e=&w->exits[i];
        int count=(int)w->exit_count-(i/cols)*cols;
        if (count>cols) count=cols;
        int cell=(width-2*pad+sc(g,6))/count;
        int x=pad+(i%cols)*cell, top=y+(i/cols)*row;
        int right=x+cell-sc(g,6), bot=top+row-sc(g,3);
        bool ahead=e->way==app->facing;
        draw_rect(g->dc,x,top,right,bot,ahead ? th->tab_act : th->ribbon);
        char key[12]="";
        if (i<6) snprintf(key,sizeof(key),"[%s]  ",exit_key(i));
        if (e->to_body_id!=DS_NONE_U16)
            snprintf(line,sizeof(line),"%s%u fuel  ·  %u ticks",key,e->fuel_cost,e->travel_ticks);
        else
            snprintf(line,sizeof(line),"%s%s  ·  %u sq%s",key,g_way_names[e->way%7],e->squares,ahead ? "  ·  Ahead" : "");
        int mid=(top+bot)/2;
        UINT fmt=DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_VCENTER;
        draw_text_u8(g->dc,g->f_caps,th->accent,x+3,top,right-3,mid,fmt,line);
        draw_text_u8(g->dc,g->f_body_bold,th->ink,x+3,mid,right-3,bot,fmt,e->dest_label);
        draw_frame(g->dc,x,top,right,bot,is_hot(app,DS_HIT_EXIT,i) ? th->accent : th->border,2);
        add_hit(app,x,top,right,bot,DS_HIT_EXIT,(uint8_t)i,0);
    }
}

static void draw_bearings(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    int gap = sc(g, 10), bar = sc(g, 25);
    int width = (right-left-2*gap)/3, height = width*3/5;
    if (height > bottom-top-2*bar) height = bottom-top-2*bar;
    if (height < sc(g, 75)) {
        height = bottom-top-bar;
    } else {
        draw_text_u8(g->dc,g->f_caps,g->th->muted,left,top,right,top+bar,
                     DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,"OTHER BEARINGS   /   CLICK A VIEW TO TURN");
        top += bar;
    }
    if (height < sc(g, 48) || width < sc(g, 90)) return;
    static const char *relative[] = { "LEFT", "BEHIND", "RIGHT" };
    for (int i=0; i<3; ++i) {
        uint8_t f = (uint8_t)((app->facing+3-i)&3);
        int x = left + i*(width+gap), y=top;
        RECT area = {x,y,x+width,y+height};
        ds_wireframe_draw(g->dc,area,&app->world,f,app->pos_y,g->dark_mode);
        draw_frame(g->dc,x,y,x+width,y+height,g->th->border,1);
        char caption[48];
        snprintf(caption,sizeof(caption),"%s   /   %s",relative[i],g_way_names[f]);
        draw_text_u8(g->dc,g->f_caps,g->th->accent,x,y+height,x+width,y+height+bar,
                     DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS,caption);
        add_hit(app,x,y,x+width,y+height+bar,DS_HIT_BEARING,f,0);
    }
}

static void draw_live_map(DsHudApp *app, const DsGfx *g, int cx, int cy, int rr, int bot) {
    DsWorld *w = &app->world;
    HDC dc = g->dc;
    const DsTheme *th = g->th;

    int top = cy;
    int mw = rr - cx, mh = bot - top;
    draw_rect(dc, cx, top, rr, bot, th->bg_alt);
    draw_frame(dc, cx, top, rr, bot, th->border, 1);

    if (app->zoom_tier == 0u) {
        /* Stagger bodies to leave room for direct routes past a neighbour. */
        uint32_t bc = w->sys.body_count < 6 ? w->sys.body_count : 6;
        int bw = sc(g,48), bh = sc(g,22);
        int span = mw - 2*bw - sc(g, 20);
        int offset = mh/5;
        POINT nodes[6];
        for (uint32_t i=0; i<bc; ++i) {
            nodes[i].x = cx+bw+sc(g,10)+(bc>1 ? span*(int)i/(int)(bc-1) : span/2);
            nodes[i].y = top+mh/2+((i&1u) ? -offset : offset);
        }
        for (uint32_t i=0; i<w->sys.orbit_count; ++i) {
            const DsOrbitalEdge *e = &w->sys.orbits[i];
            if (e->from_body>=bc || e->to_body>=bc) continue;
            POINT a=nodes[e->from_body], b=nodes[e->to_body];
            bool local=e->from_body==w->planet.body_id || (!(e->flags&1) && e->to_body==w->planet.body_id);
            COLORREF col=local ? th->accent : th->muted;
            draw_line(dc,a.x,a.y,b.x,b.y,col,local ? 2 : 1);
            int mx=(a.x+b.x)/2, my=(a.y+b.y)/2;
            char price[48];
            snprintf(price,sizeof(price),"%u fuel",e->fuel_cost);
            int half=measure_text_w(dc,g->f_caps,price)/2+sc(g,6);
            draw_rect(dc,mx-half,my-bh/2,mx+half,my+bh/2,th->bg_alt);
            draw_text_u8(dc,g->f_caps,col,mx-half,my-bh/2,mx+half,my+bh/2,
                         DT_CENTER | DT_SINGLELINE | DT_VCENTER,price);
        }
        for (uint32_t i=0; i<bc; ++i) {
            int x=nodes[i].x, y=nodes[i].y;
            bool here=i==w->planet.body_id;
            draw_rect(dc,x-bw,y-bh,x+bw,y+bh,here ? th->tab_act : th->bg);
            draw_frame(dc,x-bw,y-bh,x+bw,y+bh,here ? th->accent : th->ink,here ? 2 : 1);
            draw_text_u8(dc,g->f_caps,here ? th->accent : th->ink,x-bw+2,y-bh,x+bw-2,y+bh,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                         ds_bin_str(&w->sys.bin,w->sys.bodies[i].name,NULL));
        }
    } else if (app->zoom_tier <= 2u && w->planet.loaded) {
        uint32_t dc_cnt = w->planet.domain_count;
        int y = top + sc(g, 16);
        int row_h = sc(g, 34), step = sc(g, 42);
        for (uint32_t d = 0u; d < dc_cnt && y + row_h < bot - sc(g, 8); ++d) {
            const DsDomainRec *dm = &w->planet.domains[d];
            bool here = (w->cur_domain && w->cur_domain->domain_id == dm->domain_id);
            draw_rect(dc, cx + sc(g, 16), y, rr - sc(g, 16), y + row_h,
                      here ? th->tab_act : d & 1u ? th->row_alt : th->bg);
            draw_frame(dc, cx + sc(g, 16), y, rr - sc(g, 16), y + row_h, here ? th->accent : th->border, here ? 2 : 1);
            char row[144];
            snprintf(row, sizeof(row), "%-14s  Z=%+d  Mode: %-10s  Zones: %u",
                     ds_bin_str(&w->planet.bin, dm->name, NULL), (int)dm->stratum_z,
                     g_mode_lbl[dm->traversal_mode % 5u], dm->zone_count);
            draw_text_u8(dc, g->f_mono, here ? th->accent : th->ink,
                         cx + sc(g, 26), y, rr - sc(g, 22), y + row_h,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, row);
            y += step;
        }
    } else if (w->cur_level) {
        uint32_t n = w->cur_level->space_count;
        if (n > 20u) n = 20u;
        bool short_map = mh < sc(g, 325);
        int mpad = sc(g, short_map ? 6 : 12);
        int gap  = sc(g, short_map ? 6 : 9);
        int cell_w = (mw - mpad * 2 + gap) / 5;
        int rows = ((int)n + 4)/5;
        int cell_h = sc(g, 64);
        if (rows && rows*(cell_h+gap) > mh-2*mpad+gap)
            cell_h = (mh-2*mpad+gap)/rows-gap;
        bool ids_only = cell_h < sc(g, 58) || cell_w-gap < sc(g, 85);
        if (ids_only && cell_h > sc(g, 38)) cell_h = sc(g,38);
        POINT node[20];
        int y_end = top + mpad;
        for (uint32_t i = 0u; i < n; ++i) {
            int row = i/5, col = i%5;
            if (row%2) col = 4-col;
            int gy = top + mpad + row * (cell_h + gap);
            if (gy + cell_h > bot - mpad || cell_h < sc(g,18)) { n = i; break; }
            node[i] = (POINT){ cx + mpad + col*cell_w, gy };
            y_end = gy + cell_h;
        }
        /* Draw links before nodes. Row breaks in the schematic are turns. */
        const DsSiteIndex *range = &w->planet.index[w->cur_site->site_id];
        for (uint32_t k=range->links; k<range->mechs; ++k) {
            const DsLinkRec *lk=&w->planet.links[w->planet.refs[k]];
            if (lk->from_site != w->cur_site->site_id || lk->to_site != lk->from_site ||
                lk->from_level != w->cur_level->level_id || lk->to_level != lk->from_level ||
                lk->to_body_id != DS_NONE_U16 || lk->from_space >= n || lk->to_space >= n) continue;
            POINT a=node[lk->from_space], b=node[lk->to_space];
            int dx=(cell_w-gap)/2, dy=cell_h/2;
            draw_line(dc,a.x+dx,a.y+dy,b.x+dx,b.y+dy,th->muted,1);
        }
        for (uint32_t i = 0u; i < n; ++i) {
            const DsSpaceRec *sp = &w->planet.spaces[w->cur_level->first_space + i];
            int gx = node[i].x, gy = node[i].y;
            bool here = (w->cur_space && w->cur_space->space_id == sp->space_id);
            bool is_lk = (w->cur_lock && w->cur_lock->space_id == sp->space_id && w->cur_lock->level_id == sp->level_id);
            bool adjacent = false, hot = false;
            for (uint32_t j = 0; j < w->exit_count; ++j) {
                const DsExitView *e=&w->exits[j];
                if (e->to_body_id==DS_NONE_U16 && e->to_site==sp->site_id && e->to_level==sp->level_id && e->to_space==i) {
                    adjacent = true;
                    hot = is_hot(app, DS_HIT_EXIT, j);
                    add_hit(app,gx,gy,gx+cell_w-gap,gy+cell_h,DS_HIT_EXIT,(uint8_t)j,0);
                    break;
                }
            }
            COLORREF fill = here ? th->tab_act : is_lk ? th->callout :
                            (g->dark_mode && ((i/5)%2)) ? th->row_alt : th->bg;
            draw_rect(dc, gx, gy, gx + cell_w - gap, gy + cell_h, hot ? th->water_fill : fill);
            draw_frame(dc, gx, gy, gx + cell_w - gap, gy + cell_h, here ? th->accent : adjacent ? th->ok : th->border, here ? 2 : 1);
            char lbl[32];
            if (sp->space_id == 0u) snprintf(lbl, sizeof(lbl), "S0 HUB");
            else if (is_lk)         snprintf(lbl, sizeof(lbl), "S%u LOCK", (unsigned)sp->space_id);
            else                    snprintf(lbl, sizeof(lbl), "S%u", (unsigned)sp->space_id);
            draw_text_u8(dc, g->f_caps, here ? th->accent : adjacent ? th->ok : th->ink,
                         gx + 2, gy + 2, gx + cell_w - gap - 2, gy + (ids_only ? cell_h-2 : sc(g,23)),
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE, lbl);
            if (ids_only) continue;
            char name[64];
            ds_world_space_label(w,sp,name,sizeof(name));
            int line_top = measure_text_w(dc,g->f_caps,name) <= cell_w-gap-6 ? 30 : 22;
            draw_text_u8(dc,g->f_caps,th->muted,gx+3,gy+sc(g,line_top),gx+cell_w-gap-3,gy+cell_h-1,
                         DT_CENTER | DT_WORDBREAK | DT_END_ELLIPSIS,name);
        }
        if (!short_map && y_end+sc(g,34)<bot) {
            draw_text_u8(dc,g->f_caps,th->ok,cx+mpad,y_end+sc(g,5),rr-mpad,y_end+sc(g,34),
                         DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS,"GREEN OUTLINE   /   CLICK TO TRAVEL");
        }
        draw_bearings(app,g,cx+mpad,y_end+sc(g,short_map ? 6 : 36),rr-mpad,bot-mpad);
    } else {
        draw_bearings(app,g,cx+sc(g,18),top+sc(g,18),rr-sc(g,18),bot-sc(g,18));
    }
}

/* =========================================================================
 * Masthead, action tray and main paint pass
 * ========================================================================= */

static void draw_masthead(const DsGfx *g, const DsWorld *w, int width, int t, int b, int pad) {
    const COLORREF navy = RGB(24, 47, 60), gold = RGB(246, 195, 114), cream = RGB(255, 249, 229);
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
    char place[144];
    snprintf(place, sizeof(place), "%s   /   %s", w->lex_seg[0], w->lex_seg[1]);
    x += sc(g, 18);
    end = x + measure_text_w(dc, g->f_h2, place) + sc(g, 8);
    draw_text_u8(dc, g->f_h2, cream, x, t, end, b, fmt, place);
    const char *keys[] = {
        "Digits  Choose     Tab  Select     Enter  Confirm     F1–F5  Party     Ctrl+S  Save     F9  Theme     F11  Fullscreen",
        "Digits  Choose     Tab  Select     Enter  Confirm     F9  Theme     Ctrl +/−  Zoom", "Tab  Select     Enter  Confirm"};
    for (int i = 0; i < 3; ++i) {
        if (width - pad - end < measure_text_w(dc, g->f_caps, keys[i])) continue;
        draw_text_u8(dc, g->f_caps, cream, end, t, width - pad, b, fmt | DT_RIGHT, keys[i]);
        break;
    }
}

static void welcome(DsHudApp *app) {
    const DsWorld *w = &app->world;
    if (!w->has_delta_file && !ds_world_at_port(w)) {
        snprintf(app->banner_note, sizeof(app->banner_note),
                 "You arrive at %s, site %u. Explore here or press H for the spaceport.",
                 w->lex_seg[5], w->cur_site->site_id);
        return;
    }
    snprintf(app->banner_note, sizeof(app->banner_note), "%s %s. Turn with ← → or %s.",
             w->has_delta_file ? "Back at" : "You arrive at", w->space_name,
             w->cur_level ? "click a scene number" : "choose a route below");
}

/* Use the same colors and shortcut numbers in the scene and the tray. */
static void choice(DsHudApp *app, const DsGfx *g, int l, int t, int r, int b, uint8_t kind, uint8_t id,
                   const char *title, const char *detail) {
    const DsTheme *th = g->th;
    COLORREF color = choice_color(g, kind);
    bool hot = is_hot(app, kind, id);
    bool narrow = r - l < sc(g, 196);
    int badge = sc(g, narrow ? 28 : 36), gap = sc(g, narrow ? 5 : 9);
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

static void draw_choices(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom, int split) {
    DsWorld *w = &app->world;
    int gap = sc(g, 6);
    int rh = (bottom - top - gap) / 2;
    int span = (split - left - gap) / 2;
    char supply[48], mech[48];
    bool narrow = span < sc(g, 200);
    snprintf(supply, sizeof(supply), narrow ? "1 of %d supply" : "Use 1 supply  ·  %d left", w->vm.vessel.supply);
    snprintf(mech, sizeof(mech), "Mechanism %u", w->cur_mech ? w->cur_mech->mech_id : 0);
    const char *titles[] = {w->cur_mech ? (narrow ? "Operate" : "Cycle mechanism") : "Inspect room", "Survey clues",
                            w->cur_lock ? "Site lock" : "Arc discharge", "Short rest"};
    const char *notes[] = {w->cur_mech ? mech : w->space_name, narrow ? "Record terms" : "Record terms in ledger",
                           w->cur_lock ? (ds_world_lock_is_solved(w, w->cur_lock->lock_id) ? "Solved"
                                          : narrow                                         ? "Unsolved"
                                                                                           : "Solve the mystery")
                                       : "Target the sentries",
                           supply};
    for (uint8_t i = 0; i < 4; ++i) {
        int x = left + (i % 2) * (span + gap), y = top + (i / 2) * (rh + gap);
        choice(app, g, x, y, x + span, y + rh, DS_HIT_ACTION, i, titles[i], notes[i]);
    }

    int n = (int)w->exit_count + (ds_world_at_port(w) ? 1 : 0);
    if (!n) return;
    left = split + sc(g, 14);
    int cols = (n + 1) / 2;
    for (int i = 0; i < n; ++i) {
        int row = i / cols, col = i % cols;
        int count = row ? n - cols : cols;
        int x = left + col * (right - left + gap) / count;
        int end = left + (col + 1) * (right - left + gap) / count - gap;
        int y = top + row * (rh + gap);
        if ((unsigned)i == w->exit_count) {
            choice(app, g, x, y, end, y + rh, DS_HIT_REFUEL, 0, "Refuel", "1 coin per unit");
            continue;
        }
        const DsExitView *e = &w->exits[i];
        char desc[80];
        bool launch = e->to_body_id != DS_NONE_U16;
        const char *name = e->dest_label;
        if (launch) {
            name = ds_bin_str(&w->sys.bin, w->sys.bodies[e->to_body_id].name, NULL);
            snprintf(desc, sizeof(desc), "Launch · %u fuel · %u ticks", e->fuel_cost, e->travel_ticks);
            if (measure_text_w(g->dc, g->f_caps, desc) > end - x - sc(g, 54))
                snprintf(desc, sizeof(desc), "%u fuel · %u ticks", e->fuel_cost, e->travel_ticks);
        } else {
            snprintf(desc, sizeof(desc), "%s  ·  %u sq%s", g_way_names[e->way % 7], e->squares,
                     e->state == 1 || e->state == 2 ? "  ·  Locked"
                     : e->way == app->facing        ? "  ·  Ahead"
                                                    : "");
        }
        choice(app, g, x, y, end, y + rh, DS_HIT_EXIT, (uint8_t)i, name, desc);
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
        return;
    }
    draw_frame(dc, frame_m, frame_m, W - frame_m, H - frame_m, th->border, 1);

    bool compact = H < sc(g, 690);
    bool narrow = W < sc(g, 1060);
    int top_y0 = frame_m;
    int top_y1 = top_y0 + sc(g, compact ? 45 : 56);
    int split_x = W / 2;
    draw_masthead(g, w, W, top_y0, top_y1, pad);

    /* 2. 5-Hero Party Strip */
    int strip_top = top_y1 + 2;
    int card_h    = sc(g, compact ? 44 : 52);
    int strip_pad = sc(g, compact ? 3 : 6);
    int strip_bot = strip_top + card_h + strip_pad * 2;
    draw_rect(dc, frame_m + 1, strip_top, W - frame_m - 1, strip_bot, th->ribbon);
    draw_line(dc, frame_m + 1, strip_bot, W - frame_m - 1, strip_bot, th->border, 1);

    int cur_w  = sc(g, 164);
    int card_g = sc(g, 6);
    int card_w = (W - pad * 2 - cur_w - card_g * 5) / 5;
    static const char *band_ch[3] = { "F", "M", "B" };

    for (uint8_t i = 0u; i < 5u; ++i) {
        const DsActor *h = &w->vm.actors[i];
        int cl = pad + (int)i * (card_w + card_g);
        int cr = cl + card_w;
        int ct = strip_top + strip_pad;
        int cb = ct + card_h;
        bool foc = (i == app->focused_hero);
        draw_rect(dc, cl, ct, cr, cb, foc ? th->bg : th->ribbon);
        draw_frame(dc, cl, ct, cr, cb, foc ? th->accent : th->border, foc ? 2 : 1);
        if (foc) draw_rect(dc, cl, ct, cl + sc(g, 4), cb, th->accent);

        char l1[64], l2[64];
        snprintf(l1, sizeof(l1), "F%u  %s  [%s]", (unsigned)(i + 1u), h->base.name, band_ch[h->base.band % 3u]);
        snprintf(l2, sizeof(l2), "HP %d/%d  FOC %d/%d  S%u",
                 h->base.hp, h->base.hp_max, h->base.focus, h->base.focus_max, h->base.strain);
        if (measure_text_w(dc, g->f_mono, l2) > card_w-sc(g,16))
            snprintf(l2, sizeof(l2), "HP %d  FOC %d  S%u", h->base.hp, h->base.focus, h->base.strain);
        if (measure_text_w(dc, g->f_mono, l2) > card_w-sc(g,16))
            snprintf(l2, sizeof(l2), "HP%d F%d S%u", h->base.hp, h->base.focus, h->base.strain);
        int mid_y = ct + card_h / 2;
        draw_text_u8(dc, g->f_caps, foc ? th->accent : th->ink, cl + sc(g, 10), ct + sc(g, 2), cr - sc(g, 6), mid_y,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, l1);
        draw_text_u8(dc, g->f_mono, th->muted, cl + sc(g, 10), mid_y, cr - sc(g, 6), cb - sc(g, 2),
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, l2);
        add_hit(app, cl, ct, cr, cb, DS_HIT_HERO, i, 0u);
    }

    char cur_l1[64], cur_l2[64];
    snprintf(cur_l1, sizeof(cur_l1), "COIN %d   SALT %d", w->vm.currency[0], w->vm.currency[1]);
    snprintf(cur_l2, sizeof(cur_l2), "TICK %llu   FUEL %d", (unsigned long long)w->vm.world_ticks, w->vm.vessel.fuel);
    int cur_mid = strip_top + strip_pad + card_h / 2;
    draw_text_u8(dc, g->f_caps, th->ink, W - pad - cur_w, strip_top + strip_pad, W - pad, cur_mid,
                 DT_RIGHT | DT_VCENTER | DT_SINGLELINE, cur_l1);
    draw_text_u8(dc, g->f_mono, th->muted, W - pad - cur_w, cur_mid, W - pad, strip_bot - strip_pad,
                 DT_RIGHT | DT_VCENTER | DT_SINGLELINE, cur_l2);

    /* Main Split Body & Footer Geometry */
    int body_top = strip_bot + sc(g, compact ? 3 : 6);
    int footer_h = sc(g, compact ? 34 : 42);
    int choice_h = app->lock_ui.active ? 0 : sc(g, compact ? 116 : H > sc(g,900) ? 156 : 136);
    int footer_y = H - frame_m - choice_h - footer_h;
    draw_line(dc, split_x, body_top, split_x, footer_y - sc(g, 4), th->border, 1);

    /* =====================================================================
     * LEFT PANE
     * ===================================================================== */
    int lx = pad, lr = split_x - pad;

    int bc_h = sc(g, 20);
    int bx = lx;
    for (uint8_t s = 0u; s < 7u; ++s) {
        int sw = measure_text_w(dc, g->f_caps, w->lex_seg[s]) + sc(g, 6);
        int reserve = (6-s)*sc(g,12);
        for (int k=s+1; k<7; ++k) {
            int full = measure_text_w(dc,g->f_caps,w->lex_seg[k])+sc(g,6);
            reserve += full < sc(g,48) ? full : sc(g,48);
        }
        if (bx+sw+reserve > lr) sw = lr-bx-reserve;
        COLORREF bc = (s == app->zoom_tier) ? th->accent : th->muted;
        draw_text_u8(dc, g->f_caps, bc, bx, body_top, bx + sw, body_top + bc_h,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, w->lex_seg[s]);
        add_hit(app, bx, body_top, bx + sw, body_top + bc_h, DS_HIT_BREADCRUMB, s, 0u);
        bx += sw;
        if (s < 6u) {
            int sep_w = sc(g, 12);
            draw_text_u8(dc, g->f_caps, th->border, bx, body_top, bx + sep_w, body_top + bc_h,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE, ":");
            bx += sep_w;
        }
    }

    static const char *face_name[4] = { "NORTH", "EAST", "SOUTH", "WEST" };
    int title_y = body_top + bc_h + sc(g, 2);
    int title_h = sc(g, 34);
    char pos_buf[64];
    snprintf(pos_buf, sizeof(pos_buf), "S%u · %d,%d · %s",
             w->cur_space ? (unsigned)w->cur_space->space_id : 0u,
             app->pos_x, app->pos_y, face_name[app->facing & 3u]);
    int pos_w = measure_text_w(dc, g->f_caps, pos_buf) + sc(g, 14);
    draw_text_u8(dc, g->f_title, th->ink, lx, title_y, lr - pos_w, title_y + title_h,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, w->space_name);
    draw_text_u8(dc, g->f_caps, th->muted, lr - pos_w, title_y, lr, title_y + title_h,
                 DT_RIGHT | DT_VCENTER | DT_SINGLELINE, pos_buf);

    int ch_y = title_y + title_h + sc(g, 2);
    int ch_h = H < sc(g,550) ? 0 : sc(g, 20);
    char ch_buf[144];
    snprintf(ch_buf, sizeof(ch_buf), "WTR %u%% · LGT %u%% · PWR %u%% · AIR %u%% · T%u · %s · TECH:%s",
             w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_LIGHT],
             w->vm.space_ch[DS_SPCH_POWER], w->vm.space_ch[DS_SPCH_AIR],
             w->cur_space ? w->cur_space->tech_tier : 0u,
             w->cur_site ? g_mode_lbl[w->cur_site->traversal_mode % 5u] : "Delve",
             (w->vm.channel_rule[DS_CH_TECH] == 0u) ? "OK" : "DRAG");
    draw_text_u8(dc, g->f_caps, (w->vm.space_ch[DS_SPCH_WATER] >= 50u) ? th->water : th->muted,
                 lx, ch_y, lr, ch_y + ch_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, ch_buf);

    int tab_y = ch_y + ch_h + sc(g, compact ? 1 : 5);
    int tab_h = sc(g, 30);
    draw_line(dc, lx, tab_y + tab_h, lr, tab_y + tab_h, th->border, 1);
    int tx = lx;
    int ltw = (lr - lx - sc(g, 12)) / 4;
    if (ltw > sc(g, 114)) ltw = sc(g, 114);
    for (uint8_t i = 0u; i < 4u; ++i) {
        bool act = (app->left_tab == i);
        if (act) {
            draw_rect(dc, tx, tab_y, tx + ltw, tab_y + tab_h, th->tab_act);
            draw_rect(dc, tx, tab_y + tab_h - sc(g, 3), tx + ltw, tab_y + tab_h + 1, th->accent);
        }
        draw_text_u8(dc, g->f_caps, act ? th->ink : th->muted, tx, tab_y, tx + ltw, tab_y + tab_h - sc(g, 2),
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_left_tabs[i]);
        add_hit(app, tx, tab_y, tx + ltw, tab_y + tab_h, DS_HIT_LEFT_TAB, i, 0u);
        tx += ltw + sc(g, 4);
    }

    int lbody_y = tab_y + tab_h + sc(g, compact ? 4 : 8);
    int dock_y = footer_y - sc(g, 6);
    if (app->lock_ui.active) {
        dock_y -= sc(g, 220);
        if (dock_y < lbody_y) dock_y = lbody_y;
    }

    if (dock_y-lbody_y < sc(g,100) && app->lock_ui.active) {
        /* Keep the lock controls clear of the scene at large text sizes. */
    } else if (app->left_tab == DS_LTAB_SCENE) {
        int y = lbody_y;
        char sdesc[320];
        snprintf(sdesc, sizeof(sdesc),
                 "%s sits in %s (%s, Danger %u, Tech Tier %u). %s %s",
                 w->space_name, w->lex_seg[5],
                 w->cur_society ? ds_bin_str(&w->planet.bin, w->cur_society->name, NULL) : "Unclaimed",
                 w->cur_site ? w->cur_site->danger_tier : 1u,
                 w->cur_space ? w->cur_space->tech_tier : 0u,
                 (w->vm.space_ch[DS_SPCH_WATER] >= 40u) ? "Standing water pools across the floor." : "The footing is dry.",
                 w->cur_mech ? "A heavy coupled mechanism stands fixed to the bulkhead." : "");
        int dh = draw_text_u8(dc, g->f_body, th->ink, lx, y, lr, dock_y - sc(g, 20), DT_WORDBREAK, sdesc);
        y += dh + sc(g, 12);

        if (w->clue_prose[0] && y + sc(g, 60) < dock_y) {
            int ch_box = sc(g, 58);
            draw_rect(dc, lx, y, lr, y + ch_box, th->callout);
            draw_rect(dc, lx, y, lx + sc(g, 4), y + ch_box, th->accent);
            draw_text_u8(dc, g->f_body_bold, th->ink, lx + sc(g, 14), y + sc(g, 6), lr - sc(g, 10), y + ch_box - sc(g, 4),
                         DT_WORDBREAK, w->clue_prose);
            y += ch_box + sc(g, 12);
        }
        if (w->cur_lock && !w->clue_prose[0] && y + sc(g, 26) < dock_y) {
            draw_text_u8(dc, g->f_caps, th->accent, lx, y, lr, y + sc(g, 22),
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                         "SITE MYSTERY ACTIVE — EXPLORE SPACES S1..S4 FOR CLUES, LOCK AT FINAL ROOM");
            y += sc(g, 26);
        }
        if (y + sc(g, 40) < dock_y) {
            draw_text_u8(dc, g->f_caps, th->muted, lx, y, lr, y + sc(g, 20), DT_LEFT | DT_VCENTER | DT_SINGLELINE, "LATEST");
            draw_text_u8(dc, g->f_body, th->ink, lx, y + sc(g, 22), lr, dock_y - sc(g, 8), DT_WORDBREAK, app->banner_note);
        }
    } else if (app->left_tab == DS_LTAB_VIEW) {
        draw_view(app, g, lx, lbody_y, lr, dock_y);
    } else if (app->left_tab == DS_LTAB_EXHIBIT) {
        draw_text_u8(dc, g->f_caps, th->ink, lx, lbody_y, lr, lbody_y + sc(g, 20),
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, "ACTIVE SPACE & ENCOUNTER READOUT");
        int y = lbody_y + sc(g, 26);
        int rh = sc(g, 26);
        for (uint8_t f = 5u; f < 7u; ++f) {
            const DsActor *e = &w->vm.actors[f];
            char row[128];
            snprintf(row, sizeof(row), "%-20s  Band:%s  HP %2d/%2d  Grd %2u  Sok %u",
                     e->base.name, band_ch[e->base.band % 3u], e->base.hp, e->base.hp_max, e->base.guard, e->base.soak);
            draw_rect(dc, lx, y, lr, y + rh, (f & 1u) ? th->bg : th->row_alt);
            draw_text_u8(dc, g->f_mono, th->ink, lx + sc(g, 8), y, lr - sc(g, 6), y + rh,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, row);
            y += rh + sc(g, 2);
        }
        y += sc(g, 12);
        draw_text_u8(dc, g->f_body, th->ink, lx, y, lr, dock_y - sc(g, 10), DT_WORDBREAK, app->banner_note);
    } else {
        draw_text_u8(dc, g->f_caps, th->ink, lx, lbody_y, lr, lbody_y + sc(g, 20),
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, "LIVE WAYS FROM THIS SPACE (CLICK ANY ROW TO TRAVEL)");
        int y = lbody_y + sc(g, 26);
        int hh = sc(g, 24), rh = sc(g, 26);
        draw_rect(dc, lx, y, lr, y + hh, th->ribbon);
        draw_text_u8(dc, g->f_caps, th->ink, lx + sc(g, 8), y, lr - sc(g, 6), y + hh,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE,
                     "ROUTE   /   DISTANCE OR LAUNCH COST");
        y += hh + sc(g, 2);
        for (uint32_t i = 0u; i < w->exit_count && y + rh < dock_y - sc(g, 4); ++i) {
            const DsExitView *ev = &w->exits[i];
            char row[192];
            char label[128];
            exit_label(ev, label, sizeof(label));
            snprintf(row, sizeof(row), "%-46s  %s", label, ev->coord_label);
            bool launch = (ev->to_body_id != DS_NONE_U16);
            draw_rect(dc, lx, y, lr, y + rh, (i & 1u) ? th->row_alt : th->bg);
            draw_text_u8(dc, g->f_mono, launch ? th->accent : th->ink, lx + sc(g, 8), y, lr - sc(g, 6), y + rh,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, row);
            add_hit(app, lx, y, lr, y + rh, DS_HIT_EXIT, (uint8_t)i, 0u);
            y += rh + 1;
        }
    }

    /* The lock takes the left panel until submitted or dismissed. */
    if (app->lock_ui.active && w->cur_lock) {
        int dhdr_h = sc(g, 26);
        const DsLockQueryRec *lk = w->cur_lock;
        DsLockUi *lu = &app->lock_ui;
        int y = dock_y + sc(g, 6);
        draw_rect(dc, lx, y, lr, y + dhdr_h, th->ribbon);
        draw_text_u8(dc, g->f_caps, th->accent, lx + sc(g, 8), y, lr - sc(g, 8), y + dhdr_h,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                     "1–8  Pick     Tab  Scope     Enter  Submit     Esc  Back");
        y += dhdr_h + sc(g, 8);

        int sub_w = sc(g, 112), box_h = sc(g, 32);
        const char *pick_lbl = (lu->blank_vals[0] > 0) ? ds_world_term_name(w, (uint32_t)lu->blank_vals[0]) : "[ choose term ]";
        char sent[192];
        snprintf(sent, sizeof(sent), "%s  —  %s", pick_lbl, ds_bin_str(&w->planet.bin, lk->ask_template, NULL));
        draw_rect(dc, lx + sc(g, 4), y, lr - sub_w - sc(g, 8), y + box_h, th->callout);
        draw_frame(dc, lx + sc(g, 4), y, lr - sub_w - sc(g, 8), y + box_h, th->accent, 1);
        draw_text_u8(dc, g->f_body_bold, th->ink, lx + sc(g, 12), y, lr - sub_w - sc(g, 12), y + box_h,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, sent);

        draw_rect(dc, lr - sub_w, y, lr - sc(g, 2), y + box_h, th->accent);
        draw_text_u8(dc, g->f_caps, th->bg, lr - sub_w, y, lr - sc(g, 2), y + box_h,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, "SUBMIT [ENT]");
        add_hit(app, lr - sub_w, y, lr - sc(g, 2), y + box_h, DS_HIT_LOCK_SUBMIT, 0u, 0u);

        y += box_h + sc(g, 10);
        uint32_t cands[DS_WORLD_MAX_CANDS];
        uint32_t cc = ds_world_collect_candidates(w, lk->blanks[0].kind, lu->all_ledger, cands, 8u);
        draw_text_u8(dc, g->f_caps, th->muted, lx + sc(g, 4), y, lr, y + sc(g, 18),
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE,
                     lu->all_ledger ? "CANDIDATES (PLANET LEDGER):" : "CANDIDATES (CURRENT SITE):");
        y += sc(g, 22);

        int btn_h = sc(g, 30), btn_g = sc(g, 6);
        int pw = (lr - lx - sc(g, 8) - btn_g * 3) / 4;
        for (uint32_t i = 0u; i < cc && i < 8u; ++i) {
            int col = (int)(i % 4u), row = (int)(i / 4u);
            int px = lx + sc(g, 4) + col * (pw + btn_g);
            int y0 = y + row * (btn_h + sc(g, 6));
            bool sel = (lu->blank_vals[0] == (int32_t)cands[i]);
            draw_rect(dc, px, y0, px + pw, y0 + btn_h, sel ? th->tab_act : th->row_alt);
            draw_frame(dc, px, y0, px + pw, y0 + btn_h, sel ? th->accent : th->border, 1);
            char candidate[112];
            snprintf(candidate, sizeof(candidate), "%u  %s", i + 1, ds_world_term_name(w, cands[i]));
            draw_text_u8(dc, g->f_body_bold, th->ink, px + sc(g, 4), y0, px + pw - sc(g, 4), y0 + btn_h,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, candidate);
            add_hit(app, px, y0, px + pw, y0 + btn_h, DS_HIT_LOCK_PICK, 0u, (uint16_t)cands[i]);
        }
        int sy_msg = footer_y - sc(g, 26);
        draw_text_u8(dc, g->f_caps, ds_world_lock_is_solved(w, lk->lock_id) ? th->ok : th->accent,
                     lx + sc(g, 4), sy_msg, lr, sy_msg + sc(g, 20),
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                     lu->status_msg[0] ? lu->status_msg : "Select the matching person and press Enter.");
    }

    /* =====================================================================
     * RIGHT PANE
     * ===================================================================== */
    int rx = split_x + pad, rr = W - pad;
    const DsActor *fh = &w->vm.actors[app->focused_hero];
    char rhdr[96];
    snprintf(rhdr, sizeof(rhdr), "COURSETOME  /  %s  /  %s (LVL %u)",
             g_right_pages[app->right_page], fh->base.name, fh->base.level);
    draw_text_u8(dc, g->f_caps, th->muted, rx, body_top, rr, body_top + bc_h,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, rhdr);
    draw_text_u8(dc, g->f_title, th->ink, rx, title_y, rr, title_y + title_h,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,
                 (app->right_page == DS_RPAGE_CHAR) ? "CHARACTER SHEET" :
                 (app->right_page == DS_RPAGE_MAP)  ? "SURVEY PLAN" :
                 (app->right_page == DS_RPAGE_HULL) ? "KESTREL  /  ORBITAL ROUTES" : "EXPEDITION LEDGER");

    if (app->right_page == DS_RPAGE_MAP) {
        char scale[144];
        snprintf(scale, sizeof(scale), "ZOOM  ·  %s      Click the location trail to change scale", w->lex_seg[app->zoom_tier % 7u]);
        draw_text_u8(dc,g->f_caps,th->muted,rx,ch_y,rr,ch_y+ch_h,DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS,scale);
    }
    draw_line(dc, rx, tab_y + tab_h, rr, tab_y + tab_h, th->border, 1);
    tx = rx;
    int rtab_g = sc(g, 4);
    int rtw = (rr - rx - rtab_g * 5) / 6;
    for (uint8_t i = 0u; i < 6u; ++i) {
        bool act = (app->right_page == i);
        if (act) {
            draw_rect(dc, tx, tab_y, tx + rtw, tab_y + tab_h, th->tab_act);
            draw_rect(dc, tx, tab_y + tab_h - sc(g, 3), tx + rtw, tab_y + tab_h + 1, th->accent);
        }
        draw_text_u8(dc, g->f_caps, act ? th->ink : th->muted, tx, tab_y, tx + rtw, tab_y + tab_h - sc(g, 2),
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, (narrow && i==0) ? "REC  R" : g_right_pages[i]);
        add_hit(app, tx, tab_y, tx + rtw, tab_y + tab_h, DS_HIT_RIGHT_PAGE, i, 0u);
        tx += rtw + rtab_g;
    }

    bool has_rail = (app->right_page == DS_RPAGE_RECORD || app->right_page == DS_RPAGE_CHAR);
    int rail_w = has_rail ? sc(g, 108) : 0;
    int cx = rx + (has_rail ? rail_w + sc(g, 14) : 0);
    int cy = lbody_y;

    if (has_rail) {
        draw_line(dc, rx + rail_w, lbody_y, rx + rail_w, footer_y - sc(g, 10), th->border, 1);
        const char **lbls = (app->right_page == DS_RPAGE_CHAR) ? g_rail_char : g_rail_record;
        uint8_t rcnt = (app->right_page == DS_RPAGE_CHAR) ? 5u : 4u;
        uint8_t cur_s = app->rail_sec[app->right_page] % rcnt;
        int rail_step = (footer_y-lbody_y) / rcnt;
        if (rail_step > sc(g,34)) rail_step = sc(g,34);
        int rail_rh = rail_step - sc(g,2);
        for (uint8_t s = 0u; s < rcnt; ++s) {
            int sy = lbody_y + (int)s * rail_step;
            bool act = (s == cur_s);
            if (act) {
                draw_rect(dc, rx, sy, rx + rail_w - 1, sy + rail_rh, th->tab_act);
                draw_rect(dc, rx, sy, rx + sc(g, 3), sy + rail_rh, th->accent);
            }
            draw_text_u8(dc, g->f_caps, act ? th->accent : th->muted,
                         rx + sc(g, 10), sy, rx + rail_w - sc(g, 4), sy + rail_rh,
                         DT_LEFT | DT_VCENTER | DT_SINGLELINE, lbls[s]);
            add_hit(app, rx, sy, rx + rail_w, sy + rail_rh, DS_HIT_RAIL_SEC, s, 0u);
        }
    }

    if (app->right_page == DS_RPAGE_MAP) {
        draw_live_map(app, g, cx, cy, rr, footer_y - sc(g, 6));
    } else if (app->right_page == DS_RPAGE_CHAR) {
        uint8_t sec = app->rail_sec[DS_RPAGE_CHAR] % 5u;
        int foot_h = sc(g, 52);
        int foot_top = footer_y - foot_h - sc(g, 10);
        int hdr_h = sc(g, 20), rh = sc(g, 26);

        if (sec == 0u) {
            draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "ATTRIBUTES");
            int y = cy + hdr_h + sc(g, 8);
            int first = y;
            for (uint32_t k = 0u; k < w->core.attr_count; ++k) {
                if (!visible_row(app,(int)k,first,foot_top,rh+sc(g,2))) continue;
                char row[96];
                snprintf(row, sizeof(row), "%-12s (%s)   %2u",
                         ds_bin_str(&w->core.bin, w->core.attrs[k].name, NULL),
                         ds_bin_str(&w->core.bin, w->core.attrs[k].abbrev, NULL), fh->base.attrs[k]);
                draw_rect(dc, cx, y, rr, y + rh, (k & 1u) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_mono, th->ink, cx + sc(g, 8), y, rr - sc(g, 6), y + rh,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, row);
                y += rh + sc(g, 2);
            }
        } else if (sec == 1u) {
            draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "TWELVE ENGINE SKILLS");
            int y = cy + hdr_h + sc(g, 6);
            int srh = sc(g, 23);
            int first = y;
            for (uint32_t k = 0u; k < w->core.skill_count; ++k) {
                if (!visible_row(app,(int)k,first,foot_top,srh+1)) continue;
                const DsSkillDef *sd = &w->core.skills[k];
                char row[96];
                snprintf(row, sizeof(row), "%-14s %-3s  Rank %u  +%2d",
                         ds_bin_str(&w->core.bin, sd->name, NULL),
                         ds_bin_str(&w->core.bin, w->core.attrs[sd->default_attr].abbrev, NULL),
                         fh->base.skills[k], (int)fh->base.attrs[sd->default_attr] + (int)fh->base.skills[k]);
                draw_rect(dc, cx, y, rr, y + srh, (k & 1u) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_mono, th->ink, cx + sc(g, 8), y, rr - sc(g, 6), y + srh,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, row);
                y += srh + 1;
            }
        } else if (sec == 2u) {
            if (rr-cx > sc(g,365))
                draw_text_u8(dc, g->f_caps, th->ink, cx, cy, cx + sc(g, 110), cy + hdr_h,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, "TECHNIQUES");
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
            int first = y, matched = 0;
            for (uint32_t i = 0u; i < w->core.tech_count; ++i) {
                if ((fh->base.tech_bits[i / 32u] & (1u << (i % 32u))) == 0u) continue;
                const DsTechniqueDef *td = &w->core.techs[i];
                if (flt == 1u && td->ap_cost == 0u) continue;
                if (flt == 2u && (td->trigger == DS_TRG_ON_ALLY_HIT || td->trigger == DS_TRG_ON_ATTACKED)) continue;
                if (flt == 3u && td->trigger != DS_TRG_ON_ALLY_HIT && td->trigger != DS_TRG_ON_ATTACKED) continue;
                if (!visible_row(app,matched++,first,foot_top,rh+1)) continue;
                char row[144];
                snprintf(row, sizeof(row), "%-18s %uAP %uF  %s",
                         ds_bin_str(&w->core.bin, td->name, NULL), td->ap_cost, td->focus_cost,
                         ds_bin_str(&w->core.bin, td->summary, NULL));
                draw_rect(dc, cx, y, rr, y + rh, (shown & 1) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_mono, th->ink, cx + sc(g, 6), y, rr - sc(g, 4), y + rh,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, row);
                y += rh + 1; ++shown;
            }
        } else if (sec == 3u) {
            draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "EQUIPPED GEAR");
            int y = cy + hdr_h + sc(g, 8);
            int shown = 0, first = y, matched = 0;
            for (int s = 0; s < 5; ++s) {
                uint16_t id = fh->base.equip_item[s];
                if (id == DS_NONE_U16 || id >= w->core.item_count) continue;
                if (!visible_row(app,matched++,first,foot_top,rh+sc(g,2))) continue;
                const DsItemDef *it = &w->core.items[id];
                char row[96];
                snprintf(row, sizeof(row), "%-22s  Tier %u  Load %u",
                         ds_bin_str(&w->core.bin, it->name, NULL), it->tech_tier, it->load_slots);
                draw_rect(dc, cx, y, rr, y + rh, (shown++ & 1) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_mono, th->ink, cx + sc(g, 6), y, rr - sc(g, 4), y + rh,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, row);
                y += rh + sc(g, 2);
            }
        } else {
            draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "FORMATION");
            int y = cy + hdr_h + sc(g, 8);
            int first = y;
            for (uint8_t i = 0u; i < 5u; ++i) {
                if (!visible_row(app,i,first,foot_top,rh+sc(g,2))) continue;
                char row[96];
                snprintf(row, sizeof(row), "F%u %-12s Band:%s  Guard %2u  Soak %u",
                         (unsigned)(i + 1u), w->vm.actors[i].base.name, band_ch[w->vm.actors[i].base.band % 3u],
                         w->vm.actors[i].base.guard, w->vm.actors[i].base.soak);
                draw_rect(dc, cx, y, rr, y + rh, (i & 1u) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_mono, th->ink, cx + sc(g, 6), y, rr - sc(g, 4), y + rh,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, row);
                y += rh + sc(g, 2);
            }
        }

        draw_line(dc, cx, foot_top, rr, foot_top, th->border, 1);
        draw_rect(dc, cx, foot_top + sc(g, 4), rr, footer_y - sc(g, 8), th->ribbon);
        char f1[128];
        snprintf(f1, sizeof(f1), "%s · LVL %u · HP %d/%d · FOC %d/%d · GRD %u · SOK %u · FAM T%u",
                 fh->base.name, fh->base.level, fh->base.hp, fh->base.hp_max,
                 fh->base.focus, fh->base.focus_max, fh->base.guard, fh->base.soak, fh->base.tech_fam_tier);
        draw_text_u8(dc, g->f_caps, th->ink, cx + sc(g, 10), foot_top + sc(g, 4), rr - sc(g, 8), footer_y - sc(g, 8),
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, f1);
    } else if (app->right_page == DS_RPAGE_RECORD) {
        uint8_t sec = app->rail_sec[DS_RPAGE_RECORD] % 4u;
        int hdr_h = sc(g, 20), rh = sc(g, 25);
        if (sec == 0u) {
            if (rr-cx > sc(g,365))
                draw_text_u8(dc, g->f_caps, th->ink, cx, cy, cx + sc(g, 110), cy + hdr_h,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE, "LEDGER TERMS");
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
            int first = y, matched = 0;
            for (uint32_t i = 0u; i < w->dterm_count; ++i) {
                if (w->dterms[i].origin_body != w->planet.body_id || w->dterms[i].term_kind != kind_map[flt]) continue;
                if (!visible_row(app,matched++,first,footer_y-sc(g,8),rh+1)) continue;
                char row[112];
                snprintf(row, sizeof(row), "%-22s  Found: Site %u",
                         ds_world_term_name(w, w->dterms[i].term_id), w->dterms[i].first_seen.site_id);
                draw_rect(dc, cx, y, rr, y + rh, (shown & 1) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_mono, th->ink, cx + sc(g, 6), y, rr - sc(g, 4), y + rh,
                             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, row);
                y += rh + 1; ++shown;
            }
            if (shown == 0) draw_text_u8(dc, g->f_body, th->muted, cx, cy + hdr_h + sc(g, 12), rr, cy + sc(g, 90),
                                         DT_WORDBREAK, "No terms of this kind logged yet. Press 2 in a mystery site to survey clues.");
        } else if (sec == 1u) {
            draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "SCOPED LAW-BOOK");
            int y = cy + hdr_h + sc(g, 8);
            int lrh = sc(g, 62);
            int first = y;
            for (uint32_t i = 0u; i < w->planet.law_count; ++i) {
                if (!visible_row(app,(int)i,first,footer_y-sc(g,8),lrh+sc(g,4))) continue;
                const DsLawRec *lw = &w->planet.laws[i];
                bool known = false;
                for (uint32_t k = 0u; k < w->vm.law_count; ++k) {
                    if (w->vm.laws[k].law_id == lw->law_id) { known = true; break; }
                }
                char row[192];
                snprintf(row, sizeof(row), "[%s] %s — %s",
                         known ? "LEARNED" : "UNSEEN",
                         ds_bin_str(&w->planet.bin, lw->name, NULL),
                         ds_bin_str(&w->planet.bin, lw->prose, NULL));
                draw_rect(dc, cx, y, rr, y + lrh, (i & 1u) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_body, known ? th->ink : th->muted,
                             cx + sc(g, 8), y + sc(g, 4), rr - sc(g, 8), y + lrh - sc(g, 4), DT_WORDBREAK, row);
                y += lrh + sc(g, 4);
            }
        } else if (sec == 2u) {
            draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "LOCAL SOCIETY VECTOR");
            if (w->cur_society) {
                const DsSocietyRec *s = w->cur_society;
                char sbuf[256];
                snprintf(sbuf, sizeof(sbuf),
                         "Polity: %s (%s, Tech Tier %u)\nPopulation: %u\n\n"
                         "Order / Autonomy:    %+d\nSecrecy / Openness:  %+d\n"
                         "Tradition / Innov:   %+d\nMercantile / Honour: %+d",
                         ds_bin_str(&w->planet.bin, s->name, NULL), g_polity_lbl[s->polity_kind % 7u],
                         s->tech_tier, s->population,
                         (int)s->val_order, (int)s->val_secrecy, (int)s->val_tradition, (int)s->val_mercantile);
                draw_text_u8(dc, g->f_mono, th->ink, cx, cy + hdr_h + sc(g, 10), rr, footer_y - sc(g, 16), DT_WORDBREAK, sbuf);
            }
        } else {
            draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE, "VM LOG");
            int y = cy + hdr_h + sc(g, 8);
            int lrh = sc(g, 22);
            uint32_t st = (w->vm.log_count > 16u) ? (w->vm.log_count - 16u) : 0u;
            int first = y;
            for (uint32_t i = st; i < w->vm.log_count; ++i) {
                if (!visible_row(app,(int)(i-st),first,footer_y-sc(g,8),lrh)) continue;
                char row[96];
                snprintf(row, sizeof(row), "#%02u op=0x%02X tmpl=%u a0=%d a1=%d",
                         i, w->vm.logs[i].op_source, w->vm.logs[i].template_id, w->vm.logs[i].arg0, w->vm.logs[i].arg1);
                draw_rect(dc,cx,y,rr,y+lrh, (i & 1u) ? th->row_alt : th->bg);
                draw_text_u8(dc, g->f_mono, th->ink, cx+sc(g,8), y, rr, y + lrh, DT_LEFT | DT_VCENTER | DT_SINGLELINE, row);
                y += lrh;
            }
        }
    } else if (app->right_page == DS_RPAGE_HULL) {
        int y = cy, rh = sc(g, compact ? 28 : 34);
        const DsVesselState *v = &w->vm.vessel;
        char line[192];
        snprintf(line, sizeof(line), "HULL %d/%d  FUEL %d/%d  SUPPLY %d/%d  COIN %d",
                 v->hull, v->hull_max, v->fuel, v->fuel_max, v->supply, v->supply_max, w->vm.currency[0]);
        draw_text_u8(dc, g->f_mono, th->ink, cx, y, rr, y + rh, DT_SINGLELINE | DT_VCENTER, line);
        y += rh;
        bool port = ds_world_at_port(w);
        draw_rect(dc, cx, y, rr, y + rh, port ? th->tab_act : th->ribbon);
        if (port) snprintf(line, sizeof(line), "REFUEL  [F]     Up to 20 units   /   1 coin each   /   1 tick");
        else snprintf(line, sizeof(line), "Refuel at Site %u, L0, S0", w->sys.bodies[w->planet.body_id].primary_hub_site);
        draw_text_u8(dc, g->f_caps, port ? th->accent : th->muted, cx + sc(g, 10), y, rr, y + rh,
                     DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, line);
        if (port) add_hit(app, cx, y, rr, y + rh, DS_HIT_REFUEL, 0, 0);
        y += rh + sc(g, 10);
        if (w->planet.body_id == 0 && !port && !app->lock_ui.active) {
            uint32_t cost = ds_world_port_ticks(w);
            char place[64];
            ds_world_site_label(w, w->sys.bodies[0].primary_hub_site, place, sizeof(place));
            snprintf(line, sizeof(line), "%s spaceport", place);
            draw_text_u8(dc, g->f_h2, th->ink, cx, y, rr, y+rh, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, line);
            y += rh;
            if (cost != UINT32_MAX) {
                snprintf(line, sizeof(line), "%u ticks  ·  No fuel required", cost);
                choice(app, g, cx, y, rr, y+rh*2, DS_HIT_PORT, 0, "Travel to spaceport", line);
            } else {
                draw_text_u8(dc, g->f_body, th->accent, cx, y, rr, y+rh, DT_SINGLELINE, "No open route to port.");
            }
        }
        int shown = 0;
        for (uint32_t i = 0; i < w->exit_count && y + rh < footer_y; ++i) {
            const DsExitView *ev = &w->exits[i];
            if (ev->to_body_id == DS_NONE_U16) continue;
            exit_label(ev, line, sizeof(line));
            draw_rect(dc,cx,y,rr,y+rh, (shown++ & 1) ? th->row_alt : th->bg);
            draw_line(dc, cx, y, rr, y, th->border, 1);
            draw_text_u8(dc, g->f_mono, v->fuel >= ev->fuel_cost ? th->ok : th->accent,
                         cx, y, rr, y + rh, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, line);
            add_hit(app, cx, y, rr, y + rh, DS_HIT_EXIT, (uint8_t)i, 0);
            y += rh;
        }
    } else if (app->right_page == DS_RPAGE_MODULES) {
        int hdr_h = sc(g, 20);
        draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE, w->embedded ? "EMBEDDED WORLD" : "WORLD FILES");
        char mbuf[512];
        snprintf(mbuf, sizeof(mbuf),
                 "core.bin        %8llu B   XXH64 0x%016llX\n"
                 "system-%03u.bin  %8llu B   XXH64 0x%016llX  (%u bodies)\n"
                 "%-15s %8llu B   XXH64 0x%016llX  (%u sites, %u locks)\n"
                 "Journey   %s  (DSPC=%u, DLAW=%u, DTRM=%u)\n\n"
                 "Display: %d%% DPI (%d%% user zoom)   Theme: %s (F9)",
                 (unsigned long long)w->core.bin.header->total_bytes, (unsigned long long)w->core.bin.header->content_hash,
                 (unsigned)w->system_id, (unsigned long long)w->sys.bin.header->total_bytes,
                 (unsigned long long)w->sys.bin.header->content_hash, w->sys.body_count,
                 w->planet.filename, (unsigned long long)w->planet.bin.header->total_bytes,
                 (unsigned long long)w->planet.bin.header->content_hash, w->planet.site_count, w->planet.lock_count,
                 w->has_delta_file ? "SAVED" : "UNSAVED", w->dspace_count, w->vm.law_count, w->dterm_count,
                 MulDiv(g->base_dpi, 100, 96), g->zoom_pct, g->dark_mode ? "Dark" : "Parchment");
        draw_text_u8(dc, g->f_mono, th->ok, cx, cy + hdr_h + sc(g, 10), rr, footer_y - sc(g, 16), DT_WORDBREAK, mbuf);
    } else {
        int hdr_h = sc(g, 20);
        draw_text_u8(dc, g->f_caps, th->ink, cx, cy, rr, cy + hdr_h, DT_LEFT | DT_VCENTER | DT_SINGLELINE,
                     "PLANET GAZETTEER");
        char gbuf[512];
        snprintf(gbuf, sizeof(gbuf),
                 "Body: %s (%s)\nDomains: %u   Zones: %u   Regions: %u\nSites: %u   Materialized Levels: %u   Spaces: %u\n"
                 "Societies: %u   Mechanisms: %u   Verified Locks: %u\n\n"
                 "Vessel Kestrel: Hull %d/%d   Fuel %d/%d   Supply %d/%d",
                 w->lex_seg[1], w->planet.filename,
                 w->planet.domain_count, w->planet.zone_count, w->planet.region_count,
                 w->planet.site_count, w->planet.level_count, w->planet.space_count,
                 w->planet.society_count, w->planet.mech_count, w->planet.lock_count,
                 w->vm.vessel.hull, w->vm.vessel.hull_max, w->vm.vessel.fuel, w->vm.vessel.fuel_max,
                 w->vm.vessel.supply, w->vm.vessel.supply_max);
        draw_text_u8(dc, g->f_mono, th->ink, cx, cy + hdr_h + sc(g, 10), rr, footer_y - sc(g, 16), DT_WORDBREAK, gbuf);
    }

    if (app->scroll_max > 0) {
        char hint[80];
        snprintf(hint, sizeof(hint), "Wheel or PgUp / PgDn    ·    %d / %d", app->scroll+1, app->scroll_max+1);
        draw_text_u8(dc, g->f_caps, th->accent, rx, ch_y, rr, ch_y+ch_h,
                     DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS,hint);
    }

    /* Feedback and actions */
    draw_line(dc, frame_m + 1, footer_y, W - frame_m - 1, footer_y, th->border, 1);
    int fy0 = footer_y + 2, fy1 = footer_y + footer_h - 2;
    int save_w = measure_text_w(dc, g->f_caps, "SAVE") + sc(g, 16);
    int drop_w = measure_text_w(dc, g->f_caps, "RANDOM DROP") + sc(g, 16);
    int btn_r = W - pad;

    draw_text_u8(dc, g->f_caps, th->ok, btn_r - save_w, fy0, btn_r, fy1,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE, "SAVE");
    add_hit(app, btn_r - save_w, fy0, btn_r, fy1, DS_HIT_SAVE_BTN, 0u, 0u);
    btn_r -= save_w + sc(g, 8);

    draw_text_u8(dc, g->f_caps, th->accent, btn_r - drop_w, fy0, btn_r, fy1,
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE, "RANDOM DROP");
    add_hit(app, btn_r - drop_w, fy0, btn_r, fy1, DS_HIT_RANDOM_BTN, 0u, 0u);
    btn_r -= drop_w + sc(g, 12);
    if (w->planet.body_id == 0 && !ds_world_at_port(w) && !app->lock_ui.active) {
        const char *label = "SPACEPORT  [H]";
        int width = measure_text_w(dc, g->f_caps, label) + sc(g, 18);
        draw_text_u8(dc, g->f_caps, choice_color(g, DS_HIT_PORT), btn_r-width, fy0, btn_r, fy1,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, label);
        add_hit(app, btn_r-width, fy0, btn_r, fy1, DS_HIT_RIGHT_PAGE, DS_RPAGE_HULL, 0);
        btn_r -= width + sc(g, 8);
    }

    draw_rect(dc, pad, fy0 + sc(g,4), pad + sc(g,4), fy1 - sc(g,4), th->accent);
    draw_text_u8(dc, g->f_body_bold, th->ink, pad + sc(g,12), fy0, btn_r, fy1,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS, app->banner_note);
    if (!app->lock_ui.active) {
        int split = w->exit_count >= 5 ? W*41/100 : split_x - sc(g,7);
        draw_choices(app,g,pad,fy1+sc(g,2),W-pad,H-frame_m-sc(g,8),split);
    }
}

/* =========================================================================
 * Win32 Window Loop & Input Router
 * ========================================================================= */

typedef struct {
    DsHudApp        app;
    DsGfx           gfx;
    bool            fullscreen;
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
    if (app->walk.active) return;
    app->focus_kind = DS_HIT_NONE;
    const DsHitRect *h = hit_at(app,x,y);
    if (h) {
        app->hover_kind = DS_HIT_NONE;
        app->scroll = 0;
        switch (h->kind) {
            case DS_HIT_HERO:       app->focused_hero = h->param0; break;
            case DS_HIT_BREADCRUMB: app->zoom_tier = h->param0; app->right_page = DS_RPAGE_MAP; break;
            case DS_HIT_LEFT_TAB:   app->left_tab = h->param0; break;
            case DS_HIT_RIGHT_PAGE: app->right_page = h->param0; break;
            case DS_HIT_RAIL_SEC:   app->rail_sec[app->right_page] = h->param0; break;
            case DS_HIT_SUB_FILTER: app->sub_filter[app->right_page][app->rail_sec[app->right_page] % 6u] = h->param0; break;
            case DS_HIT_ACTION:     run_space_action(app, h->param0); break;
            case DS_HIT_EXIT:       travel(app, h->param0); break;
            case DS_HIT_REFUEL:     refuel(app); break;
            case DS_HIT_PORT:       travel_to_port(app); break;
            case DS_HIT_EXPAND:     toggle_view(app); break;
            case DS_HIT_BEARING:    app->facing = h->param0; app->left_tab = DS_LTAB_VIEW; break;
            case DS_HIT_LOCK_PICK:  app->lock_ui.blank_vals[h->param0] = (int32_t)h->param1; break;
            case DS_HIT_LOCK_SUBMIT:ds_world_submit_lock(&app->world, app->lock_ui.blank_vals, 1u, app->lock_ui.status_msg, sizeof(app->lock_ui.status_msg)); break;
            case DS_HIT_SAVE_BTN: {
                int rc = ds_world_save_delta(&app->world, app->focused_hero, app->pos_x, app->pos_y, app->facing);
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
                reset_lock_ui(app);
                ds_world_random_drop(&app->world, app->banner_note, sizeof(app->banner_note));
                break;
            default: break;
        }
        return;
    }
}

/* Traverse logical choices once, even when an exit also has a map cell and a marker. */
static void select_choice(DsHudApp *app, int direction) {
    const DsWorld *w = &app->world;
    int actions = app->expanded ? 0 : 4;
    bool fuel = !app->expanded && ds_world_at_port(w);
    bool port = !app->expanded && !fuel && w->planet.body_id == 0 && app->right_page == DS_RPAGE_HULL &&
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
}

static bool choice_key(DsHudApp *app, WPARAM key, bool shift, bool repeat) {
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) key = key - VK_NUMPAD0 + '0';
    bool digit = key >= '0' && key <= '9';
    int arrow = key == VK_LEFT || key == VK_UP ? -1 : key == VK_RIGHT || key == VK_DOWN ? 1 : 0;
    if (app->lock_ui.active) {
        DsLockUi *lu = &app->lock_ui;
        const DsWorld *w = &app->world;
        if (repeat && !arrow) return true;
        if (key == VK_ESCAPE) lu->active = false;
        else if (key == VK_TAB) {
            lu->all_ledger = !lu->all_ledger;
            lu->blank_vals[0] = -1;
            lu->status_msg[0] = 0;
        } else if (key == VK_RETURN)
            ds_world_submit_lock(&app->world, lu->blank_vals, 1u, lu->status_msg, sizeof(lu->status_msg));
        else if ((digit || arrow) && w->cur_lock) {
            uint32_t ids[8];
            int count = (int)ds_world_collect_candidates(w, w->cur_lock->blanks[0].kind, lu->all_ledger, ids, 8);
            int index = (int)key - '1';
            if (arrow && count) {
                index = arrow > 0 ? 0 : count - 1;
                for (int i = 0; i < count; ++i)
                    if ((int32_t)ids[i] == lu->blank_vals[0]) index = (i + arrow + count) % count;
            }
            if (index >= 0 && index < count) {
                lu->blank_vals[0] = (int32_t)ids[index];
                lu->status_msg[0] = 0;
            }
        }
        return true;
    }
    if (key == VK_TAB || (arrow && app->focus_kind)) {
        select_choice(app, arrow ? arrow : shift ? -1 : 1);
        return true;
    }
    if (repeat && (digit || key == VK_RETURN)) return true;
    uint8_t kind = app->focus_kind, id = app->focus_param;
    app->focus_kind = DS_HIT_NONE;
    if (key == VK_ESCAPE && kind) return true;
    if (key == VK_RETURN) {
        if (!kind) select_choice(app, 1);
        else if (kind == DS_HIT_ACTION) run_space_action(app, id);
        else if (kind == DS_HIT_EXIT) travel(app, id);
        else if (kind == DS_HIT_REFUEL) refuel(app);
        else if (kind == DS_HIT_PORT) travel_to_port(app);
        return true;
    }
    if (!digit) return false;
    uint8_t idx = key == '0' ? 9 : (uint8_t)(key - '1');
    if (idx < 4) app->expanded = false;
    run_space_action(app, idx);
    return true;
}

static void start_walk_timer(HWND hwnd, DsHudApp *app) {
    if (app->walk.active && !SetTimer(hwnd, WALK_TIMER, 16, NULL))
        advance_walk(app, UINT64_MAX);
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
        case WM_TIMER:
            if (st && wp == WALK_TIMER && st->app.walk.active) {
                advance_walk(&st->app, GetTickCount64());
                RECT area = walk_area(&st->app);
                if (!st->app.walk.active) KillTimer(hwnd, WALK_TIMER);
                InvalidateRect(hwnd, st->app.walk.active && !IsRectEmpty(&area) ? &area : NULL, FALSE);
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
                                       hit->kind==DS_HIT_REFUEL || hit->kind==DS_HIT_PORT) ? hit->kind : DS_HIT_NONE;
                uint8_t id = kind ? hit->param0 : 0;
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
                start_walk_timer(hwnd, &st->app);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        case WM_KEYDOWN: {
            if (!st) return 0;
            DsHudApp *app = &st->app;
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (wp == VK_SHIFT || wp == VK_CONTROL) return 0;
            if (app->walk.active) {
                if (wp != VK_ESCAPE && !(ctrl && wp == 'S')) return 0;
                advance_walk(app, UINT64_MAX);
                KillTimer(hwnd, WALK_TIMER);
                InvalidateRect(hwnd, NULL, FALSE);
                if (wp == VK_ESCAPE) return 0;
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
            if (wp == VK_F9)  {
                st->gfx.dark_mode = !st->gfx.dark_mode;
                st->gfx.th = st->gfx.dark_mode ? &g_theme_dark : &g_theme_parchment;
                InvalidateRect(hwnd, NULL, FALSE);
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
            if (wp >= VK_F1 && wp <= VK_F5) { app->focused_hero = (uint8_t)(wp - VK_F1); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && wp == 'S') {
                int rc = ds_world_save_delta(&app->world, app->focused_hero, app->pos_x, app->pos_y, app->facing);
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
                reset_lock_ui(app);
                ds_world_random_drop(&app->world, app->banner_note, sizeof(app->banner_note));
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl) return 0;
            if (choice_key(app, wp, (GetKeyState(VK_SHIFT) & 0x8000) != 0, (lp & (1L << 30)) != 0)) {
                start_walk_timer(hwnd, app);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (app->expanded && wp >= 'A' && wp <= 'Z' && wp != 'P') app->expanded = false;
            switch (wp) {
                case VK_SPACE: if (!(lp & (1L << 30))) toggle_view(app); break;
                case VK_ESCAPE: app->expanded = false; break;
                case 'S': app->left_tab = DS_LTAB_SCENE; break;
                case 'V': app->left_tab = DS_LTAB_VIEW; break;
                case 'E': app->left_tab = DS_LTAB_EXHIBIT; break;
                case 'W': app->left_tab = DS_LTAB_WAYS; break;
                case 'R': app->right_page = DS_RPAGE_RECORD; break;
                case 'C': app->right_page = DS_RPAGE_CHAR; break;
                case 'M': app->right_page = DS_RPAGE_MAP; break;
                case 'G': app->right_page = DS_RPAGE_GAZETTEER; break;
                case 'H': app->right_page = DS_RPAGE_HULL; break;
                case 'P': if (!(lp & (1L << 30))) travel_to_port(app); break;
                case 'F': if (!(lp & (1L << 30))) refuel(app); break;
                case 'O': app->right_page = DS_RPAGE_MODULES; break;
                case VK_OEM_4: {
                    uint8_t rcnt = (app->right_page == DS_RPAGE_CHAR) ? 5u : 4u;
                    app->rail_sec[app->right_page] = (uint8_t)(((app->rail_sec[app->right_page] % rcnt) + rcnt - 1u) % rcnt);
                    break;
                }
                case VK_OEM_6: {
                    uint8_t rcnt = (app->right_page == DS_RPAGE_CHAR) ? 5u : 4u;
                    app->rail_sec[app->right_page] = (uint8_t)(((app->rail_sec[app->right_page] % rcnt) + 1u) % rcnt);
                    break;
                }
                case VK_OEM_COMMA: {
                    uint8_t rs = app->rail_sec[app->right_page] % 6u;
                    app->sub_filter[app->right_page][rs] = (uint8_t)((app->sub_filter[app->right_page][rs] + 3u) % 4u); break;
                }
                case VK_OEM_PERIOD: {
                    uint8_t rs = app->rail_sec[app->right_page] % 6u;
                    app->sub_filter[app->right_page][rs] = (uint8_t)((app->sub_filter[app->right_page][rs] + 1u) % 4u); break;
                }
                case VK_UP:    if (app->pos_y > -2) app->pos_y--; app->left_tab = DS_LTAB_VIEW; break;
                case VK_DOWN:  if (app->pos_y <  4) app->pos_y++; app->left_tab = DS_LTAB_VIEW; break;
                case VK_LEFT:  app->facing = (uint8_t)((app->facing + 3u) & 3u); app->left_tab = DS_LTAB_VIEW; break;
                case VK_RIGHT: app->facing = (uint8_t)((app->facing + 1u) & 3u); app->left_tab = DS_LTAB_VIEW; break;
                default: break;
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }
        case WM_DESTROY:
            if (st) { gfx_free_fonts(&st->gfx); ds_world_close(&st->app.world); }
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

int ds_hud_run(const char *sys_dir, uint16_t system_id) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    DsWinState *st = (DsWinState *)calloc(1u, sizeof(DsWinState));
    if (!st) return 1;

    if (!ds_world_open(&st->app.world, sys_dir, system_id,
                       &st->app.focused_hero, &st->app.pos_x, &st->app.pos_y, &st->app.facing)) {
        char emsg[1280];
        snprintf(emsg, sizeof(emsg),
                 "DeepSky v3 could not open world data.\n\nDirectory: %s\nSystem: %u\nDetail: %s",
                 sys_dir ? sys_dir : "Inside DeepSky.exe", system_id,
                 st->app.world.last_err[0] ? st->app.world.last_err : "unknown error");
        MessageBoxA(NULL, emsg, "DeepSky v3", MB_ICONERROR);
        free(st);
        return 1;
    }

    st->app.zoom_tier = 6u;
    st->app.left_tab = DS_LTAB_VIEW;
    st->app.right_page = DS_RPAGE_MAP;
    welcome(&st->app);

    HINSTANCE hinst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc; memset(&wc, 0, sizeof(wc)); wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = hud_wndproc;
    wc.hInstance = hinst;
    wc.hIcon = (HICON)LoadImageW(hinst, MAKEINTRESOURCEW(DS_APP_ICON), IMAGE_ICON,
                                GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
    wc.hIconSm = (HICON)LoadImageW(hinst, MAKEINTRESOURCEW(DS_APP_ICON), IMAGE_ICON,
                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512)); /* IDC_ARROW */
    wc.lpszClassName = L"DeepSkyV3LiveHud";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0u, wc.lpszClassName, L"DeepSky v3 — Coursetome",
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

#ifdef DS_HUD_MAIN
int WINAPI wWinMain(HINSTANCE h, HINSTANCE p, LPWSTR cmd, int show) {
    (void)h; (void)p; (void)cmd; (void)show;
    if (__argc == 1) return ds_hud_run(NULL, DS_EMBEDDED_SYSTEM_ID);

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
    return ds_hud_run(dir, (uint16_t)sid);
}
#endif
