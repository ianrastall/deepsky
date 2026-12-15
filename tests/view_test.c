/* Standalone offscreen GDI smoke test. Optional -plates writes sample bitmaps. */
/* Compile the HUD here to exercise its private paint and hit-testing functions
 * without creating a desktop window or exporting a test-only public API. */
#include "ds_hud_win32.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static DsWinState st;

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
        assert(ds_wireframe_draw(dc, area, &st.app.world, face, step, dark));
    } else {
        st.gfx.dc = dc;
        st.gfx.dark_mode = dark;
        gfx_rebuild_fonts(&st.gfx, 96, 100);
        paint_hud(&st.app, &st.gfx, width, height);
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

static void test_hud(bool save) {
    DsHudApp *app = &st.app;
    DsWorld *w = &app->world;
    app->left_tab = DS_LTAB_VIEW;
    app->zoom_tier = 6;
    app->right_page = DS_RPAGE_MAP;
    snprintf(app->banner_note, sizeof(app->banner_note), "Mounted %s (%u sites, %u verified locks). %s",
             w->planet.filename, w->planet.site_count, w->planet.lock_count,
             w->has_delta_file ? "Resumed journey.delta." : "Fresh journey.");
    render(save ? "hud.bmp" : NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_EXPAND, 0);
    assert(app->expanded);
    render(save ? "expand.bmp" : NULL, 1440, 860, 4, 0, true);
    click_target(DS_HIT_EXPAND, 0);
    assert(!app->expanded);
    render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_BEARING, 1);
    assert(app->facing == 1);
    render(NULL, 1360, 822, 4, 0, false);
    click_target(DS_HIT_EXIT, 0);
    assert(w->vm.party_coord.space_id == 1);
    assert(ds_world_enter(w, 0, 0, 0, 0));
    app->facing = 0;
    app->zoom_tier = 0;
    render(save ? "orbits.bmp" : NULL, 1360, 822, 4, 0, false);
    w->vm.vessel.fuel = 80;
    w->vm.currency[0] = 412;
    click_target(DS_HIT_REFUEL, 0);
    assert(app->right_page == DS_RPAGE_HULL && w->vm.vessel.fuel == 100 && w->vm.currency[0] == 392);
    render(save ? "hull.bmp" : NULL, 1280, 720, 4, 0, false);
}

int main(int argc, char **argv) {
    DsWorld *w = &st.app.world;
    bool save = argc == 2 && !strcmp(argv[1], "-plates");
    assert(ds_world_open(w, save ? "." : "test world", save ? 1 : 7, NULL, NULL, NULL, NULL));
    assert(ds_world_enter(w, 0, 0, 0, 0));
    uint64_t rng = w->vm.rng_state;
    uint64_t hub = render(save ? "hub.bmp" : NULL, 1080, 566, 0, 0, false);
    DWORD objects = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    assert(hub == render(NULL, 1080, 566, 0, 0, false));
    assert(hub != render(save ? "east.bmp" : NULL, 1080, 566, 1, 0, false));
    assert(hub != render(NULL, 1080, 566, 0, -2, false));
    assert(hub != render(NULL, 1080, 566, 0, 0, true));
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
    assert(ds_world_enter(w, 1, 0, 0, 7));
    render(save ? "books.bmp" : NULL, 720, 320, 2, 0, true);
    for (int i = 0; i < 18; ++i) render(NULL, 340, 133, (unsigned)i % 4, i % 7 - 2, i % 2 != 0);
    assert(rng == w->vm.rng_state);
    assert(GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS) == objects);
    assert(ds_world_enter(w, 0, 0, 0, 0));
    test_hud(save);
    ds_world_close(w);
    puts("Offscreen wireframe tests passed.");
    return 0;
}
