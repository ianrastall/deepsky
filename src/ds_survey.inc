/* Map browsing is independent of the camera and of the live route list. */
static int plan_min(int a, int b) {
    return a < b ? a : b;
}
static int plan_max(int a, int b) {
    return a > b ? a : b;
}

static void facing_pointer(const DsGfx *g, int x, int y, int radius, unsigned facing, COLORREF color) {
    int dx = grid_dx[facing & 3], dy = grid_dy[facing & 3];
    draw_line(g->dc, x - dx * radius / 2, y - dy * radius / 2, x + dx * radius, y + dy * radius, color, 2);
    for (int side = -1; side <= 1; side += 2)
        draw_line(g->dc, x + dx * radius, y + dy * radius, x + side * dy * radius / 2, y - side * dx * radius / 2,
                  color, 2);
}

static void map_compass(const DsGfx *g, int x, int y, unsigned facing) {
    static const char *directions[] = {"N", "E", "S", "W"};
    facing &= 3;
    int arm = sc(g, 22), text = sc(g, 34), box = sc(g, 9), inset = sc(g, 8);
    COLORREF bearing_color = ds_cardinal_color(facing, g->dark_mode);
    for (unsigned i = 0; i < 4; ++i) {
        unsigned next = (i + 1) & 3;
        int dx = grid_dx[i], dy = grid_dy[i], sx = grid_dx[next], sy = grid_dy[next];
        int ax = x + dx * arm, ay = y + dy * arm;
        int bx = x + (dx + sx) * inset, by = y + (dy + sy) * inset;
        draw_line(g->dc, ax, ay, bx, by, g->th->muted, 1);
        draw_line(g->dc, bx, by, x + sx * arm, y + sy * arm, g->th->muted, 1);
        int tx = x + dx * text, ty = y + dy * text;
        draw_text_u8(g->dc, g->f_table_head, ds_cardinal_color(i, g->dark_mode), tx - box, ty - box, tx + box,
                     ty + box, DT_SINGLELINE | DT_CENTER | DT_VCENTER, directions[i]);
        if (i == facing)
            draw_line(g->dc, tx - box, ty + box, tx + box, ty + box, bearing_color, 2);
    }
    facing_pointer(g, x, y, arm - sc(g, 3), facing, bearing_color);
    char label[24];
    snprintf(label, sizeof(label), "Facing %s", g_way_names[facing]);
    draw_text_u8(g->dc, g->f_caps, bearing_color, x - sc(g, 49), y + sc(g, 45), x + sc(g, 49), y + sc(g, 65),
                 DT_SINGLELINE | DT_CENTER | DT_VCENTER, label);
}
static void passage_chevron(const DsGfx *g, POINT from, POINT to, COLORREF color) {
    int dx = to.x - from.x, dy = to.y - from.y;
    float length = hypotf((float)dx, (float)dy);
    if (length < sc(g, 10)) return;
    float ux = dx / length, uy = dy / length;
    int x = (from.x + to.x) / 2, y = (from.y + to.y) / 2, size = sc(g, 6);
    for (int sign = -1; sign <= 1; sign += 2)
        draw_line(g->dc, x, y, x - (int)lroundf(size * (ux + sign * uy)), y - (int)lroundf(size * (uy - sign * ux)),
                  color, 2);
}

static POINT doorway(RECT room, POINT toward) {
    POINT p = {(room.left + room.right) / 2, (room.top + room.bottom) / 2};
    if (abs(toward.x - p.x) > abs(toward.y - p.y))
        p.x = toward.x > p.x ? room.right : room.left;
    else
        p.y = toward.y > p.y ? room.bottom : room.top;
    return p;
}

static void chart_grid(const DsGfx *g, int left, int top, int right, int bottom) {
    COLORREF a=g->th->bg_alt, b=g->th->border;
    COLORREF line=RGB((3*GetRValue(a)+GetRValue(b))/4,(3*GetGValue(a)+GetGValue(b))/4,
                      (3*GetBValue(a)+GetBValue(b))/4);
    int step=sc(g,24);
    for (int x=left+step;x<right;x+=step) draw_line(g->dc,x,top,x,bottom,line,1);
    for (int y=top+step;y<bottom;y+=step) draw_line(g->dc,left,y,right,y,line,1);
}

static void draw_plan_passage(const DsGfx *g, POINT a, POINT b, bool known, bool closed, bool one_way, bool hot,
                              bool arrived) {
    const DsTheme *th = g->th;
    COLORREF color = hot ? th->accent : arrived ? th->water : known ? th->ink : th->muted;
    int half = sc(g, 6);
    bool horizontal = a.y == b.y;
    bool vertical = a.x == b.x;
    if (!vertical && !horizontal) {
        /* Packed custom floors can have passages off the schematic grid. */
        draw_line(g->dc, a.x, a.y, b.x, b.y, color, 1);
    } else if (known) {
        int ox = vertical ? half : 0, oy = horizontal ? half : 0;
        int l = plan_min(a.x, b.x) - ox, r = plan_max(a.x, b.x) + ox;
        int t = plan_min(a.y, b.y) - oy, z = plan_max(a.y, b.y) + oy;
        draw_rect(g->dc, l - 2, t - 2, r + 3, z + 3, hot || arrived ? th->water_fill : th->bg);
        for (int side = -1; side <= 1; side += 2)
            draw_line(g->dc, a.x + side * ox, a.y + side * oy, b.x + side * ox, b.y + side * oy, color, 1);
        POINT ends[]={a,b};
        for (unsigned i=0;i<_countof(ends);++i)
            for (int side=-1;side<=1;side+=2) {
                int x=ends[i].x+side*ox, y=ends[i].y+side*oy;
                draw_line(g->dc,x-(horizontal?3:0),y-(vertical?3:0),x+(horizontal?3:0),y+(vertical?3:0),color,2);
            }
    } else {
        for (int i = 0; i < 8; i += 2)
            draw_line(g->dc, a.x + (b.x - a.x) * i / 8, a.y + (b.y - a.y) * i / 8, a.x + (b.x - a.x) * (i + 1) / 8,
                      a.y + (b.y - a.y) * (i + 1) / 8, color, 1);
    }
    if (closed) {
        int x = (a.x + b.x) / 2, y = (a.y + b.y) / 2, size = sc(g, 4);
        draw_line(g->dc, x - size, y - size, x + size, y + size, th->accent, 2);
        draw_line(g->dc, x - size, y + size, x + size, y - size, th->accent, 2);
    } else if (one_way)
        passage_chevron(g, a, b, th->accent);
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
    int bar = sc(g, 32), line = sc(g, 27);
    if (height < bar + line + sc(g, 24) || width < sc(g, 100)) return;
    char text[192];
    UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS;
    int x = l;
    for (uint16_t level = 0; level < site->level_count; ++level) {
        int end = x + sc(g, 54);
        if (end > r) break;
        bool known = ds_world_visited(w, level) != 0, active = level == floor_id;
        snprintf(text, sizeof(text), "F%u", (unsigned)level + 1u);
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
    snprintf(text, sizeof(text), "↑ N  ·  F%u / R%u facing %s", (unsigned)w->cur_level->level_id + 1u,
             (unsigned)w->cur_space->space_id + 1u,
             g_way_names[app->facing & 3]);
    int key_end = r - measure_text_w(g->dc, g->f_keys, text) - pad;
    const char *key = "→ One-way     × Closed     ? Unseen";
    if (key_end - x >= measure_text_w(g->dc, g->f_keys, key))
        draw_text_u8(g->dc, g->f_keys, th->muted, x, t, key_end, t + bar, fmt, key);
    draw_text_u8(g->dc, g->f_keys, th->ink, x, t, r, t + bar, fmt | DT_RIGHT, text);
    t += bar + pad;
    bool wide=width>=sc(g,910);
    int detail_left=wide ? r-sc(g,315) : l;
    int plan_right=wide ? detail_left-sc(g,18) : r;
    int plan_width=plan_right-l;
    int detail_top=t;
    uint8_t cells[64];
    int cols = (int)ds_floor_plan(floor_rec, cells);
    if (!cols) {
        cols = ((int)n + 2) / 3;
        for (unsigned i = 0; i < n; ++i) cells[i] = (uint8_t)i;
    }
    int rows = ((int)n + cols - 1) / cols;
    int free_height = b - t;
    int detail = wide ? 0 : free_height > sc(g,280) ? line*4+pad : line;
    int pitch=plan_min(sc(g,146),plan_min(plan_width/cols,(free_height-detail-pad)/rows));
    int cell=pitch;
    if (cell < sc(g, 24) || pitch < sc(g, 17)) return;
    int chart_top=t;
    t+=plan_max(0,(free_height-detail-rows*pitch)/2);
    chart_grid(g,l,chart_top,plan_right,wide ? b : t+rows*pitch);
    POINT centers[64];
    RECT rooms[64];
    for (unsigned i = 0; i < n; ++i) {
        int row = cells[i] / cols, col = cells[i] % cols;
        POINT c = {l + plan_width / 2 - cols * cell / 2 + col * cell + cell / 2, t + row * pitch + pitch / 2};
        centers[i] = c;
        const DsSpaceRec *room = &w->planet.spaces[floor_rec->first_space + i];
        int hw = cell * (6 + plan_min(room->width, 5)) / 27, hh = pitch * (6 + plan_min(room->depth, 5)) / 27;
        RECT box = {c.x - hw, c.y - hh, c.x + hw, c.y + hh};
        rooms[i] = box;
        if (!(seen & (UINT64_C(1) << i))) continue;
        bool here = floor_id == w->cur_level->level_id && i == w->cur_space->space_id;
        COLORREF fill = here ? th->tab_act : i == selected ? th->water_fill : th->bg;
        COLORREF wall = here ? th->accent : i == selected ? th->water : th->ink;
        draw_rect(g->dc, box.left, box.top, box.right, box.bottom, fill);
        draw_frame(g->dc, box.left, box.top, box.right, box.bottom, wall, here ? 3 : 2);
        if (room->space_kind == DS_SPACE_HUB && hw > sc(g, 26) && hh > sc(g, 16))
            draw_frame(g->dc, box.left + sc(g, 4), box.top + sc(g, 4), box.right - sc(g, 4), box.bottom - sc(g, 4),
                       wall, 1);
        add_hit(app, box.left, box.top, box.right, box.bottom, DS_HIT_MAP_ROOM, (uint8_t)i, floor_id);
    }
    const DsSiteIndex *range = &w->planet.index[site->site_id];
    uint32_t preview = UINT32_MAX;
    if (floor_id == w->cur_level->level_id) {
        for (unsigned i = 0; i < w->exit_count; ++i)
            if (is_hot(app, DS_HIT_EXIT, i)) preview = w->exits[i].link_id;
    }
    unsigned links = 0;
    bool arrival_visible = false;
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
        POINT a = doorway(rooms[e->from_space], centers[e->to_space]);
        POINT z = doorway(rooms[e->to_space], centers[e->from_space]);
        if (!known) {
            bool from_known=(seen&src)!=0;
            POINT start=from_known ? a : z, stub=from_known ? centers[e->to_space] : centers[e->from_space];
            double length=hypot(stub.x-start.x,stub.y-start.y);
            if (length>sc(g,28)) {
                stub.x=start.x+(LONG)lround((stub.x-start.x)*sc(g,28)/length);
                stub.y=start.y+(LONG)lround((stub.y-start.y)*sc(g,28)/length);
            }
            if (from_known) z=stub;
            else a=stub;
            int mark=sc(g,10);
            draw_text_u8(g->dc,g->f_keys,th->muted,stub.x-mark,stub.y-mark,stub.x+mark,stub.y+mark,
                         fmt|DT_CENTER,"?");
        }
        uint8_t state = ds_world_link_state(w, e);
        bool closed = state == 1 || state == 2;
        bool hot = preview == e->link_id;
        unsigned current = w->cur_space->space_id;
        bool arrived = floor_id == w->cur_level->level_id && app->arrival_link == e->link_id + 1u &&
                       ((e->from_space == app->arrival_room && e->to_space == current) ||
                        (e->to_space == app->arrival_room && e->from_space == current));
        arrival_visible |= arrived && known;
        draw_plan_passage(g, a, z, known, closed, !two_way, hot, arrived);
        bool forward = e->from_space == selected;
        if (!forward && e->to_space != selected) continue;
        if (links < 4) {
            unsigned dir = forward ? e->way : (e->way + 2u) % 4;
            char other[24] = "?";
            if (known)
                snprintf(other, sizeof(other), "F%u / R%u",
                         (unsigned)floor_id + 1u, (unsigned)(forward ? e->to_space : e->from_space) + 1u);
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
    for (unsigned i = 0; i < n; ++i) {
        POINT c = centers[i];
        RECT box = rooms[i];
        if (!(seen & (UINT64_C(1) << i))) continue;
        bool here = floor_id == w->cur_level->level_id && i == w->cur_space->space_id;
        const DsSpaceRec *room = &w->planet.spaces[floor_rec->first_space + i];
        bool hub = room->space_kind == DS_SPACE_HUB;
        COLORREF color = here ? th->accent : i == selected ? th->water : th->ink;
        bool roomy = box.bottom - box.top >= line * 2 && box.right - box.left >= sc(g, 78);
        if (here) {
            int hx=c.x+app->pos_x*(box.right-box.left)/(int)plan_max(1,room->width+1);
            int hy=c.y+app->pos_y*(box.bottom-box.top)/(int)plan_max(1,room->depth+1);
            facing_pointer(g,hx,hy,sc(g,9),app->facing,ds_cardinal_color(app->facing,g->dark_mode));
            if (roomy) {
                snprintf(text, sizeof(text), "F%u / R%u", (unsigned)floor_id + 1u, i + 1u);
                draw_text_u8(g->dc,g->f_caps,color,box.left,box.top,box.right,c.y-sc(g,11),
                             fmt|DT_CENTER,text);
            }
            continue;
        }
        bool full_code = (box.right - box.left) >= sc(g, 58);
        if (full_code) snprintf(text, sizeof(text), "F%u / R%u", (unsigned)floor_id + 1u, i + 1u);
        else           snprintf(text, sizeof(text), "R%u", i + 1u);
        if (hub && roomy) {
            draw_text_u8(g->dc, g->f_body_bold, color, box.left, c.y - line, box.right, c.y, fmt | DT_CENTER, text);
            draw_text_u8(g->dc, g->f_caps, color, box.left, c.y, box.right, c.y + line, fmt | DT_CENTER, "Hub");
        } else {
            draw_text_u8(g->dc, roomy ? g->f_body_bold : g->f_caps, color, box.left, box.top,
                         box.right, box.bottom, fmt | DT_CENTER, text);
        }
    }
    t = wide ? detail_top+sc(g,8) : t+rows*pitch+pad/2;
    const DsSpaceRec *room = &w->planet.spaces[floor_rec->first_space + selected];
    char name[64];
    ds_world_space_label(w, room, name, sizeof(name));
    bool here = floor_id == w->cur_level->level_id && selected == w->cur_space->space_id;
    snprintf(text, sizeof(text), "%s%s   ·   %u known passage%s%s", name,
             room->space_kind == DS_SPACE_HUB ? " (Hub)" : "", links, links == 1 ? "" : "s",
             here ? "   ·   Party here" : "");
    if (wide) {
        draw_line(g->dc,detail_left-pad,detail_top,detail_left-pad,b,th->border,1);
        l=detail_left;
        draw_text_u8(g->dc,g->f_h2,th->ink,l,t,r,t+line,fmt,name);
        t+=line;
        snprintf(text,sizeof(text),"%s%u passage%s%s",
                 room->space_kind == DS_SPACE_HUB ? "Hub   ·   " : "",
                 links,links==1 ? "" : "s",here ? "   ·   Party here" : "");
    }
    draw_rect(g->dc, l, t, r, t + line, th->ribbon);
    draw_text_u8(g->dc, g->f_caps, th->ink, l + pad, t, r - pad, t + line, fmt, text);
    t += line + pad;
    if (w->vm.actor_count > DS_PARTY_SIZE && t + line <= b) {
        const DsHeroState *foe = &w->vm.actors[DS_PARTY_SIZE].base;
        bool pair = w->vm.actor_count > DS_PARTY_SIZE + 1;
        snprintf(text, sizeof(text), "%s%s%s   ·   %s at %s   ·   E for details", foe->name, pair ? " and " : "",
                 pair ? w->vm.actors[DS_PARTY_SIZE + 1].base.name : "", ds_party_threat(w) ? "Threat" : "Way clear",
                 w->space_name);
        draw_text_u8(g->dc, g->f_caps, th->accent, l, t, r, t + line, fmt, text);
        t += line;
    }
    if (t + line > b) return;
    if (here && arrival_visible)
        snprintf(text,sizeof(text),"Entered from F%u / R%u   ·   %u/%u rooms visited",
                 (unsigned)floor_id + 1u, (unsigned)app->arrival_room + 1u, count, n);
    else
        snprintf(text,sizeof(text),"%u × %u squares   ·   %u/%u rooms visited",room->width,room->depth,count,n);
    draw_text_u8(g->dc, g->f_caps, th->muted, l, t, r, t + line, fmt, text);
    t += line;
    for (unsigned j = 0; j < links && j < 4; ++j) {
        int y=t+(wide ? j : j/2)*line, col=wide ? l : l+(j%2)*width/2;
        if (y + line <= b)
            draw_text_u8(g->dc,g->f_table,th->ink,col,y,wide?r:col+width/2-pad,y+line,fmt,passages[j]);
    }
}
