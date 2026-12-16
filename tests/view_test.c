/* Standalone offscreen GDI smoke test. Optional -plates writes sample bitmaps. */
/* Compile the HUD here to exercise its private paint and hit-testing functions
 * without creating a desktop window or exporting a test-only public API. */
#include "ds_hud_win32.c"
#include "ds_room3d.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static DsWinState st;
static int zoom = 100;

static uint64_t render(const char *path, int width, int height, unsigned face, int step, bool dark) {
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    HDC dc = CreateCompatibleDC(NULL);
    void *pixels;
    HBITMAP bmp = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    assert(dc && bmp);
    HGDIOBJ old = SelectObject(dc, bmp);
    RECT area = {0, 0, width, height};
    if (face < 4) {
        int x = face == 1 ? -step : face == 3 ? step : 0;
        int y = face == 0 ? step : face == 2 ? -step : 0;
        assert(ds_wireframe_draw(dc, area, &st.app.world, face, x,y, dark));
    } else {
        st.gfx.dc = dc;
        st.gfx.dark_mode = dark;
        gfx_rebuild_fonts(&st.gfx, 96, zoom);
        paint_hud(&st.app, &st.gfx, width, height);
        if (dark && st.app.book_side==DS_BOOK_ARCHIVE && st.app.right_page==DS_RPAGE_CHAR &&
            st.app.rail_sec[DS_RPAGE_CHAR]==1) {
            /* Sample the right margin of the skill list, beyond its text. */
            bool base = false, stripe = false;
            for (int y = height / 2; y < height - 180; ++y) {
                COLORREF value = GetPixel(dc, width - 25, y);
                if (value == st.gfx.th->bg) base = true;
                if (value == st.gfx.th->row_alt) stripe = true;
            }
            assert(base && stripe);
        }
        gfx_free_fonts(&st.gfx);
    }
    GdiFlush();
    DWORD size = (DWORD)(width * height * 4);
    if (path) {
        BITMAPFILEHEADER header = {0};
        header.bfType = 0x4D42;
        header.bfOffBits = sizeof(header) + sizeof(info.bmiHeader);
        header.bfSize = header.bfOffBits + size;
        FILE *out = fopen(path, "wb");
        assert(out);
        fwrite(&header, sizeof(header), 1, out);
        fwrite(&info.bmiHeader, sizeof(info.bmiHeader), 1, out);
        fwrite(pixels, size, 1, out);
        fclose(out);
    }
    uint64_t result = ds_hash64(pixels, size, 0);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    return result;
}

static void test_raylib(const DsWorld *world) {
    enum { WIDTH = 640, HEIGHT = 360 };
    HDC dc = CreateCompatibleDC(NULL);
    BITMAPINFO info = {0};
    info.bmiHeader = (BITMAPINFOHEADER){.biSize = sizeof(BITMAPINFOHEADER),
                                        .biWidth = WIDTH,
                                        .biHeight = -HEIGHT,
                                        .biPlanes = 1,
                                        .biBitCount = 32};
    void *bits = NULL;
    HBITMAP image = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    assert(dc && image && bits);
    HGDIOBJ old = SelectObject(dc, image);
    RECT view = {0, 0, WIDTH, HEIGHT};
    DsViewAnchors anchors;
    for (unsigned facing = 0; facing < 4; ++facing) {
        POINT preview = {0};
        for (int dark = 0; dark < 2; ++dark) {
            assert(ds_room3d_draw(dc, view, world, facing, 0, 0, dark != 0, &anchors, UINT_MAX, 0));
            if (facing == 1) {
                POINT exit = anchors.exits[0];
                assert(exit.x > 0 && exit.y > 0);
                assert(!dark || (exit.x == preview.x && exit.y == preview.y));
                preview = exit;
            }
            COLORREF trim = ds_cardinal_color(facing, dark != 0);
            uint32_t rgb = ((uint32_t)GetRValue(trim) << 16) | ((uint32_t)GetGValue(trim) << 8) | GetBValue(trim);
            const uint32_t *pixels = bits;
            unsigned count = 0;
            GdiFlush();
            for (unsigned i = 0; i < WIDTH * HEIGHT; ++i)
                count += (pixels[i] & 0xffffff) == rgb;
            assert(count > 100);
        }
    }
    SelectObject(dc, old);
    DeleteObject(image);
    DeleteDC(dc);
}

static void check_book_fonts(void) {
    assert(register_book_fonts()==DS_FONT_CINZEL-DS_FONT_BOOK+1);
    HDC dc=CreateCompatibleDC(NULL);
    assert(dc);
    DsGfx fonts={0};
    gfx_rebuild_fonts(&fonts,96,100);
    HFONT samples[]={fonts.f_brand,fonts.f_title,fonts.f_body,fonts.f_italic,fonts.f_table,fonts.f_table_head};
    const wchar_t *names[]={L"Nodesto Caps Condensed",L"Mr Eaves SC Remake Medium",L"Bookinsanity Remake",
                            L"Bookinsanity Remake",L"Scaly Sans Remake",L"Cinzel"};
    for (unsigned i=0;i<_countof(samples);++i) {
        wchar_t actual[LF_FACESIZE]={0};
        HGDIOBJ old=SelectObject(dc,samples[i]);
        assert(GetTextFaceW(dc,_countof(actual),actual)>0);
        if (_wcsicmp(actual,names[i])) fwprintf(stderr,L"Expected %ls, selected %ls\n",names[i],actual);
        assert(!_wcsicmp(actual,names[i]));
        SelectObject(dc,old);
    }
    gfx_free_fonts(&fonts);
    DeleteDC(dc);
}

static void click_target(uint8_t kind, unsigned param) {
    for (uint32_t i = 0; i < st.app.hit_count; ++i) {
        const DsHitRect *h = &st.app.hits[i];
        if (h->kind == kind && h->param0 == param) {
            handle_click(&st.app, (h->left + h->right) / 2, (h->top + h->bottom) / 2);
            return;
        }
    }
    fprintf(stderr, "[click_target] missing kind=%u param=%u left_tab=%u book_side=%u hits=%u\n", (unsigned)kind, param, (unsigned)st.app.left_tab, (unsigned)st.app.book_side, (unsigned)st.app.hit_count);
    assert(0 && "Expected HUD target missing");
}

static unsigned section_hits(uint8_t kind) {
    unsigned count=0;
    for (unsigned i=0;i<st.app.hit_count;++i) count+=st.app.hits[i].kind==kind;
    return count;
}

static void click_atlas(uint8_t kind,uint32_t id) {
    for (unsigned i=0;i<st.app.hit_count;++i) {
        const DsHitRect *h=&st.app.hits[i];
        if (h->kind==kind && (((uint32_t)h->param0<<16)|h->param1)==id) {
            handle_click(&st.app,(h->left+h->right)/2,(h->top+h->bottom)/2);
            return;
        }
    }
    assert(0 && "Atlas location missing");
}

static void check_choices(const char *path, int width, int height, int percent) {
    zoom=percent;
    render(path,width,height,4,0,percent>100);
    zoom=100;
    unsigned actions=0,routes=0;
    for (uint32_t i=0;i<st.app.hit_count;++i) {
        const DsHitRect *h=&st.app.hits[i];
        if (h->kind==DS_HIT_ACTION) actions |= 1u<<h->param0;
        else if (h->kind==DS_HIT_EXIT) routes |= 1u<<h->param0;
        else continue;
        assert(h->top>0 && h->bottom<=height && h->left>=0 && h->right<=width);
        assert(h->right>width/2);
        assert(hit_at(&st.app,(h->left+h->right)/2,(h->top+h->bottom)/2)==h);
    }
    if (st.app.left_tab==DS_LTAB_GOALS) assert(actions==15 && !routes);
    else assert(!actions && routes && !section_hits(DS_HIT_REFUEL));
}

static void test_hud(bool save) {
    DsHudApp *app = &st.app;
    DsWorld *w = &app->world;
    app->left_tab = DS_LTAB_VIEW;
    app->book_side = DS_BOOK_ACTION;
    app->zoom_tier = 6;
    app->right_page = DS_RPAGE_MAP;
    app->left_tab = DS_LTAB_GOALS;
    welcome(app);
    check_choices(save ? "compact.bmp" : NULL, 1120, 614, 100);
    zoom=160;
    render(NULL,1120,614,4,0,false);
    assert(app->scroll_max>0);
    scroll_rows(app,100);
    render(NULL,1120,614,4,0,false);
    bool last_goal=false;
    for (unsigned i=0;i<app->hit_count;++i)
        last_goal |= app->hits[i].kind==DS_HIT_ACTION && app->hits[i].param0==DS_GOAL_COUNT-1;
    assert(last_goal);
    app->scroll=0;
    zoom=100;
    app->left_tab = DS_LTAB_WAYS;
    check_choices(save ? "zoom.bmp" : NULL, 1360, 822, 160);
    check_choices(save ? "laptop.bmp" : NULL, 1536, 850, 125);
    app->right_page = DS_RPAGE_CHAR;
    app->book_side = DS_BOOK_ARCHIVE;
    app->rail_sec[DS_RPAGE_CHAR] = 1;
    app->left_tab = DS_LTAB_WAYS;
    render(save ? "tables.bmp" : NULL, 1360, 822, 4, 0, true);
    uint64_t start = render(NULL, 1120, 534, 4, 0, true);
    assert(app->scroll_max > 0);
    scroll_rows(app, 100);
    assert(app->scroll == app->scroll_max);
    assert(start != render(NULL, 1120, 534, 4, 0, true));
    scroll_rows(app, -100);
    assert(start == render(NULL, 1120, 534, 4, 0, true));
    app->left_tab = DS_LTAB_VIEW;
    app->book_side = DS_BOOK_ACTION;
    app->right_page = DS_RPAGE_MAP;
    render(save ? "hud.bmp" : NULL,1360,822,4,0,false);
    assert(section_hits(DS_HIT_VIEW_BEARING) == 4);
    DsHitRect preview={0};
    for (unsigned i=0;i<app->hit_count;++i)
        if (app->hits[i].kind==DS_HIT_VIEW_BEARING && app->hits[i].param0!=app->facing)
            preview=app->hits[i];
    uint64_t room_rng=w->vm.rng_state, room_ticks=w->vm.world_ticks;
    if (preview.kind == DS_HIT_VIEW_BEARING) {
        assert(preview.kind==DS_HIT_VIEW_BEARING && preview.param0!=app->facing);
        handle_click(app,(preview.left+preview.right)/2,(preview.top+preview.bottom)/2);
        assert(app->walk.active && app->walk.exit_id==UINT8_MAX);
        advance_walk(app,app->walk.start+app->walk.turn_ms/2);
        assert(camera_bearing(app)!=app->facing && camera_bearing(app)!=preview.param0);
        render(save ? "looking-around.bmp" : NULL,1360,822,4,0,false);
        advance_walk(app,UINT64_MAX);
        assert(app->facing==preview.param0 && w->vm.rng_state==room_rng && w->vm.world_ticks==room_ticks);
        render(NULL,1360,822,4,0,false);
    }
    click_target(DS_HIT_EXPAND, 0);
    assert(app->expanded);
    render(save ? "expand.bmp" : NULL, 1440, 860, 4, 0, true);
    click_target(DS_HIT_EXPAND, 0);
    assert(!app->expanded);
    render(NULL, 1360, 822, 4, 0, false);
    app->facing = 1;
    uint64_t east = render(NULL, 1360, 822, 4, 0, false);
    app->hover_kind = DS_HIT_EXIT;
    app->hover_param = 0;
    assert(east != render(save ? "hover.bmp" : NULL, 1360, 822, 4, 0, false));
    w->vm.rng_state = 0;
    click_target(DS_HIT_EXIT, 0);
    assert(app->walk.active && app->walk.turn_ms == 0 && !app->walk.quarters);
    advance_walk(app, app->walk.start + 455);
    assert(w->vm.party_coord.space_id == 0);
    render(save ? "approach.bmp" : NULL, 1360, 822, 4, 0, false);
    advance_walk(app, app->walk.start + APPROACH_MS);
    assert(w->vm.party_coord.space_id == 1);
    assert(app->arrival_link==1 && app->arrival_room==0);
    render(save ? "room-clue.bmp" : NULL,1360,822,4,0,false);
    assert(w->clue_prose[0] && section_hits(DS_HIT_ROOM_NOTES));
    room_rng=w->vm.rng_state;
    room_ticks=w->vm.world_ticks;
    click_target(DS_HIT_ROOM_NOTES,1);
    assert(app->left_tab==DS_LTAB_SCENE && app->action_section[DS_LTAB_SCENE]==1);
    assert(w->vm.rng_state==room_rng && w->vm.world_ticks==room_ticks);
    app->facing = 0;
    app->left_tab = DS_LTAB_GOALS;
    uint64_t before = render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_ACTION, 0);
    assert(w->vm.mech_state_count && render(NULL, 1360, 822, 4, 0, false) != before);
    click_target(DS_HIT_ACTION, 2);
    assert(app->left_tab == DS_LTAB_SCENE && strstr(app->banner_note, "Still needed"));
    assert(!ds_world_lock_attempts(w, w->cur_lock->lock_id));
    render(save ? "lock.bmp" : NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_ARCHIVE_PAGE,2);
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_HERO, 3);
    assert(app->right_page == DS_RPAGE_CHAR && app->viewed_hero == 3);
    assert(choice_key(app, VK_NUMPAD1, false, false) && strstr(app->banner_note, "Vera"));
    assert(app->viewed_hero == 3);
    app->left_tab = DS_LTAB_VIEW;
    assert(ds_world_enter(w, 0, 20, 0, 0));
    welcome(app);
    render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_LEFT_PAGE, 2);
    render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_LEFT_TAB, DS_LTAB_PORT);
    assert(!ds_world_at_port(w));
    render(save ? "port.bmp" : NULL, 1360, 822, 4, 0, true);
    click_target(DS_HIT_PORT, 0);
    assert(ds_world_at_port(w));
    app->right_page = DS_RPAGE_MAP;
    app->book_side = DS_BOOK_ARCHIVE;
    app->facing = 0;
    app->zoom_tier = 0;
    render(save ? "orbits.bmp" : NULL, 1360, 822, 4, 0, false);
    w->vm.vessel.fuel = 80;
    w->vm.currency[0] = 412;
    app->book_side = DS_BOOK_ACTION;
    app->left_tab = DS_LTAB_PORT;
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_REFUEL, 0);
    assert(app->pending == DS_HIT_REFUEL && w->vm.vessel.fuel == 80);
    render(save ? "confirm.bmp" : NULL, 1280,720,4,0,false);
    click_target(DS_HIT_CANCEL, 0);
    assert(w->vm.currency[0] == 412 && !app->pending);
    render(NULL, 1280,720,4,0,false);
    click_target(DS_HIT_REFUEL, 0);
    render(NULL, 1280,720,4,0,false);
    click_target(DS_HIT_CONFIRM, 0);
    assert(app->left_tab == DS_LTAB_PORT && app->right_page == DS_RPAGE_MAP);
    assert(w->vm.vessel.fuel == 100 && w->vm.currency[0] == 392);
    app->book_side=DS_BOOK_ARCHIVE;
    app->right_page=DS_RPAGE_HULL;
    render(save ? "hull.bmp" : NULL, 1280, 720, 4, 0, false);
}

static void test_page_tabs(void) {
    DsHudApp *app=&st.app;
    app->book_side=DS_BOOK_ACTION;
    app->left_tab=DS_LTAB_VIEW;
    app->right_page=DS_RPAGE_MAP;
    uint64_t ticks=app->world.vm.world_ticks,rng=app->world.vm.rng_state;
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_LEFT_PAGE,1);
    assert(app->book_side==DS_BOOK_ACTION && app->left_tab==DS_LTAB_GOALS);
    render(NULL,1360,822,4,0,false);
    assert(section_hits(DS_HIT_ACTION)==4 && !section_hits(DS_HIT_RIGHT_PAGE) && !section_hits(DS_HIT_EXIT));
    click_target(DS_HIT_LEFT_TAB,DS_LTAB_EXHIBIT);
    render(NULL,1360,822,4,0,false);
    assert(section_hits(DS_HIT_ACTION_SECTION)==3 && !section_hits(DS_HIT_ACTION));
    click_target(DS_HIT_ACTION_SECTION,1);
    assert(app->action_section[DS_LTAB_EXHIBIT]==1);
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_ARCHIVE_PAGE,2);
    assert(app->book_side==DS_BOOK_ARCHIVE && app->right_page==DS_RPAGE_CHAR);
    render(NULL,1360,822,4,0,false);
    assert(section_hits(DS_HIT_HERO)==5 && section_hits(DS_HIT_RAIL_SEC)==5 && !section_hits(DS_HIT_LEFT_TAB));
    click_target(DS_HIT_RIGHT_PAGE,DS_RPAGE_HULL);
    render(NULL,1360,822,4,0,false);
    assert(!section_hits(DS_HIT_HERO) && !section_hits(DS_HIT_RAIL_SEC));
    click_target(DS_HIT_LEFT_PAGE,0);
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_LEFT_PAGE,1);
    assert(app->left_tab==DS_LTAB_EXHIBIT && app->action_section[DS_LTAB_EXHIBIT]==1);
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_LEFT_PAGE,2);
    assert(app->book_side==DS_BOOK_ACTION && app->left_tab==DS_LTAB_WAYS);
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_ACTION_SECTION,2);
    assert(app->action_section[DS_LTAB_WAYS]==2);
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_ARCHIVE_PAGE,2);
    assert(app->book_side==DS_BOOK_ARCHIVE && app->right_page==DS_RPAGE_HULL);
    cycle_book(app,false,-1);
    assert(app->book_side==DS_BOOK_ARCHIVE && app->right_page==DS_RPAGE_CHAR);
    unsigned view=app->rail_sec[DS_RPAGE_CHAR];
    cycle_view(app,1);
    assert(app->right_page==DS_RPAGE_CHAR && app->rail_sec[DS_RPAGE_CHAR]==(view+1)%5);
    cycle_book(app,true,1);
    assert(app->book_side==DS_BOOK_ACTION && app->left_tab==DS_LTAB_VIEW);
    assert(app->world.vm.world_ticks==ticks && app->world.vm.rng_state==rng);
}

static void test_keys(bool save) {
    DsHudApp *app = &st.app;
    DsWorld *w = &app->world;
    assert(ds_world_enter(w, 0, 0, 0, 0));
    app->left_tab = DS_LTAB_VIEW;
    app->right_page = DS_RPAGE_MAP;
    app->facing = 0;
    assert(choice_key(app, VK_TAB, true, false) && app->focus_kind == DS_HIT_REFUEL);
    for (unsigned i = 0; i < 5; ++i) assert(choice_key(app, VK_TAB, false, false));
    assert(app->focus_kind == DS_HIT_EXIT && app->focus_param == 0);
    w->vm.rng_state = 0;
    uint64_t ticks = w->vm.world_ticks;
    unsigned cost = w->exits[0].travel_ticks;
    assert(choice_key(app, VK_RETURN, false, false));
    assert(app->walk.active && app->walk.quarters == 1);
    advance_walk(app, app->walk.start + app->walk.turn_ms / 2);
    uint64_t turn = render(save ? "turn.bmp" : NULL, 1360, 822, 4, 0, false);
    advance_walk(app, app->walk.start + app->walk.turn_ms);
    assert(render(NULL, 1360, 822, 4, 0, false) != turn);
    assert(w->vm.world_ticks == ticks && app->facing == 0);
    advance_walk(app, UINT64_MAX);
    advance_walk(app, UINT64_MAX);
    assert(w->vm.party_coord.space_id == 1 && app->facing == 1 && w->vm.world_ticks == ticks + cost);
    assert(choice_key(app, VK_NUMPAD5, false, true) && !app->walk.active);
    assert(choice_key(app, VK_NUMPAD5, false, false) && app->walk.quarters == 2);
    advance_walk(app, UINT64_MAX);
    assert(w->vm.party_coord.space_id == 0 && app->facing == 3);
    app->facing = 2;
    w->vm.rng_state = 0;
    assert(choice_key(app, '5', false, false) && app->walk.quarters == -1);
    advance_walk(app, UINT64_MAX);
    assert(w->vm.party_coord.space_id == 1 && app->facing == 1);
    w->exits[0].state = 1;
    assert(choice_key(app, '5', false, false) && !app->walk.active && w->vm.party_coord.space_id == 1);
}

static void test_survey(bool save) {
    DsHudApp *app = &st.app;
    DsWorld *w = &app->world;
    app->expanded = false;
    app->book_side = DS_BOOK_ARCHIVE;
    app->zoom_tier = 6;
    app->right_page = DS_RPAGE_MAP;
    app->left_tab = DS_LTAB_VIEW;
    uint32_t site = 40;
    assert(ds_world_enter(w, 0, site, 0, 0));
    welcome(app);
    uint64_t first = render(save ? "start-map.bmp" : NULL, 1360, 822, 4, 0, false);
    app->focus_kind = DS_HIT_EXIT;
    app->focus_param = 3;
    assert(render(NULL, 1360, 822, 4, 0, false) != first);
    app->focus_kind = DS_HIT_NONE;
    unsigned rooms = 0, levels = 0;
    for (uint32_t i = 0; i < app->hit_count; ++i) {
        const DsHitRect *h = &app->hits[i];
        rooms += h->kind == DS_HIT_MAP_ROOM;
        levels += h->kind == DS_HIT_MAP_LEVEL;
    }
    assert(rooms == 1 && levels == 1);
    assert(ds_world_enter(w, 0, site, 1, 0));
    for (uint16_t room = 0; room < 8; ++room) assert(ds_world_enter(w, 0, site, 0, room));
    unsigned to_eight=0;
    while (to_eight<w->exit_count && w->exits[to_eight].to_space!=8) ++to_eight;
    assert(to_eight<w->exit_count);
    w->vm.rng_state=0;
    app->facing=w->exits[to_eight].way;
    arrive(app,to_eight);
    assert(app->arrival_link && app->arrival_room==7 && w->cur_space->space_id==8);
    welcome(app);
    render(save ? "survey-party.bmp" : NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_MAP_SCALE,4);
    assert(app->zoom_tier==5);
    render(save ? "site-routes.bmp" : NULL,1360,822,4,0,false);
    click_target(DS_HIT_MAP_SCALE,0);
    assert(app->zoom_tier==0);
    render(save ? "orbits.bmp" : NULL,1360,822,4,0,false);
    click_target(DS_HIT_MAP_SCALE,1);
    render(save ? "atlas-planet.bmp" : NULL,1360,822,4,0,false);
    assert(section_hits(DS_HIT_ATLAS_COUNTRY)==w->planet.zone_count);
    DsWorldCoord atlas_start=w->vm.party_coord;
    uint64_t atlas_ticks=w->vm.world_ticks, atlas_rng=w->vm.rng_state;
    click_atlas(DS_HIT_ATLAS_COUNTRY,w->cur_zone->zone_id);
    assert(app->zoom_tier==3);
    render(save ? "atlas-country.bmp" : NULL,1360,822,4,0,false);
    click_atlas(DS_HIT_ATLAS_REGION,w->cur_region->region_id);
    assert(app->zoom_tier==4);
    render(save ? "atlas-region.bmp" : NULL,1360,822,4,0,false);
    uint32_t next=atlas_region_start(&w->planet,w->cur_region->region_id);
    click_atlas(DS_HIT_ATLAS_SITE,next);
    assert(app->zoom_tier==5 && app->atlas_site==next && !app->walk.active);
    assert(!memcmp(&atlas_start,&w->vm.party_coord,sizeof(atlas_start)) &&
           w->vm.world_ticks==atlas_ticks && w->vm.rng_state==atlas_rng);
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_MAP_SCALE,5);
    assert(app->zoom_tier==6);
    render(save ? "survey-full.bmp" : NULL,1360,822,4,0,false);
    uint64_t rng = w->vm.rng_state, ticks = w->vm.world_ticks;
    DsWorldCoord before = w->vm.party_coord;
    click_target(DS_HIT_MAP_ROOM, 2);
    assert(app->browsing && app->map_room == 2 && !app->walk.active);
    render(save ? "survey-browse.bmp" : NULL, 1360, 822, 4, 0, true);
    for (unsigned i = 0; i < app->hit_count; ++i) {
        const DsHitRect *h = &app->hits[i];
        if (h->kind == DS_HIT_MAP_LEVEL && h->param1 == 1)
            handle_click(app, (h->left + h->right) / 2, (h->top + h->bottom) / 2);
    }
    assert(app->map_level == 1);
    render(NULL, 1360, 822, 4, 0, true);
    click_target(DS_HIT_MAP_ROOM, 0);
    assert(!memcmp(&before, &w->vm.party_coord, sizeof(before)) && w->vm.rng_state == rng &&
           w->vm.world_ticks == ticks);
    assert(!app->walk.active && ds_world_visited(w, 1) == 1 && ds_world_visited(w, 0) == 511);
    app->book_side=DS_BOOK_ACTION;
    app->left_tab=DS_LTAB_WAYS;
    render(NULL,1360,822,4,0,true);
    click_target(DS_HIT_RANDOM_BTN, 0);
    assert(app->pending && w->vm.rng_state == rng);
    render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_CANCEL, 0);
    assert(!app->pending && w->vm.rng_state == rng);
    assert(ds_world_enter(w, 0, site, 0, 0));
    app->expanded = true;
    app->right_page = DS_RPAGE_CHAR;
    w->vm.rng_state = 24;
    travel(app, 0);
    assert(app->walk.active);
    advance_walk(app, UINT64_MAX);
    assert(w->vm.actor_count == 7 && app->right_page == DS_RPAGE_MAP && !app->browsing && !app->expanded);
    assert(app->left_tab == DS_LTAB_EXHIBIT && app->combat == DS_COMBAT_ACTIVE && !app->exchanges);
    rng = w->vm.rng_state;
    render(save ? "encounter.bmp" : NULL, 1360, 822, 4, 0, false);
    assert(w->vm.rng_state == rng);
    advance_combat(app);
    assert(app->exchanges==1 && app->combat_line[0] && !app->combat_log[0] && w->vm.rng_state!=rng);
    assert(app->combat==DS_COMBAT_ACTIVE && app->combat_trace.count && !app->combat_impact);
    assert(shown_hero(app,0).xp==app->combat_vitals.xp[0]);
    rng=w->vm.rng_state;
    advance_combat(app);
    assert(app->combat_impact && app->combat==DS_COMBAT_ACTIVE && w->vm.rng_state==rng);
    render(save ? "combat-beat.bmp" : NULL,1360,822,4,0,true);
    for (unsigned i=0;app->combat_trace.count && i<2*DS_COMBAT_MAX_BEATS;++i) advance_combat(app);
    assert(!app->combat_trace.count && app->combat_log[0] && w->vm.rng_state==rng);
    app->combat_policy=DS_COMBAT_ENGAGE;
    for (unsigned i=0;app->combat==DS_COMBAT_ACTIVE && i<160;++i) advance_combat(app);
    assert(app->combat==DS_COMBAT_VICTORY);
    assert(app->combat_trace.xp && shown_hero(app,0).xp==w->vm.actors[0].base.xp);
    app->combat=DS_COMBAT_NONE;
}

static void test_combat_settings(bool save) {
    DsHudApp *app = &st.app;
    wchar_t old[MAX_PATH], profile[MAX_PATH], settings[MAX_PATH];
    DWORD prior = GetEnvironmentVariableW(L"LOCALAPPDATA",old,_countof(old));
    assert(prior < _countof(old));
    DWORD length = GetFullPathNameW(L"test settings profile",_countof(profile),profile,NULL);
    assert(length && length < _countof(profile));
    assert(CreateDirectoryW(profile,NULL) && SetEnvironmentVariableW(L"LOCALAPPDATA",profile));
    assert(load_combat_policy() == DS_COMBAT_ADAPTIVE);
    unsigned old_page = app->right_page;
    enum DsBookSide old_side = app->book_side;
    app->book_side = DS_BOOK_ARCHIVE;
    app->right_page = DS_RPAGE_SETTINGS;
    render(save ? "combat-settings.bmp" : NULL,1360,822,4,0,true);
    click_target(DS_HIT_COMBAT_POLICY,DS_COMBAT_WITHDRAW);
    assert(app->combat_policy == DS_COMBAT_WITHDRAW && load_combat_policy() == DS_COMBAT_WITHDRAW);
    assert(settings_path(settings,false) && DeleteFileW(settings));
    assert(wcscat_s(profile,_countof(profile),L"\\DeepSky v3") == 0 && RemoveDirectoryW(profile));
    profile[length] = L'\0';
    assert(RemoveDirectoryW(profile));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA",prior ? old : NULL));
    app->combat_policy = DS_COMBAT_ADAPTIVE;
    app->right_page = (uint8_t)old_page;
    app->book_side = old_side;
}

static void test_dispatch_view(bool save) {
    DsHudApp *app = &st.app;
    DsWorld *w = &app->world;
    assert(ds_world_enter(w,4,0,0,0));
    follow_party(app);
    app->book_side=DS_BOOK_ACTION;
    welcome(app);
    app->left_tab = DS_LTAB_VIEW;
    app->right_page = DS_RPAGE_MAP;
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_DISPATCH,0);
    assert(app->left_tab == DS_LTAB_DISPATCH);
    render(save ? "dispatch.bmp" : NULL,1360,822,4,0,false);
    DsDispatch lead;
    assert(ds_world_dispatch(w,&lead) && lead.state == DS_DISPATCH_OPEN);
    assert(ds_world_enter(w,4,0,0,lead.rooms[lead.seal_room]));
    assert(ds_world_enter(w,4,0,0,lead.rooms[lead.thread_room]));
    assert(ds_world_enter(w,4,0,0,lead.rooms[lead.target]));
    render(NULL,1360,822,4,0,false);
    click_target(DS_HIT_DISPATCH_ACTION,DS_DISPATCH_SEARCH);
    assert(ds_world_dispatch(w,&lead) && lead.state == DS_DISPATCH_FOUND);
    assert(ds_world_enter(w,4,0,0,0));
    render(save ? "dispatch-choice.bmp" : NULL,1360,822,4,0,true);
    int coins = w->vm.currency[0];
    click_target(DS_HIT_DISPATCH_ACTION,DS_DISPATCH_SELL);
    assert(app->pending == DS_HIT_DISPATCH_ACTION && coins == w->vm.currency[0]);
    answer_prompt(app,false);
    assert(ds_world_dispatch(w,&lead) && lead.state == DS_DISPATCH_FOUND && coins == w->vm.currency[0]);
    follow_party(app);
}

/* Exercise the Win32 router itself in a hidden window. No system input or
 * global focus changes are needed. WM_DESTROY releases the test world. */
static void test_window_keys(void) {
    DsHudApp *app = &st.app;
    DsWorld *w = &app->world;
    assert(ds_world_enter(w, 0, 0, 0, 0));
    w->vm.rng_state = 0;
    WNDCLASSW wc = {0};
    wc.hInstance = GetModuleHandleW(NULL);
    wc.lpfnWndProc = hud_wndproc;
    wc.lpszClassName = L"DeepSkyKeyTest";
    assert(RegisterClassW(&wc));
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"", WS_OVERLAPPEDWINDOW, 0, 0, 1120, 680,
                              NULL, NULL, wc.hInstance, &st);
    assert(hwnd);
    BYTE previous_keys[256], test_keys_state[256]={0};
    assert(GetKeyboardState(previous_keys) && SetKeyboardState(test_keys_state));
    app->facing=1;
    app->pos_x=app->pos_y=0;
    uint64_t ticks=w->vm.world_ticks, rng=w->vm.rng_state;
    SendMessageW(hwnd, WM_KEYDOWN, VK_SHIFT, 0x2aL << 16);
    app->focus_kind = DS_HIT_EXIT;
    SendMessageW(hwnd, WM_KEYDOWN, VK_RIGHT, 0);
    assert(app->facing == 1 && app->pos_x == 0 && app->pos_y == 1 && !app->focus_kind);
    SendMessageW(hwnd, WM_KEYDOWN, VK_RIGHT, 1L << 30);
    assert(app->pos_y == 1);
    SendMessageW(hwnd, WM_KEYDOWN, VK_LEFT, 0);
    assert(app->facing == 1 && app->pos_x == 0 && app->pos_y == 0);
    app->facing = 0;
    SendMessageW(hwnd, WM_KEYDOWN, VK_LEFT, 0);
    assert(app->facing == 0 && app->pos_x == -1 && app->pos_y == 0);
    app->pos_x = 2;
    SendMessageW(hwnd, WM_KEYDOWN, VK_RIGHT, 0);
    assert(app->facing == 0 && app->pos_x == 2 && app->pos_y == 0 && !app->walk.active && !app->hall_step);
    assert(w->vm.world_ticks == ticks && w->vm.rng_state == rng);
    app->facing = 1;
    app->pos_x = 0;
    SendMessageW(hwnd, WM_KEYUP, VK_SHIFT, 0x2aL << 16);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(app->pos_x==1 && app->pos_y==0 && !app->walk.active);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,1L<<30); /* Holding the key cannot cross a door. */
    assert(app->pos_x==1);
    SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
    assert(app->pos_x==0 && app->pos_y==0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_LEFT,0);
    assert(app->walk.active && app->facing==1 && app->walk.exit_id==UINT8_MAX);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(app->pos_x==0 && app->pos_y==0);
    app->walk.start-=app->walk.turn_ms;
    SendMessageW(hwnd,WM_TIMER,WALK_TIMER,0);
    assert(!app->walk.active && app->facing==0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(app->pos_x==0 && app->pos_y==-1);
    SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
    assert(app->pos_x==0 && app->pos_y==0 && app->facing==0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_RIGHT,0);
    assert(app->walk.active && app->facing==0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
    assert(!app->walk.active && app->facing==1);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    unsigned cost=w->exits[0].travel_ticks;
    assert(app->pos_x==2 && !app->walk.active && w->vm.world_ticks==ticks && w->vm.rng_state==rng);
    w->exits[0].state=1;
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(!app->walk.active && app->pos_x==2 && w->vm.rng_state==rng);
    w->exits[0].state=0;
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(app->hall_step==1 && !app->walk.active && w->cur_space->space_id==0);
    assert(w->vm.world_ticks==ticks && w->vm.rng_state==rng);
    render(NULL,1360,822,4,0,false);
    SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
    assert(!app->hall_step && !app->walk.active && app->pos_x==2);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(app->walk.active && w->cur_space->space_id==0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_ESCAPE,0);
    assert(!app->walk.active && w->cur_space->space_id==1 && app->pos_x==-1);
    assert(w->vm.world_ticks==ticks+cost);
    SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
    assert(!app->walk.active && w->cur_space->space_id==1 && app->pos_x==-1);
    assert(ds_world_enter(w,0,0,0,0));
    w->vm.rng_state=0;
    follow_party(app);
    SendMessageW(hwnd, WM_KEYDOWN, VK_SPACE, 0);
    assert(app->expanded);
    SendMessageW(hwnd, WM_KEYDOWN, VK_TAB, 0);
    assert(app->focus_kind == DS_HIT_EXIT && app->focus_param == 0);
    SendMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 0);
    assert(app->walk.active);
    SendMessageW(hwnd, WM_KEYDOWN, VK_NUMPAD5, 0);
    assert(w->vm.party_coord.space_id == 0);
    SendMessageW(hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
    assert(!app->walk.active && w->vm.party_coord.space_id == 1 && app->expanded);
    SendMessageW(hwnd, WM_KEYDOWN, VK_NUMPAD3, 0);
    assert(!app->expanded && strstr(app->banner_note, "Tomas") && strstr(app->banner_note, "Still needed"));
    SendMessageW(hwnd, WM_KEYDOWN, VK_F2, 0);
    assert(app->viewed_hero == 1 && app->right_page == DS_RPAGE_CHAR);
    SendMessageW(hwnd, WM_KEYDOWN, '1', 0);
    assert(strstr(app->banner_note, "Vera") && app->viewed_hero == 1);
    SendMessageW(hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
    SendMessageW(hwnd, WM_KEYDOWN, VK_NUMPAD5, 0);
    assert(app->walk.active);
    app->walk.start -= 2000;
    SendMessageW(hwnd, WM_TIMER, WALK_TIMER, 0);
    assert(!app->walk.active && w->vm.party_coord.space_id == 0);
    assert(w->exit_count == 8);
    for (unsigned i=0; i<4; ++i) assert(w->exits[i].way==(i+1)%4);
    for (unsigned i=0; i<11; ++i) SendMessageW(hwnd, WM_KEYDOWN, VK_TAB, 0);
    SendMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 0);
    assert(app->pending == DS_HIT_EXIT && w->planet.body_id == 0);
    SendMessageW(hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
    assert(!app->pending && w->planet.body_id == 0);
    for (unsigned i=0; i<11; ++i) SendMessageW(hwnd, WM_KEYDOWN, VK_TAB, 0);
    SendMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 0);
    SendMessageW(hwnd, WM_KEYDOWN, VK_RETURN, 0);
    assert(w->planet.body_id != 0);
    assert(ds_world_enter(w,0,0,0,0));
    follow_party(app);
    w->vm.rng_state = 24;
    SendMessageW(hwnd,WM_KEYDOWN,'5',0);
    assert(app->walk.active);
    app->walk.start -= 2200;
    SendMessageW(hwnd,WM_TIMER,WALK_TIMER,0);
    assert(app->combat == DS_COMBAT_ACTIVE && app->combat_timer && !app->exchanges);
    SendMessageW(hwnd,WM_KEYDOWN,'5',0);
    assert(!app->walk.active && app->exchanges == 0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_F10,0);
    assert(app->right_page == DS_RPAGE_SETTINGS);
    SendMessageW(hwnd,WM_TIMER,COMBAT_TIMER,0);
    assert(app->exchanges==1 && app->combat_line[0] && app->combat==DS_COMBAT_ACTIVE);
    uint64_t resolved_rng=w->vm.rng_state;
    SendMessageW(hwnd,WM_TIMER,COMBAT_TIMER,0);
    assert(app->combat_impact && w->vm.rng_state==resolved_rng);
    assert(SetKeyboardState(previous_keys));
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}

int main(int argc, char **argv) {
    DsWorld *w = &st.app.world;
    bool save = argc == 2 && !strcmp(argv[1], "-plates");
    if (!save || FindResourceW(NULL,MAKEINTRESOURCEW(DS_FONT_BOOK),MAKEINTRESOURCEW(10)))
        check_book_fonts();
    assert(ds_world_open(w, save ? "." : "test world", save ? 1 : 7, NULL, NULL, NULL, NULL));
    assert(ds_world_enter(w, 0, 0, 0, 0));
    test_raylib(w);
    uint64_t rng = w->vm.rng_state;
    uint64_t hub = render(save ? "hub.bmp" : NULL, 1080, 566, 0, 0, false);
    assert(hub == render(NULL, 1080, 566, 0, 0, false));
    assert(hub != render(save ? "east.bmp" : NULL, 1080, 566, 1, 0, false));
    assert(hub != render(NULL, 1080, 566, 0, -2, false));
    assert(hub != render(NULL, 1080, 566, 0, 0, true));
    {
        for (unsigned room = 1; room < 10; ++room) {
            assert(ds_world_enter(w, 0, 0, 0, (uint16_t)room));
            uint64_t directions[4];
            for (unsigned bearing = 0; bearing < 4; ++bearing) {
                char path[48];
                snprintf(path, sizeof(path), "room%u-%u.bmp", room, bearing);
                directions[bearing] = render(save ? path : NULL, 720, 380, bearing, 0, room % 2 == 0);
                for (unsigned prev = 0; prev < bearing; ++prev) assert(directions[bearing] != directions[prev]);
            }
            assert(directions[0] == render(NULL, 720, 380, 0, 0, room % 2 == 0));
        }
    }
    assert(ds_world_enter(w, 0, 0, 0, 1));
    uint64_t valve = render(save ? "valve.bmp" : NULL, 720, 320, 0, 0, false);
    char msg[160];
    assert(ds_world_operate_mech(w, 0, msg, sizeof(msg)));
    assert(valve != render(NULL, 720, 320, 0, 0, false));
    assert(ds_world_enter(w, 0, 1024, 0, 1));
    render(save ? "flood.bmp" : NULL, 1080, 566, 0, 0, true);
    assert(ds_world_enter(w, 0, 560, 0, 0));
    render(save ? "stairs.bmp" : NULL, 720, 320, 0, 0, false);
    assert(ds_world_enter(w, 0, 561, 0, 0));
    render(save ? "sea.bmp" : NULL, 1080, 566, 0, 0, false);
    assert(ds_world_enter(w, 1, 0, 0, 6));
    render(save ? "books.bmp" : NULL, 720, 320, 2, 0, true);
    for (int i = 0; i < 18; ++i) render(NULL, 340, 133, (unsigned)i % 4, i % 7 - 2, i % 2 != 0);
    assert(rng == w->vm.rng_state);
    /* The driver may allocate drawing surfaces lazily during the first resize. */
    DWORD objects = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int i=0;i<8;++i) render(NULL,340,133,i%4,0,false);
    assert(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)==objects);
    assert(ds_world_enter(w, 0, 0, 0, 0));
    /* Warm up the Win32 text renderer before measuring repeated HUD paints. */
    render(NULL, 1360, 822, 4, 0, false);
    objects = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    test_hud(save);
    if (save) {
        st.app.book_side=DS_BOOK_ACTION;
        st.app.left_tab=DS_LTAB_SCENE;
        render("book-prose.bmp",1360,822,4,0,false);
        st.app.book_side=DS_BOOK_ARCHIVE;
        st.app.right_page=DS_RPAGE_CHAR;
        st.app.rail_sec[DS_RPAGE_CHAR]=1;
        render("book-table.bmp",1360,822,4,0,false);
        st.app.right_page=DS_RPAGE_RECORD;
        st.app.rail_sec[DS_RPAGE_RECORD]=1;
        render("book-laws.bmp",1360,822,4,0,false);
        st.app.right_page=DS_RPAGE_GAZETTEER;
        render("book-gazetteer.bmp",1360,822,4,0,false);
        st.app.book_side=DS_BOOK_ACTION;
    }
    test_page_tabs();
    test_keys(save);
    test_survey(save);
    test_combat_settings(save);
    test_dispatch_view(save);
    assert(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == objects);
    test_window_keys();
    puts("Offscreen wireframe tests passed.");
    return 0;
}
