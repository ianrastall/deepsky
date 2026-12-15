/* Map browsing is independent of the camera and of the live route list. */
static void arrow_tip(const DsGfx *g, POINT from, POINT to, int r, COLORREF color) {
    double dx = to.x - from.x, dy = to.y - from.y;
    double length = hypot(dx, dy);
    if (length < 2 * r + 4) return;
    dx /= length;
    dy /= length;
    int x = to.x - (int)lround(dx * (r + 2)), y = to.y - (int)lround(dy * (r + 2));
    double size = fmin(sc(g, 7), (length - 2 * r - 4) * .35);
    for (int sign = -1; sign <= 1; sign += 2)
        draw_line(g->dc, x, y, x - (int)lround(size * (dx + sign * dy * .65)),
                  y - (int)lround(size * (dy - sign * dx * .65)), color, 2);
}

static void map_node(const DsGfx *g, POINT center, int r, bool hub, COLORREF fill, COLORREF edge, int weight) {
    int x = center.x, y = center.y;
    if (!hub) {
        draw_rect(g->dc, x - r, y - r, x + r, y + r, fill);
        draw_frame(g->dc, x - r, y - r, x + r, y + r, edge, weight);
        return;
    }
    POINT corners[] = {{x, y - r}, {x + r, y}, {x, y + r}, {x - r, y}};
    HPEN pen = CreatePen(PS_SOLID, weight, edge);
    HBRUSH brush = CreateSolidBrush(fill);
    HGDIOBJ old_pen = SelectObject(g->dc, pen), old_brush = SelectObject(g->dc, brush);
    Polygon(g->dc, corners, 4);
    SelectObject(g->dc, old_pen);
    SelectObject(g->dc, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);
}

static void draw_survey(DsHudApp *app, const DsGfx *g, int left, int top, int right, int bottom) {
    const DsWorld *w = &app->world;
    const DsTheme *th = g->th;
    const DsSiteRec *site = w->cur_site;
    uint16_t floor_id = app->browsing ? app->map_level : w->cur_level->level_id;
    uint64_t seen = ds_world_visited(w, floor_id);
    if (!seen) return;
    const DsLevelRec *floor_rec = &w->planet.levels[site->first_level + floor_id];
    unsigned n = floor_rec->space_count;
    if (!n || n > 64) return;
    unsigned selected = app->browsing ? app->map_room : w->cur_space->space_id;
    if (selected >= n || !(seen & (UINT64_C(1) << selected))) {
        selected = 0;
        while (selected < n && !(seen & (UINT64_C(1) << selected))) ++selected;
        if (selected == n) return;
    }
    int pad = sc(g, 8), l = left + pad, r = right - pad, t = top + pad, b = bottom - pad;
    int width = r - l, height = b - t;
    int bar = sc(g, 28), line = sc(g, 23);
    if (height < bar + line + sc(g, 24) || width < sc(g, 100)) return;
    char text[192];
    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
    int x = l;
    for (uint16_t level = 0; level < site->level_count; ++level) {
        int end = x + sc(g, 54);
        if (end > r) break;
        bool known = ds_world_visited(w, level) != 0, active = level == floor_id;
        snprintf(text, sizeof(text), "L%u", level);
        draw_rect(g->dc, x, t, end, t + bar, active ? th->tab_act : known ? th->bg : th->ribbon);
        draw_frame(g->dc, x, t, end, t + bar, active ? th->accent : known ? th->ok : th->border, active ? 2 : 1);
        draw_text_u8(g->dc, g->f_caps,
                     active  ? th->accent
                     : known ? th->ok
                             : th->muted,
                     x, t, end, t + bar, fmt | DT_CENTER, text);
        if (known) add_hit(app, x, t, end, t + bar, DS_HIT_MAP_LEVEL, 0, level);
        x = end + pad;
    }
    unsigned count = 0;
    for (unsigned i = 0; i < n; ++i)
        if (seen & (UINT64_C(1) << i)) ++count;
    snprintf(text, sizeof(text), "%u / %u visited    ·    Party at L%u / S%u", count, n, w->cur_level->level_id,
             w->cur_space->space_id);
    int key_end = r - measure_text_w(g->dc, g->f_caps, text) - pad;
    const char *key = "↔ Two-way   → One-way   ? Unseen";
    if (key_end - x >= measure_text_w(g->dc, g->f_caps, key))
        draw_text_u8(g->dc, g->f_caps, th->muted, x, t, key_end, t + bar, fmt, key);
    draw_text_u8(g->dc, g->f_caps, th->ink, x, t, r, t + bar, fmt | DT_RIGHT, text);
    t += bar + pad;
    uint8_t cells[64];
    int cols = (int)ds_floor_plan(floor_rec, cells);
    if (!cols) {
        cols = ((int)n + 2) / 3;
        for (unsigned i = 0; i < n; ++i) cells[i] = (uint8_t)i;
    }
    int rows = ((int)n + cols - 1) / cols;
    int cell = width / cols, pitch = (b - t - line - pad) / rows;
    if (pitch > sc(g, 63)) pitch = sc(g, 63);
    int radius = (int)fmin(sc(g, 19), fmin(cell * .31, pitch * .3));
    if (radius < 3) return;
    POINT centers[64];
    for (unsigned i = 0; i < n; ++i) {
        int row = cells[i] / cols, col = cells[i] % cols;
        centers[i] = (POINT){l + width / 2 - cols * cell / 2 + col * cell + cell / 2, t + row * pitch + pitch / 2};
    }
    const DsSiteIndex *range = &w->planet.index[site->site_id];
    uint32_t preview = UINT32_MAX;
    if (floor_id == w->cur_level->level_id) {
        for (unsigned i = 0; i < w->exit_count; ++i)
            if (is_hot(app, DS_HIT_EXIT, i)) preview = w->exits[i].link_id;
    }
    uint64_t frontier = 0;
    unsigned links = 0;
    char passages[4][64] = {0};
    for (uint32_t k = range->links; k < range->mechs; ++k) {
        const DsLinkRec *e = &w->planet.links[w->planet.refs[k]];
        if (e->from_site != site->site_id || e->to_site != site->site_id || e->to_body_id != DS_NONE_U16 ||
            e->from_level != floor_id || e->to_level != floor_id || e->from_space >= n || e->to_space >= n)
            continue;
        uint64_t src = UINT64_C(1) << e->from_space, dst = UINT64_C(1) << e->to_space;
        bool two_way = e->back_way != 0xff;
        if (!(seen & src) && (!two_way || !(seen & dst))) continue;
        bool known = (seen & src) && (seen & dst);
        frontier |= (src | dst) & ~seen;
        POINT a = centers[e->from_space], z = centers[e->to_space];
        uint8_t state = ds_world_link_state(w, e);
        bool closed = state == 1 || state == 2;
        bool hot = preview == e->link_id;
        COLORREF color = hot || closed || !two_way ? th->accent : known ? th->water : th->muted;
        if (!known && !hot && !closed) {
            int parts = a.x == z.x ? 16 : 24;
            for (int d = 0; d < parts; d += 2)
                draw_line(g->dc, a.x + (z.x - a.x) * d / parts, a.y + (z.y - a.y) * d / parts,
                          a.x + (z.x - a.x) * (d + 1) / parts, a.y + (z.y - a.y) * (d + 1) / parts, color, 1);
        } else
            draw_line(g->dc, a.x, a.y, z.x, z.y, color, hot ? 4 : 2);
        if (closed) {
            int mx = (a.x + z.x) / 2, my = (a.y + z.y) / 2, s = sc(g, 4);
            draw_line(g->dc, mx - s, my - s, mx + s, my + s, color, 2);
            draw_line(g->dc, mx - s, my + s, mx + s, my - s, color, 2);
        } else {
            arrow_tip(g, a, z, radius, color);
            if (two_way) arrow_tip(g, z, a, radius, color);
        }
        bool forward = e->from_space == selected;
        if (!forward && e->to_space != selected) continue;
        if (links < 4) {
            unsigned dir = forward ? e->way : (e->way + 2u) % 4;
            char other[16] = "?";
            if (known) snprintf(other, sizeof(other), "S%u", forward ? e->to_space : e->from_space);
            snprintf(passages[links], sizeof(passages[links]), "%s  %s  %s   ·   %u sq%s", g_way_names[dir % 7],
                     closed                 ? "×"
                     : !two_way && !forward ? "←"
                     : two_way              ? "↔"
                                            : "→",
                     other, e->squares,
                     closed     ? "  Closed"
                     : !two_way ? "  One-way"
                                : "");
        }
        ++links;
    }
    HFONT small = radius < sc(g, 10) ? make_font(L"Segoe UI", radius + 4, FW_SEMIBOLD) : NULL;
    for (unsigned i = 0; i < n; ++i) {
        POINT c = centers[i];
        if (frontier & (UINT64_C(1) << i)) {
            draw_rect(g->dc, c.x - radius, c.y - radius, c.x + radius + 1, c.y + radius + 1, th->bg_alt);
            draw_text_u8(g->dc, small ? small : g->f_h2, th->muted, c.x - radius, c.y - radius, c.x + radius,
                         c.y + radius, fmt | DT_CENTER, "?");
            continue;
        }
        if (!(seen & (UINT64_C(1) << i))) continue;
        bool here = floor_id == w->cur_level->level_id && i == w->cur_space->space_id;
        bool hub = w->planet.spaces[floor_rec->first_space + i].space_kind == DS_SPACE_HUB;
        COLORREF color = here ? th->accent : i == selected ? th->water : th->ink;
        map_node(g, c, radius, hub,
                 here            ? th->tab_act
                 : i == selected ? th->water_fill
                                 : th->bg,
                 color, here || i == selected ? 2 : 1);
        snprintf(text, sizeof(text), "%u", i);
        draw_text_u8(g->dc, small ? small : g->f_caps, color, c.x - radius, c.y - radius, c.x + radius,
                     c.y + radius, fmt | DT_CENTER, text);
        add_hit(app, c.x - radius, c.y - radius, c.x + radius, c.y + radius, DS_HIT_MAP_ROOM, (uint8_t)i, floor_id);
    }
    if (small) DeleteObject(small);
    t += rows * pitch + pad / 2;
    const DsSpaceRec *room = &w->planet.spaces[floor_rec->first_space + selected];
    char name[64];
    ds_world_space_label(w, room, name, sizeof(name));
    bool here = floor_id == w->cur_level->level_id && selected == w->cur_space->space_id;
    snprintf(text, sizeof(text), "L%u / S%u   %s%s   ·   %u known passage%s%s", floor_id, selected, name,
             room->space_kind == DS_SPACE_HUB ? " (hub)" : "", links, links == 1 ? "" : "s",
             here ? "   ·   Party here" : "");
    draw_rect(g->dc, l, t, r, t + line, th->ribbon);
    draw_text_u8(g->dc, g->f_caps, th->ink, l + pad, t, r - pad, t + line, fmt, text);
    t += line + pad;
    if (w->vm.actor_count > DS_PARTY_SIZE && t + line <= b) {
        const DsHeroState *foe = &w->vm.actors[DS_PARTY_SIZE].base;
        bool pair = w->vm.actor_count > DS_PARTY_SIZE + 1;
        snprintf(text, sizeof(text), "%s%s%s   ·   %s at S%u   ·   E for details", foe->name, pair ? " and " : "",
                 pair ? w->vm.actors[DS_PARTY_SIZE + 1].base.name : "", ds_party_threat(w) ? "Threat" : "Way clear",
                 w->cur_space->space_id);
        draw_text_u8(g->dc, g->f_caps, th->accent, l, t, r, t + line, fmt, text);
        t += line;
    }
    if (!app->browsing) {
        draw_bearings(app, g, l, t, r, b);
        return;
    }
    if (t + line > b) return;
    snprintf(text, sizeof(text), "%u × %u squares   ·   Tech %u   ·   M returns to party", room->width, room->depth,
             room->tech_tier);
    draw_text_u8(g->dc, g->f_caps, th->muted, l, t, r, t + line, fmt, text);
    t += line;
    for (unsigned j = 0; j < links && j < 4; ++j) {
        int y = t + (j / 2) * line, col = l + (j % 2) * width / 2;
        if (y + line <= b)
            draw_text_u8(g->dc, g->f_body, th->ink, col, y, col + width / 2 - pad, y + line, fmt, passages[j]);
    }
}
