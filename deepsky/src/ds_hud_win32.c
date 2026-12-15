/* ds_hud_win32.c — DeepSky v3 Native Win11 x64 Live Rulebook HUD (C17)
 *
 * Build full runnable executable (MSVC Win11 x64):
 *   cl /nologo /std:c17 /W4 /WX /O2 /DDS_BIN_WITH_SEED /DDS_HUD_MAIN ^
 *      src\ds_hud_win32.c src\ds_world.c src\ds_bin.c src\ds_vm.c ^
 *      src\ds_datalog.c src\coursetome_seed.c ^
 *      user32.lib gdi32.lib /Fe:bin\deepsky.exe
 */
#define _CRT_SECURE_NO_WARNINGS
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include "ds_hud_win32.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COL_BG         RGB(250, 246, 238)
#define COL_RIBBON     RGB(243, 235, 220)
#define COL_TAB_ACT    RGB(238, 228, 210)
#define COL_ROW_ALT    RGB(246, 241, 231)
#define COL_CALLOUT    RGB(242, 235, 221)
#define COL_BORDER     RGB(212, 198, 174)
#define COL_ACCENT     RGB(142,  58,  41)
#define COL_INK        RGB( 44,  34,  26)
#define COL_MUTED      RGB(115,  99,  82)
#define COL_OK         RGB( 46, 108,  70)
#define COL_WATER      RGB( 72, 118, 134)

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
    HDC   dc;
    HFONT f_title, f_h2, f_body, f_body_bold, f_caps, f_mono;
    int   dpi;
} DsGfx;

static HFONT make_font(const wchar_t *face, int px, int weight) {
    return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

static void gfx_init_fonts(DsGfx *g, int dpi) {
    g->dpi = (dpi > 0) ? dpi : 96;
    int s = g->dpi;
    g->f_title     = make_font(L"Georgia",  MulDiv(24, s, 96), FW_NORMAL);
    g->f_h2        = make_font(L"Georgia",  MulDiv(15, s, 96), FW_BOLD);
    g->f_body      = make_font(L"Georgia",  MulDiv(14, s, 96), FW_NORMAL);
    g->f_body_bold = make_font(L"Georgia",  MulDiv(14, s, 96), FW_BOLD);
    g->f_caps      = make_font(L"Segoe UI", MulDiv(11, s, 96), FW_SEMIBOLD);
    g->f_mono      = make_font(L"Consolas", MulDiv(12, s, 96), FW_NORMAL);
}

static void gfx_free_fonts(DsGfx *g) {
    if (g->f_title)     DeleteObject(g->f_title);
    if (g->f_h2)        DeleteObject(g->f_h2);
    if (g->f_body)      DeleteObject(g->f_body);
    if (g->f_body_bold) DeleteObject(g->f_body_bold);
    if (g->f_caps)      DeleteObject(g->f_caps);
    if (g->f_mono)      DeleteObject(g->f_mono);
    memset(g, 0, sizeof(*g));
}

static void draw_rect(HDC dc, int l, int t, int r, int b, COLORREF fill) {
    RECT rc = { l, t, r, b };
    HBRUSH br = CreateSolidBrush(fill);
    FillRect(dc, &rc, br);
    DeleteObject(br);
}

static void draw_frame(HDC dc, int l, int t, int r, int b, COLORREF col, int w) {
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
    if (app->hit_count >= DS_HUD_MAX_HITS) return;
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

static void run_space_action(DsHudApp *app, uint8_t idx) {
    DsWorld *w = &app->world;
    if (idx == 0u) {
        if (w->cur_mech) ds_world_operate_mech(w, app->focused_hero, app->banner_note, sizeof(app->banner_note));
        else             ds_world_inspect_space(w, app->focused_hero, app->banner_note, sizeof(app->banner_note));
    } else if (idx == 1u) {
        ds_world_inspect_space(w, app->focused_hero, app->banner_note, sizeof(app->banner_note));
    } else if (idx == 2u) {
        if (w->cur_lock) {
            bool was = app->lock_ui.active;
            reset_lock_ui(app);
            app->lock_ui.active = !was;
            snprintf(app->banner_note, sizeof(app->banner_note),
                     "Lock opened for %s. Pick candidate or press Enter to submit.", w->lex_seg[5]);
        } else {
            /* Test Coursetome Tech 22 (Arc Discharge) against encounter sentries */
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
        ds_vm_exec(&w->vm, &ctx, &rest, 1u);
        snprintf(app->banner_note, sizeof(app->banner_note),
                 "Short rest taken. Focus restored, Supply %d/%d.",
                 w->vm.vessel.supply, w->vm.vessel.supply_max);
    } else if (idx >= 4u && (uint32_t)(idx - 4u) < w->exit_count) {
        reset_lock_ui(app);
        ds_world_travel_exit(w, (uint32_t)(idx - 4u), app->banner_note, sizeof(app->banner_note));
    }
}

/* =========================================================================
 * Perspective Wireframe & Live Map Renderers
 * ========================================================================= */

static void draw_room_wireframe(HDC dc, int l, int t, int r, int b,
                                uint8_t water_pct, uint8_t light_pct, int8_t pos_y, bool has_mech) {
    COLORREF wall_bg = (light_pct < 45u) ? RGB(236, 231, 222) : RGB(253, 250, 244);
    draw_rect(dc, l, t, r, b, wall_bg);
    draw_frame(dc, l, t, r, b, COL_BORDER, 1);

    int w = r - l, h = b - t;
    int ix = w / 5 + pos_y * 6;
    int iy = h / 4 + pos_y * 4;
    if (ix < 26) ix = 26; if (ix > w / 3) ix = w / 3;
    if (iy < 22) iy = 22; if (iy > h / 3) iy = h / 3;
    int il = l + ix, ir = r - ix, it = t + iy, ib = b - iy;

    if (water_pct > 0u) {
        int wy = ib - ((ib - it) * (int)water_pct) / 220;
        draw_rect(dc, l + 1, wy, r - 1, b - 1, RGB(224, 236, 240));
        draw_line(dc, l + 1, wy, r - 1, wy, COL_WATER, 1);
    }
    draw_line(dc, l, t, il, it, COL_INK, 1);
    draw_line(dc, r, t, ir, it, COL_INK, 1);
    draw_line(dc, l, b, il, ib, COL_INK, 1);
    draw_line(dc, r, b, ir, ib, COL_INK, 1);
    draw_frame(dc, il, it, ir, ib, COL_INK, 1);

    for (int i = 1; i <= 3; ++i) {
        int gy = ib + ((b - ib) * i) / 4;
        draw_line(dc, il - ((il - l) * i) / 4, gy, ir + ((r - ir) * i) / 4, gy, COL_BORDER, 1);
    }
    if (has_mech) {
        int fl = il + (ir - il) / 4, fr = ir - (ir - il) / 4, ft = it + (ib - it) / 3;
        draw_rect(dc, fl, ft, fr, ib, COL_BG);
        draw_frame(dc, fl, ft, fr, ib, COL_ACCENT, 2);
    }
}

static void draw_live_map(DsHudApp *app, DsGfx *g, int cx, int cy, int rr, int bot) {
    DsWorld *w = &app->world;
    HDC dc = g->dc;
    char hdr[128];
    snprintf(hdr, sizeof(hdr), "LIVE MAP  —  ZOOM: %s (CLICK BREADCRUMB TO CHANGE SCALE)",
             w->lex_seg[app->zoom_tier % 7u]);
    draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, hdr);

    int mw = rr - cx, mh = bot - (cy + 30);
    int top = cy + 28;
    draw_rect(dc, cx, top, rr, bot, RGB(253, 250, 244));
    draw_frame(dc, cx, top, rr, bot, COL_BORDER, 1);

    if (app->zoom_tier == 0u) {
        /* System Orbital Chart from system-001.bin */
        uint32_t bc = w->sys.body_count;
        int cy_mid = top + mh / 2;
        for (uint32_t i = 0u; i < bc && i < 6u; ++i) {
            int nx = cx + 60 + (int)(i * (uint32_t)((mw - 120) / ((bc > 1u) ? (bc - 1u) : 1u)));
            if (i + 1u < bc) {
                int nx2 = cx + 60 + (int)((i + 1u) * (uint32_t)((mw - 120) / (bc - 1u)));
                draw_line(dc, nx + 36, cy_mid, nx2 - 36, cy_mid, COL_BORDER, 2);
            }
            bool here = (i == w->planet.body_id);
            draw_rect(dc, nx - 44, cy_mid - 22, nx + 44, cy_mid + 22, here ? COL_TAB_ACT : COL_BG);
            draw_frame(dc, nx - 44, cy_mid - 22, nx + 44, cy_mid + 22, here ? COL_ACCENT : COL_INK, here ? 2 : 1);
            draw_text_u8(dc, g->f_caps, here ? COL_ACCENT : COL_INK,
                         nx - 42, cy_mid - 16, nx + 42, cy_mid + 16, DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                         ds_bin_str(&w->sys.bin, w->sys.bodies[i].name, NULL));
        }
    } else if (app->zoom_tier <= 2u && w->planet.loaded) {
        /* Planet Strata Diagram from planet.bin DOMN */
        uint32_t dc_cnt = w->planet.domain_count;
        int y = top + 18;
        for (uint32_t d = 0u; d < dc_cnt && y + 36 < bot; ++d) {
            const DsDomainRec *dm = &w->planet.domains[d];
            bool here = (w->cur_domain && w->cur_domain->domain_id == dm->domain_id);
            draw_rect(dc, cx + 18, y, rr - 18, y + 32, here ? COL_TAB_ACT : COL_ROW_ALT);
            draw_frame(dc, cx + 18, y, rr - 18, y + 32, here ? COL_ACCENT : COL_BORDER, here ? 2 : 1);
            char row[128];
            snprintf(row, sizeof(row), "%-16s   Stratum Z=%+d   Mode: %-10s   Zones: %u",
                     ds_bin_str(&w->planet.bin, dm->name, NULL), (int)dm->stratum_z,
                     g_mode_lbl[dm->traversal_mode % 5u], dm->zone_count);
            draw_text_u8(dc, g->f_mono, here ? COL_ACCENT : COL_INK,
                         cx + 28, y + 7, rr - 24, y + 28, DT_LEFT | DT_SINGLELINE, row);
            y += 40;
        }
    } else if (w->cur_level) {
        /* Live Materialized Level Floor Plan from planet.bin SPCE */
        uint32_t n = w->cur_level->space_count;
        int cell_w = (mw - 40) / 5;
        int cell_h = 46;
        for (uint32_t i = 0u; i < n && i < 20u; ++i) {
            const DsSpaceRec *sp = &w->planet.spaces[w->cur_level->first_space + i];
            int gx = cx + 20 + (int)(i % 5u) * cell_w;
            int gy = top + 16 + (int)(i / 5u) * (cell_h + 16);
            if (gy + cell_h > bot - 8) break;
            if (i > 0u && (i % 5u) != 0u) {
                draw_line(dc, gx - 10, gy + cell_h / 2, gx, gy + cell_h / 2, COL_INK, 1);
            }
            bool here = (w->cur_space && w->cur_space->space_id == sp->space_id);
            bool is_lk = (w->cur_lock && w->cur_lock->space_id == sp->space_id && w->cur_lock->level_id == sp->level_id);
            COLORREF fill = here ? COL_TAB_ACT : (is_lk ? COL_CALLOUT : COL_BG);
            draw_rect(dc, gx, gy, gx + cell_w - 10, gy + cell_h, fill);
            draw_frame(dc, gx, gy, gx + cell_w - 10, gy + cell_h, here ? COL_ACCENT : COL_BORDER, here ? 2 : 1);
            char lbl[32];
            if (sp->space_id == 0u) snprintf(lbl, sizeof(lbl), "S0 HUB");
            else if (is_lk)         snprintf(lbl, sizeof(lbl), "S%u LOCK", (unsigned)sp->space_id);
            else                    snprintf(lbl, sizeof(lbl), "S%u", (unsigned)sp->space_id);
            draw_text_u8(dc, g->f_caps, here ? COL_ACCENT : COL_INK,
                         gx + 4, gy + 4, gx + cell_w - 14, gy + cell_h - 4,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE, lbl);
        }
    } else {
        draw_text_u8(dc, g->f_body, COL_MUTED, cx + 20, top + 20, rr - 20, bot - 20, DT_WORDBREAK,
                     "Minor open-world site synthesized deterministically from site seed. Take an exit in WAYS to travel to a neighbouring site.");
    }
}

/* =========================================================================
 * Main Paint Pass
 * ========================================================================= */

static void paint_hud(DsHudApp *app, DsGfx *g, int W, int H) {
    app->hit_count = 0u;
    HDC dc = g->dc;
    DsWorld *w = &app->world;

    draw_rect(dc, 0, 0, W, H, COL_BG);
    draw_frame(dc, 6, 6, W - 6, H - 6, COL_BORDER, 1);

    int pad = 16;
    char top_title[96];
    snprintf(top_title, sizeof(top_title), "DEEPSKY v3   //   %s : %s", w->lex_seg[0], w->lex_seg[1]);
    draw_text_u8(dc, g->f_h2, COL_INK, pad, 12, 420, 34, DT_LEFT | DT_VCENTER | DT_SINGLELINE, top_title);
    draw_text_u8(dc, g->f_caps, COL_MUTED, 420, 12, W - pad, 34, DT_RIGHT | DT_VCENTER | DT_SINGLELINE,
                 "1-8 ACT/WALK   F1-F5 HERO   [/] SEC   ,/. SUB   CTRL+S SAVE   CTRL+D DROP   F11 FULL");
    draw_line(dc, 8, 36, W - 8, 36, COL_BORDER, 1);

    /* 5-Hero Party Strip */
    draw_rect(dc, 7, 37, W - 7, 92, COL_RIBBON);
    draw_line(dc, 8, 92, W - 8, 92, COL_BORDER, 1);

    int cur_w = 220;
    int card_w = (W - pad * 2 - cur_w - 20) / 5;
    static const char *band_ch[3] = { "F", "M", "B" };
    for (uint8_t i = 0u; i < 5u; ++i) {
        const DsActor *h = &w->vm.actors[i];
        int cl = pad + i * (card_w + 5), cr = cl + card_w;
        bool foc = (i == app->focused_hero);
        draw_rect(dc, cl, 43, cr, 86, foc ? COL_BG : COL_RIBBON);
        draw_frame(dc, cl, 43, cr, 86, foc ? COL_ACCENT : COL_BORDER, foc ? 2 : 1);
        if (foc) draw_rect(dc, cl, 43, cl + 4, 86, COL_ACCENT);
        char l1[64], l2[64];
        snprintf(l1, sizeof(l1), "F%u  %s  [%s]", (unsigned)(i + 1u), h->base.name, band_ch[h->base.band % 3u]);
        snprintf(l2, sizeof(l2), "HP %d/%d   FOC %d/%d   S%u",
                 h->base.hp, h->base.hp_max, h->base.focus, h->base.focus_max, h->base.strain);
        draw_text_u8(dc, g->f_caps, foc ? COL_ACCENT : COL_INK, cl + 10, 47, cr - 6, 65, DT_LEFT | DT_SINGLELINE, l1);
        draw_text_u8(dc, g->f_mono, COL_MUTED, cl + 10, 66, cr - 6, 83, DT_LEFT | DT_SINGLELINE, l2);
        add_hit(app, cl, 43, cr, 86, DS_HIT_HERO, i, 0u);
    }

    char cur_buf[96];
    snprintf(cur_buf, sizeof(cur_buf), "COIN %d   SALT %d\nTICK %llu   FUEL %d",
             w->vm.currency[0], w->vm.currency[1],
             (unsigned long long)w->vm.world_ticks, w->vm.vessel.fuel);
    draw_text_u8(dc, g->f_caps, COL_INK, W - pad - cur_w, 46, W - pad, 86, DT_RIGHT, cur_buf);

    int split_x = W / 2, body_top = 102, footer_y = H - 36;
    draw_line(dc, split_x, body_top, split_x, footer_y - 6, COL_BORDER, 1);

    /* ---- LEFT PANE ---- */
    int lx = pad, lr = split_x - pad;
    int bx = lx;
    for (uint8_t s = 0u; s < 7u; ++s) {
        int sw = measure_text_w(dc, g->f_caps, w->lex_seg[s]) + 4;
        if (bx + sw > lr) break;
        COLORREF bc = (s == app->zoom_tier) ? COL_ACCENT : COL_MUTED;
        draw_text_u8(dc, g->f_caps, bc, bx, body_top, bx + sw, body_top + 16, DT_LEFT | DT_SINGLELINE, w->lex_seg[s]);
        add_hit(app, bx, body_top, bx + sw, body_top + 16, DS_HIT_BREADCRUMB, s, 0u);
        bx += sw;
        if (s < 6u) {
            draw_text_u8(dc, g->f_caps, COL_BORDER, bx, body_top, bx + 10, body_top + 16, DT_CENTER | DT_SINGLELINE, ":");
            bx += 10;
        }
    }

    static const char *face_name[4] = { "NORTH", "EAST", "SOUTH", "WEST" };
    draw_text_u8(dc, g->f_title, COL_INK, lx, body_top + 18, lr - 140, body_top + 50, DT_LEFT | DT_SINGLELINE, w->space_name);
    char pos_buf[64];
    snprintf(pos_buf, sizeof(pos_buf), "S%u · %d,%d · %s",
             w->cur_space ? (unsigned)w->cur_space->space_id : 0u,
             app->pos_x, app->pos_y, face_name[app->facing & 3u]);
    draw_text_u8(dc, g->f_caps, COL_MUTED, lr - 150, body_top + 28, lr, body_top + 48, DT_RIGHT | DT_SINGLELINE, pos_buf);

    char ch_buf[144];
    snprintf(ch_buf, sizeof(ch_buf), "WTR %u%% · LGT %u%% · PWR %u%% · AIR %u%% · T%u · %s · TECH:%s",
             w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_LIGHT],
             w->vm.space_ch[DS_SPCH_POWER], w->vm.space_ch[DS_SPCH_AIR],
             w->cur_space ? w->cur_space->tech_tier : 0u,
             w->cur_site ? g_mode_lbl[w->cur_site->traversal_mode % 5u] : "Delve",
             (w->vm.channel_rule[DS_CH_TECH] == 0u) ? "OK" : "DRAG");
    draw_text_u8(dc, g->f_caps, (w->vm.space_ch[DS_SPCH_WATER] >= 50u) ? COL_WATER : COL_MUTED,
                 lx, body_top + 52, lr, body_top + 68, DT_LEFT | DT_SINGLELINE, ch_buf);

    int tab_y = body_top + 74;
    draw_line(dc, lx, tab_y + 28, lr, tab_y + 28, COL_BORDER, 1);
    int tx = lx;
    for (uint8_t i = 0u; i < 4u; ++i) {
        int tw = 96;
        bool act = (app->left_tab == i);
        if (act) {
            draw_rect(dc, tx, tab_y, tx + tw, tab_y + 28, COL_TAB_ACT);
            draw_rect(dc, tx, tab_y + 26, tx + tw, tab_y + 29, COL_ACCENT);
        }
        draw_text_u8(dc, g->f_caps, act ? COL_INK : COL_MUTED, tx, tab_y, tx + tw, tab_y + 26,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_left_tabs[i]);
        add_hit(app, tx, tab_y, tx + tw, tab_y + 28, DS_HIT_LEFT_TAB, i, 0u);
        tx += tw + 4;
    }

    int lbody_y = tab_y + 38;
    int dock_y  = footer_y - 230;

    if (app->left_tab == DS_LTAB_SCENE) {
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
        y += draw_text_u8(dc, g->f_body, COL_INK, lx, y, lr, y + 84, DT_WORDBREAK, sdesc) + 10;

        if (w->clue_prose[0]) {
            draw_rect(dc, lx, y, lr, y + 54, COL_CALLOUT);
            draw_rect(dc, lx, y, lx + 4, y + 54, COL_ACCENT);
            draw_text_u8(dc, g->f_body_bold, COL_INK, lx + 12, y + 6, lr - 8, y + 50, DT_WORDBREAK, w->clue_prose);
            y += 64;
        }
        if (w->cur_lock && !w->clue_prose[0]) {
            draw_text_u8(dc, g->f_caps, COL_ACCENT, lx, y, lr, y + 18, DT_LEFT | DT_SINGLELINE,
                         "SITE MYSTERY ACTIVE — EXPLORE SPACES S1..S4 FOR CLUES, LOCK AT FINAL ROOM");
            y += 24;
        }
        draw_text_u8(dc, g->f_caps, COL_MUTED, lx, y, lr, y + 18, DT_LEFT | DT_SINGLELINE, "LATEST");
        draw_text_u8(dc, g->f_body, COL_INK, lx, y + 20, lr, dock_y - 8, DT_WORDBREAK, app->banner_note);
    } else if (app->left_tab == DS_LTAB_VIEW) {
        int wf_w = (lr - lx) * 58 / 100, wf_h = dock_y - lbody_y - 16;
        if (wf_h > 240) wf_h = 240;
        draw_room_wireframe(dc, lx, lbody_y, lx + wf_w, lbody_y + wf_h,
                            w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_LIGHT],
                            app->pos_y, w->cur_mech != NULL);
        char vtxt[192];
        snprintf(vtxt, sizeof(vtxt), "FACING %s\n\nExits visible: %u\nWater: %u%%  Light: %u%%\n\nUp/Down step, Left/Right turn.",
                 face_name[app->facing & 3u], w->exit_count,
                 w->vm.space_ch[DS_SPCH_WATER], w->vm.space_ch[DS_SPCH_LIGHT]);
        draw_text_u8(dc, g->f_body, COL_INK, lx + wf_w + 14, lbody_y, lr, dock_y - 10, DT_WORDBREAK, vtxt);
    } else if (app->left_tab == DS_LTAB_EXHIBIT) {
        draw_text_u8(dc, g->f_caps, COL_INK, lx, lbody_y, lr, lbody_y + 18, DT_LEFT | DT_SINGLELINE, "ACTIVE SPACE & ENCOUNTER READOUT");
        int y = lbody_y + 24;
        for (uint8_t f = 5u; f < 7u; ++f) {
            const DsActor *e = &w->vm.actors[f];
            char row[128];
            snprintf(row, sizeof(row), "%-20s  Band:%s  HP %2d/%2d  Grd %2u  Sok %u",
                     e->base.name, band_ch[e->base.band % 3u], e->base.hp, e->base.hp_max, e->base.guard, e->base.soak);
            draw_rect(dc, lx, y, lr, y + 24, (f & 1u) ? COL_BG : COL_ROW_ALT);
            draw_text_u8(dc, g->f_mono, COL_INK, lx + 8, y + 4, lr, y + 22, DT_LEFT | DT_SINGLELINE, row);
            y += 26;
        }
        y += 12;
        draw_text_u8(dc, g->f_body, COL_INK, lx, y, lr, dock_y - 10, DT_WORDBREAK, app->banner_note);
    } else {
        /* LIVE WAYS TAB — click any exit to walk or launch across planets! */
        draw_text_u8(dc, g->f_caps, COL_INK, lx, lbody_y, lr, lbody_y + 18, DT_LEFT | DT_SINGLELINE,
                     "LIVE WAYS FROM THIS SPACE (CLICK ANY ROW TO TRAVEL)");
        int y = lbody_y + 24;
        draw_rect(dc, lx, y, lr, y + 22, COL_RIBBON);
        draw_text_u8(dc, g->f_caps, COL_INK, lx + 8, y + 3, lr, y + 20, DT_LEFT | DT_SINGLELINE,
                     "WAY      DESTINATION                     COORD                    DIST");
        y += 24;
        for (uint32_t i = 0u; i < w->exit_count && y + 24 < dock_y; ++i) {
            const DsExitView *ev = &w->exits[i];
            char row[144];
            snprintf(row, sizeof(row), "%-7s  %-30s  %-23s  %u sq",
                     g_way_names[ev->way % 7u], ev->dest_label, ev->coord_label, (unsigned)ev->squares);
            bool launch = (ev->to_body_id != DS_NONE_U16);
            draw_rect(dc, lx, y, lr, y + 24, (i & 1u) ? COL_ROW_ALT : COL_BG);
            draw_text_u8(dc, g->f_mono, launch ? COL_ACCENT : COL_INK, lx + 8, y + 4, lr - 6, y + 22, DT_LEFT | DT_SINGLELINE, row);
            add_hit(app, lx, y, lr, y + 24, DS_HIT_EXIT, (uint8_t)i, 0u);
            y += 25;
        }
    }

    /* Bottom Left Action Dock / Live Sentence-Lock */
    draw_line(dc, lx, dock_y, lr, dock_y, COL_BORDER, 1);
    if (!app->lock_ui.active) {
        draw_rect(dc, lx, dock_y + 6, lr, dock_y + 28, COL_RIBBON);
        draw_text_u8(dc, g->f_caps, COL_INK, lx + 8, dock_y + 9, lr - 8, dock_y + 26, DT_LEFT | DT_SINGLELINE,
                     "ACTIONS & QUICK WAYS  (KEYS 1-8 OR CLICK)");

        char a1[80], a3[80];
        snprintf(a1, sizeof(a1), w->cur_mech ? "1. Cycle Mechanism #%u" : "1. Inspect %s",
                 w->cur_mech ? w->cur_mech->mech_id : 0u);
        if (!w->cur_mech) snprintf(a1, sizeof(a1), "1. Inspect %s", w->space_name);
        snprintf(a3, sizeof(a3), w->cur_lock ? "3. Open Site Lock (%s)" : "3. Fire Arc Discharge (Test VM)",
                 w->cur_lock ? (ds_world_lock_is_solved(w, w->cur_lock->lock_id) ? "Solved" : "Unsolved") : "");

        const char *acts[4] = { a1, "2. Survey Clues & Enroll Ledger Terms", a3, "4. Short Rest (1 Supply)" };
        for (uint8_t i = 0u; i < 4u; ++i) {
            int ry = dock_y + 32 + i * 24;
            draw_rect(dc, lx, ry, lr, ry + 23, (i & 1u) ? COL_ROW_ALT : COL_BG);
            draw_text_u8(dc, g->f_body, COL_INK, lx + 8, ry + 2, lr - 8, ry + 22, DT_LEFT | DT_SINGLELINE, acts[i]);
            add_hit(app, lx, ry, lr, ry + 23, DS_HIT_ACTION, i, 0u);
        }
        /* Quick Exits 5..8 */
        int qy = dock_y + 132;
        draw_line(dc, lx, qy - 2, lr, qy - 2, COL_BORDER, 1);
        for (uint32_t i = 0u; i < w->exit_count && i < 4u; ++i) {
            int ry = qy + (int)i * 22;
            char erow[128];
            snprintf(erow, sizeof(erow), "%u. Go %s -> %s (%u sq)",
                     (unsigned)(5u + i), g_way_names[w->exits[i].way % 7u],
                     w->exits[i].dest_label, (unsigned)w->exits[i].squares);
            bool launch = (w->exits[i].to_body_id != DS_NONE_U16);
            draw_text_u8(dc, g->f_mono, launch ? COL_ACCENT : COL_MUTED, lx + 8, ry + 2, lr - 8, ry + 20, DT_LEFT | DT_SINGLELINE, erow);
            add_hit(app, lx, ry, lr, ry + 21, DS_HIT_EXIT, (uint8_t)i, 0u);
        }
    } else if (w->cur_lock) {
        /* LIVE FORGED SENTENCE-LOCK UI */
        const DsLockQueryRec *lk = w->cur_lock;
        DsLockUi *lu = &app->lock_ui;
        draw_rect(dc, lx, dock_y + 6, lr, dock_y + 28, COL_RIBBON);
        draw_text_u8(dc, g->f_caps, COL_ACCENT, lx + 8, dock_y + 9, lr - 8, dock_y + 26, DT_LEFT | DT_SINGLELINE,
                     "LIVE SITE LOCK — PICK TERM FROM LEDGER (TAB = SCOPE, ENTER = SUBMIT, ESC = BACK)");

        const char *pick_lbl = (lu->blank_vals[0] > 0)
                               ? ds_world_term_name(w, (uint32_t)lu->blank_vals[0])
                               : "[ choose term ]";
        char sent[192];
        snprintf(sent, sizeof(sent), "%s  —  %s", pick_lbl, ds_bin_str(&w->planet.bin, lk->ask_template, NULL));
        draw_rect(dc, lx + 6, dock_y + 36, lr - 104, dock_y + 64, COL_CALLOUT);
        draw_frame(dc, lx + 6, dock_y + 36, lr - 104, dock_y + 64, COL_ACCENT, 1);
        draw_text_u8(dc, g->f_body_bold, COL_INK, lx + 12, dock_y + 40, lr - 108, dock_y + 62, DT_LEFT | DT_SINGLELINE, sent);

        draw_rect(dc, lr - 98, dock_y + 36, lr - 4, dock_y + 64, COL_ACCENT);
        draw_text_u8(dc, g->f_caps, COL_BG, lr - 98, dock_y + 36, lr - 4, dock_y + 64, DT_CENTER | DT_VCENTER | DT_SINGLELINE, "SUBMIT [ENT]");
        add_hit(app, lr - 98, dock_y + 36, lr - 4, dock_y + 64, DS_HIT_LOCK_SUBMIT, 0u, 0u);

        uint32_t cands[DS_WORLD_MAX_CANDS];
        uint32_t cc = ds_world_collect_candidates(w, lk->blanks[0].kind, lu->all_ledger, cands, 8u);
        int py = dock_y + 76;
        draw_text_u8(dc, g->f_caps, COL_MUTED, lx + 6, py, lr, py + 16, DT_LEFT | DT_SINGLELINE,
                     lu->all_ledger ? "CANDIDATES (ALL LEDGER):" : "CANDIDATES (CURRENT SITE):");
        py += 20;
        for (uint32_t i = 0u; i < cc && i < 8u; ++i) {
            int col = (int)(i % 4u), row = (int)(i / 4u);
            int pw = (lr - lx - 24) / 4;
            int px = lx + 6 + col * (pw + 4), y0 = py + row * 32;
            bool sel = (lu->blank_vals[0] == (int32_t)cands[i]);
            draw_rect(dc, px, y0, px + pw, y0 + 28, sel ? COL_TAB_ACT : COL_ROW_ALT);
            draw_frame(dc, px, y0, px + pw, y0 + 28, sel ? COL_ACCENT : COL_BORDER, 1);
            draw_text_u8(dc, g->f_caps, COL_INK, px + 4, y0, px + pw - 4, y0 + 28,
                         DT_CENTER | DT_VCENTER | DT_SINGLELINE, ds_world_term_name(w, cands[i]));
            add_hit(app, px, y0, px + pw, y0 + 28, DS_HIT_LOCK_PICK, 0u, (uint16_t)cands[i]);
        }
        draw_text_u8(dc, g->f_caps, ds_world_lock_is_solved(w, lk->lock_id) ? COL_OK : COL_ACCENT,
                     lx + 6, dock_y + 172, lr, dock_y + 194, DT_LEFT | DT_SINGLELINE,
                     lu->status_msg[0] ? lu->status_msg : "Select the matching person and press Enter.");
    }

    /* ---- RIGHT PANE ---- */
    int rx = split_x + pad, rr = W - pad;
    const DsActor *fh = &w->vm.actors[app->focused_hero];
    char rhdr[96];
    snprintf(rhdr, sizeof(rhdr), "COURSETOME  /  %s  /  %s (LVL %u)",
             g_right_pages[app->right_page], fh->base.name, fh->base.level);
    draw_text_u8(dc, g->f_caps, COL_MUTED, rx, body_top, rr, body_top + 16, DT_LEFT | DT_SINGLELINE, rhdr);
    draw_text_u8(dc, g->f_title, COL_INK, rx, body_top + 18, rr, body_top + 50, DT_LEFT | DT_SINGLELINE,
                 (app->right_page == DS_RPAGE_CHAR) ? "CHARACTER SHEET" :
                 (app->right_page == DS_RPAGE_MAP)  ? "SURVEY PLAN" : "EXPEDITION LEDGER");

    draw_line(dc, rx, tab_y + 28, rr, tab_y + 28, COL_BORDER, 1);
    tx = rx;
    int rtw = (rr - rx - 20) / 6;
    for (uint8_t i = 0u; i < 6u; ++i) {
        bool act = (app->right_page == i);
        if (act) {
            draw_rect(dc, tx, tab_y, tx + rtw, tab_y + 28, COL_TAB_ACT);
            draw_rect(dc, tx, tab_y + 26, tx + rtw, tab_y + 29, COL_ACCENT);
        }
        draw_text_u8(dc, g->f_caps, act ? COL_INK : COL_MUTED, tx, tab_y, tx + rtw, tab_y + 26,
                     DT_CENTER | DT_VCENTER | DT_SINGLELINE, g_right_pages[i]);
        add_hit(app, tx, tab_y, tx + rtw, tab_y + 28, DS_HIT_RIGHT_PAGE, i, 0u);
        tx += rtw + 4;
    }

    bool has_rail = (app->right_page == DS_RPAGE_RECORD || app->right_page == DS_RPAGE_CHAR);
    int rail_w = has_rail ? 104 : 0;
    int cx = rx + (has_rail ? rail_w + 14 : 0), cy = lbody_y;

    if (has_rail) {
        draw_line(dc, rx + rail_w, lbody_y, rx + rail_w, footer_y - 12, COL_BORDER, 1);
        const char **lbls = (app->right_page == DS_RPAGE_CHAR) ? g_rail_char : g_rail_record;
        uint8_t rcnt = (app->right_page == DS_RPAGE_CHAR) ? 5u : 4u;
        uint8_t cur_s = app->rail_sec[app->right_page] % rcnt;
        for (uint8_t s = 0u; s < rcnt; ++s) {
            int sy = lbody_y + s * 32;
            bool act = (s == cur_s);
            if (act) {
                draw_rect(dc, rx, sy, rx + rail_w - 1, sy + 28, COL_TAB_ACT);
                draw_rect(dc, rx, sy, rx + 3, sy + 28, COL_ACCENT);
            }
            draw_text_u8(dc, g->f_caps, act ? COL_ACCENT : COL_MUTED,
                         rx + 10, sy, rx + rail_w - 4, sy + 28, DT_LEFT | DT_VCENTER | DT_SINGLELINE, lbls[s]);
            add_hit(app, rx, sy, rx + rail_w, sy + 28, DS_HIT_RAIL_SEC, s, 0u);
        }
    }

    if (app->right_page == DS_RPAGE_MAP) {
        draw_live_map(app, g, cx, cy, rr, footer_y - 16);
    } else if (app->right_page == DS_RPAGE_CHAR) {
        uint8_t sec = app->rail_sec[DS_RPAGE_CHAR] % 5u;
        int foot_top = footer_y - 66;
        if (sec == 0u) {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "ATTRIBUTES");
            int y = cy + 26;
            for (uint32_t k = 0u; k < w->core.attr_count; ++k) {
                char row[96];
                snprintf(row, sizeof(row), "%-12s (%s)   %2u",
                         ds_bin_str(&w->core.bin, w->core.attrs[k].name, NULL),
                         ds_bin_str(&w->core.bin, w->core.attrs[k].abbrev, NULL), fh->base.attrs[k]);
                draw_rect(dc, cx, y, rr, y + 24, (k & 1u) ? COL_ROW_ALT : COL_BG);
                draw_text_u8(dc, g->f_mono, COL_INK, cx + 8, y + 4, rr, y + 22, DT_LEFT | DT_SINGLELINE, row);
                y += 26;
            }
        } else if (sec == 1u) {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "TWELVE ENGINE SKILLS");
            int y = cy + 24;
            for (uint32_t k = 0u; k < w->core.skill_count; ++k) {
                const DsSkillDef *sd = &w->core.skills[k];
                char row[96];
                snprintf(row, sizeof(row), "%-14s %-3s  Rank %u  +%2d",
                         ds_bin_str(&w->core.bin, sd->name, NULL),
                         ds_bin_str(&w->core.bin, w->core.attrs[sd->default_attr].abbrev, NULL),
                         fh->base.skills[k], (int)fh->base.attrs[sd->default_attr] + (int)fh->base.skills[k]);
                draw_rect(dc, cx, y, rr, y + 21, (k & 1u) ? COL_ROW_ALT : COL_BG);
                draw_text_u8(dc, g->f_mono, COL_INK, cx + 8, y + 2, rr, y + 19, DT_LEFT | DT_SINGLELINE, row);
                y += 22;
            }
        } else if (sec == 2u) {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, cx + 110, cy + 18, DT_LEFT | DT_SINGLELINE, "TECHNIQUES");
            uint8_t flt = app->sub_filter[DS_RPAGE_CHAR][2] % 4u;
            int fx = rr;
            for (int f = 3; f >= 0; --f) {
                int fw = measure_text_w(dc, g->f_caps, g_sub_techs[f]) + 14;
                fx -= fw;
                draw_text_u8(dc, g->f_caps, (flt == (uint8_t)f) ? COL_ACCENT : COL_MUTED, fx, cy, fx + fw, cy + 18, DT_CENTER | DT_SINGLELINE, g_sub_techs[f]);
                add_hit(app, fx, cy, fx + fw, cy + 20, DS_HIT_SUB_FILTER, (uint8_t)f, 0u);
            }
            int y = cy + 26, shown = 0;
            for (uint32_t i = 0u; i < w->core.tech_count && y + 24 < foot_top; ++i) {
                if ((fh->base.tech_bits[i / 32u] & (1u << (i % 32u))) == 0u) continue;
                const DsTechniqueDef *td = &w->core.techs[i];
                char row[144];
                snprintf(row, sizeof(row), "%-18s %uAP %uF  %s",
                         ds_bin_str(&w->core.bin, td->name, NULL), td->ap_cost, td->focus_cost,
                         ds_bin_str(&w->core.bin, td->summary, NULL));
                draw_rect(dc, cx, y, rr, y + 24, (shown & 1) ? COL_ROW_ALT : COL_BG);
                draw_text_u8(dc, g->f_mono, COL_INK, cx + 6, y + 4, rr - 4, y + 22, DT_LEFT | DT_SINGLELINE, row);
                y += 25; ++shown;
            }
        } else if (sec == 3u) {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "EQUIPPED GEAR");
            int y = cy + 26;
            for (int s = 0; s < 5; ++s) {
                uint16_t id = fh->base.equip_item[s];
                if (id == DS_NONE_U16 || id >= w->core.item_count) continue;
                const DsItemDef *it = &w->core.items[id];
                char row[96];
                snprintf(row, sizeof(row), "%-22s  Tier %u  Load %u",
                         ds_bin_str(&w->core.bin, it->name, NULL), it->tech_tier, it->load_slots);
                draw_rect(dc, cx, y, rr, y + 24, (s & 1) ? COL_ROW_ALT : COL_BG);
                draw_text_u8(dc, g->f_mono, COL_INK, cx + 6, y + 4, rr, y + 22, DT_LEFT | DT_SINGLELINE, row);
                y += 26;
            }
        } else {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "FORMATION");
            int y = cy + 26;
            for (uint8_t i = 0u; i < 5u; ++i) {
                char row[96];
                snprintf(row, sizeof(row), "F%u %-12s Band:%s  Guard %2u  Soak %u",
                         (unsigned)(i + 1u), w->vm.actors[i].base.name, band_ch[w->vm.actors[i].base.band % 3u],
                         w->vm.actors[i].base.guard, w->vm.actors[i].base.soak);
                draw_text_u8(dc, g->f_mono, COL_INK, cx + 6, y, rr, y + 22, DT_LEFT | DT_SINGLELINE, row);
                y += 24;
            }
        }
        draw_line(dc, cx, foot_top, rr, foot_top, COL_BORDER, 1);
        draw_rect(dc, cx, foot_top + 6, rr, footer_y - 12, COL_RIBBON);
        char f1[128];
        snprintf(f1, sizeof(f1), "%s · LVL %u · HP %d/%d · FOC %d/%d · GRD %u · SOK %u · FAM T%u",
                 fh->base.name, fh->base.level, fh->base.hp, fh->base.hp_max,
                 fh->base.focus, fh->base.focus_max, fh->base.guard, fh->base.soak, fh->base.tech_fam_tier);
        draw_text_u8(dc, g->f_caps, COL_INK, cx + 10, foot_top + 18, rr - 8, foot_top + 42, DT_LEFT | DT_SINGLELINE, f1);
    } else if (app->right_page == DS_RPAGE_RECORD) {
        uint8_t sec = app->rail_sec[DS_RPAGE_RECORD] % 4u;
        if (sec == 0u) {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, cx + 110, cy + 18, DT_LEFT | DT_SINGLELINE, "LEDGER TERMS");
            uint8_t flt = app->sub_filter[DS_RPAGE_RECORD][0] % 4u;
            static const uint8_t kind_map[4] = { DS_TERM_PERSON, DS_TERM_GOOD, DS_TERM_MARK, DS_TERM_THING };
            int fx = rr;
            for (int f = 3; f >= 0; --f) {
                int fw = measure_text_w(dc, g->f_caps, g_sub_ledger[f]) + 14;
                fx -= fw;
                draw_text_u8(dc, g->f_caps, (flt == (uint8_t)f) ? COL_ACCENT : COL_MUTED, fx, cy, fx + fw, cy + 18, DT_CENTER | DT_SINGLELINE, g_sub_ledger[f]);
                add_hit(app, fx, cy, fx + fw, cy + 20, DS_HIT_SUB_FILTER, (uint8_t)f, 0u);
            }
            int y = cy + 28, shown = 0;
            for (uint32_t i = 0u; i < w->dterm_count && y + 24 < footer_y - 16; ++i) {
                if (w->dterms[i].term_kind != kind_map[flt]) continue;
                char row[112];
                snprintf(row, sizeof(row), "%-22s  Found: Site %u",
                         ds_world_term_name(w, w->dterms[i].term_id), w->dterms[i].first_seen.site_id);
                draw_rect(dc, cx, y, rr, y + 22, (shown & 1) ? COL_ROW_ALT : COL_BG);
                draw_text_u8(dc, g->f_mono, COL_INK, cx + 6, y + 3, rr, y + 20, DT_LEFT | DT_SINGLELINE, row);
                y += 23; ++shown;
            }
            if (shown == 0) draw_text_u8(dc, g->f_body, COL_MUTED, cx, cy + 32, rr, cy + 80, DT_WORDBREAK,
                                         "No terms of this kind logged yet. Press 2 in a mystery site to survey clues.");
        } else if (sec == 1u) {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "SCOPED LAW-BOOK");
            int y = cy + 28;
            for (uint32_t i = 0u; i < w->planet.law_count && y + 40 < footer_y - 16; ++i) {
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
                draw_rect(dc, cx, y, rr, y + 36, (i & 1u) ? COL_ROW_ALT : COL_BG);
                draw_text_u8(dc, g->f_body, known ? COL_INK : COL_MUTED, cx + 8, y + 4, rr - 8, y + 34, DT_WORDBREAK, row);
                y += 40;
            }
        } else if (sec == 2u) {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "LOCAL SOCIETY VECTOR");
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
                draw_text_u8(dc, g->f_mono, COL_INK, cx, cy + 28, rr, cy + 220, DT_WORDBREAK, sbuf);
            }
        } else {
            draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "VM LOG");
            int y = cy + 26;
            uint32_t st = (w->vm.log_count > 14u) ? (w->vm.log_count - 14u) : 0u;
            for (uint32_t i = st; i < w->vm.log_count; ++i) {
                char row[96];
                snprintf(row, sizeof(row), "#%02u op=0x%02X tmpl=%u a0=%d a1=%d",
                         i, w->vm.logs[i].op_source, w->vm.logs[i].template_id, w->vm.logs[i].arg0, w->vm.logs[i].arg1);
                draw_text_u8(dc, g->f_mono, COL_MUTED, cx, y, rr, y + 20, DT_LEFT | DT_SINGLELINE, row);
                y += 20;
            }
        }
    } else if (app->right_page == DS_RPAGE_MODULES) {
        draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE, "MOUNTED WIN32 MAPVIEWOFFILE PACKS");
        char mbuf[512];
        snprintf(mbuf, sizeof(mbuf),
                 "core.bin        %8llu B   XXH64 0x%016llX\n"
                 "system-%03u.bin  %8llu B   XXH64 0x%016llX  (%u bodies)\n"
                 "%-15s %8llu B   XXH64 0x%016llX  (%u sites, %u locks)\n"
                 "journey.delta   %s  (DSPC=%u, DLAW=%u, DTRM=%u)",
                 (unsigned long long)w->core.bin.header->total_bytes, (unsigned long long)w->core.bin.header->content_hash,
                 (unsigned)w->system_id, (unsigned long long)w->sys.bin.header->total_bytes,
                 (unsigned long long)w->sys.bin.header->content_hash, w->sys.body_count,
                 w->planet.filename, (unsigned long long)w->planet.bin.header->total_bytes,
                 (unsigned long long)w->planet.bin.header->content_hash, w->planet.site_count, w->planet.lock_count,
                 w->has_delta_file ? "SAVED" : "UNSAVED", w->dspace_count, w->vm.law_count, w->dterm_count);
        draw_text_u8(dc, g->f_mono, COL_OK, cx, cy + 28, rr, cy + 240, DT_WORDBREAK, mbuf);
    } else {
        draw_text_u8(dc, g->f_caps, COL_INK, cx, cy, rr, cy + 18, DT_LEFT | DT_SINGLELINE,
                     (app->right_page == DS_RPAGE_HULL) ? "VESSEL & ORBITAL ROUTES" : "PLANET GAZETTEER");
        char gbuf[384];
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
        draw_text_u8(dc, g->f_mono, COL_INK, cx, cy + 28, rr, cy + 260, DT_WORDBREAK, gbuf);
    }

    /* Footer */
    draw_line(dc, 8, footer_y, W - 8, footer_y, COL_BORDER, 1);
    draw_text_u8(dc, g->f_caps, COL_MUTED, pad, footer_y + 6, W - 260, H - 8, DT_LEFT | DT_SINGLELINE, w->full_coord);

    draw_text_u8(dc, g->f_caps, COL_ACCENT, W - 250, footer_y + 6, W - 140, H - 8, DT_RIGHT | DT_SINGLELINE, "RANDOM DROP");
    add_hit(app, W - 250, footer_y + 2, W - 140, H - 6, DS_HIT_RANDOM_BTN, 0u, 0u);

    draw_text_u8(dc, g->f_caps, COL_OK, W - 130, footer_y + 6, W - pad, H - 8, DT_RIGHT | DT_SINGLELINE, "SAVE DELTA");
    add_hit(app, W - 130, footer_y + 2, W - pad, H - 6, DS_HIT_SAVE_BTN, 0u, 0u);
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
        MONITORINFO mi = { sizeof(mi) };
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

static void handle_click(DsHudApp *app, int x, int y) {
    for (uint32_t i = 0u; i < app->hit_count; ++i) {
        const DsHitRect *h = &app->hits[i];
        if (x < h->left || x > h->right || y < h->top || y > h->bottom) continue;
        switch (h->kind) {
            case DS_HIT_HERO:       app->focused_hero = h->param0; break;
            case DS_HIT_BREADCRUMB: app->zoom_tier = h->param0; app->right_page = DS_RPAGE_MAP; break;
            case DS_HIT_LEFT_TAB:   app->left_tab = h->param0; break;
            case DS_HIT_RIGHT_PAGE: app->right_page = h->param0; break;
            case DS_HIT_RAIL_SEC:   app->rail_sec[app->right_page] = h->param0; break;
            case DS_HIT_SUB_FILTER: app->sub_filter[app->right_page][app->rail_sec[app->right_page] % 6u] = h->param0; break;
            case DS_HIT_ACTION:     run_space_action(app, h->param0); break;
            case DS_HIT_EXIT:       reset_lock_ui(app); ds_world_travel_exit(&app->world, h->param0, app->banner_note, sizeof(app->banner_note)); break;
            case DS_HIT_LOCK_PICK:  app->lock_ui.blank_vals[h->param0] = (int32_t)h->param1; break;
            case DS_HIT_LOCK_SUBMIT:ds_world_submit_lock(&app->world, app->lock_ui.blank_vals, 1u, app->lock_ui.status_msg, sizeof(app->lock_ui.status_msg)); break;
            case DS_HIT_SAVE_BTN: {
                int rc = ds_world_save_delta(&app->world, app->focused_hero, app->pos_x, app->pos_y, app->facing);
                snprintf(app->banner_note, sizeof(app->banner_note),
                         (rc == DS_BIN_OK) ? "Saved journey.delta (XXH64 0x%016llX)." : "Save failed (rc=%d).",
                         (rc == DS_BIN_OK) ? (unsigned long long)app->world.last_save_hash : (unsigned long long)rc);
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

static LRESULT CALLBACK hud_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    DsWinState *st = (DsWinState *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lp;
            st = (DsWinState *)cs->lpCreateParams;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)st);
            gfx_init_fonts(&st->gfx, (int)GetDpiForWindow(hwnd));
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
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
        case WM_LBUTTONDOWN:
            if (st) { handle_click(&st->app, (int)(short)LOWORD(lp), (int)(short)HIWORD(lp)); InvalidateRect(hwnd, NULL, FALSE); }
            return 0;
        case WM_KEYDOWN: {
            if (!st) return 0;
            DsHudApp *app = &st->app;
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (wp == VK_F11) { toggle_fullscreen(hwnd, st); return 0; }
            if (wp >= VK_F1 && wp <= VK_F5) { app->focused_hero = (uint8_t)(wp - VK_F1); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && wp == 'S') {
                int rc = ds_world_save_delta(&app->world, app->focused_hero, app->pos_x, app->pos_y, app->facing);
                snprintf(app->banner_note, sizeof(app->banner_note),
                         (rc == DS_BIN_OK) ? "Saved journey.delta (XXH64 0x%016llX)." : "Save failed.",
                         (unsigned long long)app->world.last_save_hash);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && wp == 'D') {
                reset_lock_ui(app);
                ds_world_random_drop(&app->world, app->banner_note, sizeof(app->banner_note));
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (app->lock_ui.active) {
                if (wp == VK_ESCAPE)      app->lock_ui.active = false;
                else if (wp == VK_TAB)    app->lock_ui.all_ledger = !app->lock_ui.all_ledger;
                else if (wp == VK_RETURN) ds_world_submit_lock(&app->world, app->lock_ui.blank_vals, 1u,
                                                               app->lock_ui.status_msg, sizeof(app->lock_ui.status_msg));
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            switch (wp) {
                case 'S': app->left_tab = DS_LTAB_SCENE; break;
                case 'V': app->left_tab = DS_LTAB_VIEW; break;
                case 'E': app->left_tab = DS_LTAB_EXHIBIT; break;
                case 'W': app->left_tab = DS_LTAB_WAYS; break;
                case 'R': app->right_page = DS_RPAGE_RECORD; break;
                case 'C': app->right_page = DS_RPAGE_CHAR; break;
                case 'M': app->right_page = DS_RPAGE_MAP; break;
                case 'G': app->right_page = DS_RPAGE_GAZETTEER; break;
                case 'H': app->right_page = DS_RPAGE_HULL; break;
                case 'O': app->right_page = DS_RPAGE_MODULES; break;
                case VK_OEM_4: app->rail_sec[app->right_page] = (uint8_t)((app->rail_sec[app->right_page] + 4u) % 5u); break;
                case VK_OEM_6: app->rail_sec[app->right_page] = (uint8_t)((app->rail_sec[app->right_page] + 1u) % 5u); break;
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
                case '1': case '2': case '3': case '4': case '5': case '6': case '7': case '8':
                    run_space_action(app, (uint8_t)(wp - '1')); break;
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
        MessageBoxA(NULL, "Run Build-System.ps1 first so build\\sys-001\\system-001.bin exists.", "DeepSky v3", MB_ICONERROR);
        free(st);
        return 1;
    }

    st->app.zoom_tier = 6u;
    st->app.right_page = DS_RPAGE_MAP;
    snprintf(st->app.banner_note, sizeof(st->app.banner_note),
             "Mounted %s (%u sites, %u verified locks). %s",
             st->app.world.planet.filename, st->app.world.planet.site_count, st->app.world.planet.lock_count,
             st->app.world.has_delta_file ? "Resumed journey.delta." : "Fresh journey.");

    HINSTANCE hinst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc = { sizeof(wc) };
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = hud_wndproc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.lpszClassName = L"DeepSkyV3LiveHud";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0u, wc.lpszClassName, L"DeepSky v3 — Coursetome",
                                WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                CW_USEDEFAULT, CW_USEDEFAULT, 1440, 860, NULL, NULL, hinst, st);
    if (!hwnd) { ds_world_close(&st->app.world); free(st); return 1; }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0u, 0u) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    free(st);
    return 0;
}

#ifdef DS_HUD_MAIN
int WINAPI WinMain(HINSTANCE h, HINSTANCE p, LPSTR cmd, int show) {
    (void)h; (void)p; (void)show;
    const char *dir = (cmd && cmd[0]) ? cmd : "build\\sys-001";
    if (GetFileAttributesA("build\\sys-001\\system-001.bin") == INVALID_FILE_ATTRIBUTES &&
        GetFileAttributesA("system-001.bin") != INVALID_FILE_ATTRIBUTES) {
        dir = ".";
    }
    return ds_hud_run(dir, 1u);
}
#endif
