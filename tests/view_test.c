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
        if (dark && st.app.right_page == DS_RPAGE_CHAR && st.app.rail_sec[DS_RPAGE_CHAR] == 1) {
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
    HDC screen = GetDC(NULL), dc = CreateCompatibleDC(screen);
    HBITMAP image = CreateCompatibleBitmap(screen,640,360);
    assert(screen && dc && image);
    HGDIOBJ old = SelectObject(dc,image);
    RECT view={0,0,640,360};
    DsViewAnchors anchors;
    assert(ds_room3d_draw(dc,view,world,1,0,0,false,&anchors,UINT_MAX,0));
    assert(anchors.exits[0].x>0 && anchors.exits[0].y>0);
    int x=anchors.exits[0].x,y=anchors.exits[0].y;
    assert(ds_room3d_draw(dc,view,world,1,0,0,true,&anchors,UINT_MAX,0));
    assert(anchors.exits[0].x==x && anchors.exits[0].y==y);
    SelectObject(dc,old);
    DeleteObject(image);
    DeleteDC(dc);
    ReleaseDC(NULL,screen);
}

static void click_target(uint8_t kind, unsigned param) {
    for (uint32_t i = 0; i < st.app.hit_count; ++i) {
        const DsHitRect *h = &st.app.hits[i];
        if (h->kind == kind && h->param0 == param) {
            handle_click(&st.app, (h->left + h->right) / 2, (h->top + h->bottom) / 2);
            return;
        }
    }
    assert(0 && "Expected HUD target missing");
}

static void check_choices(const char *path, int width, int height, int percent) {
    zoom = percent;
    render(path, width, height, 4, 0, percent > 100);
    zoom = 100;
    unsigned actions = 0, routes = 0, fuel = 0;
    for (uint32_t i = 0; i < st.app.hit_count; ++i) {
        const DsHitRect *h = &st.app.hits[i];
        if (h->bottom < height - MulDiv(100, percent, 100)) continue;
        if (h->kind == DS_HIT_ACTION)
            actions |= 1u << h->param0;
        else if (h->kind == DS_HIT_EXIT)
            routes |= 1u << h->param0;
        else if (h->kind == DS_HIT_REFUEL)
            ++fuel;
        else
            continue;
        assert(h->top > 0 && h->bottom <= height && h->left >= 0 && h->right <= width);
        assert(h->bottom - h->top >= MulDiv(45, percent, 100));
        assert(hit_at(&st.app, (h->left + h->right) / 2, (h->top + h->bottom) / 2) == h);
    }
    assert(actions == 15 && routes == (1u << st.app.world.exit_count) - 1 && fuel == 1);
}

static void test_hud(bool save) {
    DsHudApp *app = &st.app;
    DsWorld *w = &app->world;
    app->left_tab = DS_LTAB_VIEW;
    app->zoom_tier = 6;
    app->right_page = DS_RPAGE_MAP;
    welcome(app);
    check_choices(save ? "compact.bmp" : NULL, 1120, 614, 100);
    check_choices(save ? "zoom.bmp" : NULL, 1360, 822, 160);
    check_choices(save ? "laptop.bmp" : NULL, 1536, 850, 125);
    app->right_page = DS_RPAGE_CHAR;
    app->rail_sec[DS_RPAGE_CHAR] = 1;
    app->left_tab = DS_LTAB_WAYS;
    render(save ? "tables.bmp" : NULL, 1360, 822, 4, 0, true);
    uint64_t start = render(NULL, 1120, 614, 4, 0, true);
    assert(app->scroll_max > 0);
    scroll_rows(app, 100);
    assert(app->scroll == app->scroll_max);
    assert(start != render(NULL, 1120, 614, 4, 0, true));
    scroll_rows(app, -100);
    assert(start == render(NULL, 1120, 614, 4, 0, true));
    app->left_tab = DS_LTAB_VIEW;
    app->right_page = DS_RPAGE_MAP;
    check_choices(save ? "hud.bmp" : NULL, 1360, 822, 100);
    click_target(DS_HIT_EXPAND, 0);
    assert(app->expanded);
    render(save ? "expand.bmp" : NULL, 1440, 860, 4, 0, true);
    click_target(DS_HIT_EXPAND, 0);
    assert(!app->expanded);
    render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_BEARING, 1);
    assert(app->facing == 1);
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
    app->facing = 0;
    uint64_t before = render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_ACTION, 0);
    assert(w->vm.mech_state_count && render(NULL, 1360, 822, 4, 0, false) != before);
    click_target(DS_HIT_ACTION, 2);
    assert(app->left_tab == DS_LTAB_SCENE && strstr(app->banner_note, "Still needed"));
    assert(!ds_world_lock_attempts(w, w->cur_lock->lock_id));
    render(save ? "lock.bmp" : NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_HERO, 3);
    assert(app->right_page == DS_RPAGE_CHAR && app->viewed_hero == 3);
    assert(choice_key(app, VK_NUMPAD1, false, false) && strstr(app->banner_note, "Vera"));
    assert(app->viewed_hero == 3);
    app->left_tab = DS_LTAB_VIEW;
    assert(ds_world_enter(w, 0, 20, 0, 0));
    welcome(app);
    render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_RIGHT_PAGE, DS_RPAGE_HULL);
    assert(!ds_world_at_port(w));
    render(save ? "port.bmp" : NULL, 1360, 822, 4, 0, true);
    click_target(DS_HIT_PORT, 0);
    assert(ds_world_at_port(w));
    app->right_page = DS_RPAGE_MAP;
    app->facing = 0;
    app->zoom_tier = 0;
    render(save ? "orbits.bmp" : NULL, 1360, 822, 4, 0, false);
    w->vm.vessel.fuel = 80;
    w->vm.currency[0] = 412;
    click_target(DS_HIT_REFUEL, 0);
    assert(app->pending == DS_HIT_REFUEL && w->vm.vessel.fuel == 80);
    render(save ? "confirm.bmp" : NULL, 1280,720,4,0,false);
    click_target(DS_HIT_CANCEL, 0);
    assert(w->vm.currency[0] == 412 && !app->pending);
    render(NULL, 1280,720,4,0,false);
    click_target(DS_HIT_REFUEL, 0);
    render(NULL, 1280,720,4,0,false);
    click_target(DS_HIT_CONFIRM, 0);
    assert(app->right_page == DS_RPAGE_HULL && w->vm.vessel.fuel == 100 && w->vm.currency[0] == 392);
    render(save ? "hull.bmp" : NULL, 1280, 720, 4, 0, false);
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
    for (uint16_t room = 0; room < 9; ++room) assert(ds_world_enter(w, 0, site, 0, room));
    welcome(app);
    render(save ? "survey-party.bmp" : NULL, 1360, 822, 4, 0, false);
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
    rng = w->vm.rng_state;
    render(save ? "encounter.bmp" : NULL, 1360, 822, 4, 0, false);
    assert(w->vm.rng_state == rng);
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
    SendMessageW(hwnd, WM_KEYDOWN, VK_F8, 0);
    assert(strstr(app->banner_note,"Classic illustrations"));
    SendMessageW(hwnd, WM_KEYDOWN, VK_F8, 0);
    assert(strstr(app->banner_note,"3D wireframes"));
    app->facing=1;
    app->pos_x=app->pos_y=0;
    uint64_t ticks=w->vm.world_ticks, rng=w->vm.rng_state;
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(app->pos_x==1 && app->pos_y==0 && !app->walk.active);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,1L<<30); /* Holding the key cannot cross a door. */
    assert(app->pos_x==1);
    SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
    assert(app->pos_x==0 && app->pos_y==0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_LEFT,0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_UP,0);
    assert(app->pos_x==0 && app->pos_y==-1);
    SendMessageW(hwnd,WM_KEYDOWN,VK_DOWN,0);
    assert(app->pos_x==0 && app->pos_y==0 && app->facing==0);
    SendMessageW(hwnd,WM_KEYDOWN,VK_RIGHT,0);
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
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
}

int main(int argc, char **argv) {
    DsWorld *w = &st.app.world;
    bool save = argc == 2 && !strcmp(argv[1], "-plates");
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
    test_keys(save);
    test_survey(save);
    assert(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == objects);
    test_window_keys();
    puts("Offscreen wireframe tests passed.");
    return 0;
}
