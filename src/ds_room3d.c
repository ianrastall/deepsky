/* Hidden-line rooms. raylib draws into the back buffer of an invisible
 * surface. The existing window owns input, DPI scaling and compositing. */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _CRT_SECURE_NO_WARNINGS
#include "ds_room3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#pragma warning(push, 0)
#define GRAPHICS_API_OPENGL_11
#define RLGL_IMPLEMENTATION
#include "../third_party/raylib/rlgl.h"
#define RAYMATH_STATIC_INLINE
#include "../third_party/raylib/raymath.h"
#pragma warning(pop)

typedef struct {
    HWND surface;
    HDC dc;
    HGLRC context;
    int width, height;
    uint32_t *pixels;
    size_t capacity;
    GLuint room_lists;
    bool failed;
} Surface;
static Surface gpu;

void ds_room3d_close(void) {
    if (gpu.context) {
        if (wglGetCurrentContext() == gpu.context) {
            if (gpu.room_lists) glDeleteLists(gpu.room_lists, 4);
            rlglClose();
            wglMakeCurrent(NULL, NULL);
        }
        wglDeleteContext(gpu.context);
    }
    if (gpu.dc) ReleaseDC(gpu.surface, gpu.dc);
    if (gpu.surface) DestroyWindow(gpu.surface);
    free(gpu.pixels);
    gpu = (Surface){0};
}

static bool init_surface(int width, int height) {
    if (gpu.failed) return false;
    if (!gpu.surface) {
        WNDCLASSW wc = {.style = CS_OWNDC,
                        .lpfnWndProc = DefWindowProcW,
                        .hInstance = GetModuleHandleW(NULL),
                        .lpszClassName = L"DeepSkyRoomSurface"};
        if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) goto fail;
        gpu.surface = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, wc.lpszClassName, L"", WS_POPUP, 0, 0,
                                      width, height, NULL, NULL, wc.hInstance, NULL);
        if (!gpu.surface || !(gpu.dc = GetDC(gpu.surface))) goto fail;
        PIXELFORMATDESCRIPTOR pfd = {.nSize = sizeof(pfd),
                                     .nVersion = 1,
                                     .dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
                                     .iPixelType = PFD_TYPE_RGBA,
                                     .cColorBits = 32,
                                     .cDepthBits = 24};
        int format = ChoosePixelFormat(gpu.dc, &pfd);
        if (!format || !SetPixelFormat(gpu.dc, format, &pfd)) goto fail;
        gpu.context = wglCreateContext(gpu.dc);
        if (!gpu.context || !wglMakeCurrent(gpu.dc, gpu.context)) goto fail;
        rlglInit(width, height);
        rlEnableDepthTest();
        rlDisableBackfaceCulling();
        glDisable(GL_DITHER);
        glReadBuffer(GL_BACK);
        gpu.width = width;
        gpu.height = height;
    }
    if (width > gpu.width || height > gpu.height) {
        if (width > gpu.width) gpu.width = width;
        if (height > gpu.height) gpu.height = height;
        if (!SetWindowPos(gpu.surface, NULL, 0, 0, gpu.width, gpu.height,
                          SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER))
            goto fail;
    }
    size_t n = (size_t)width * height;
    if (n > gpu.capacity) {
        uint32_t *b = realloc(gpu.pixels, n * sizeof(*b));
        if (!b) goto fail;
        gpu.pixels = b;
        gpu.capacity = n;
    }
    return true;
fail:
    ds_room3d_close();
    gpu.failed = true;
    return false;
}

/* Faces carry material colors. The original drafted edges supply the linework. */
enum District { RIDGE, COURT, HARBOR, MINE, ABYSS, WORKS, ORBIT, MOON };
enum Ink {
    PAPER, WASH, SHADE, DEEP, FAINT, LINE, INK,
    WOOD, WOOD_DARK, METAL, BRASS, WATER, GLASS, LAMP, SKY,
    BOOK_RED, BOOK_GREEN, BOOK_BLUE, BOOK_GOLD,
    DOOR_NORTH, DOOR_EAST, DOOR_SOUTH, DOOR_WEST,
    DOOR_NORTH_PALE, DOOR_EAST_PALE, DOOR_SOUTH_PALE, DOOR_WEST_PALE,
    TONES
};

static unsigned rgb_color(COLORREF color) {
    return ((unsigned)GetRValue(color) << 16) | ((unsigned)GetGValue(color) << 8) | GetBValue(color);
}

static unsigned blend_rgb(unsigned a, unsigned b, unsigned percent) {
    unsigned rgb = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        unsigned c = (((a >> shift) & 255) * (100 - percent) + ((b >> shift) & 255) * percent) / 100;
        rgb |= c << shift;
    }
    return rgb;
}

static void room_palette(unsigned *out, bool dark, unsigned district, uint32_t seed) {
    /* Floor, wall, shadow and open sky. Both lighting modes retain district hues. */
    static const unsigned district_colors[2][8][4] = {
        {{0xe8c5a0, 0xd7ac82, 0xc59269, 0xb9d6e7}, {0xe9d09b, 0xdadab2, 0xacbd8c, 0xc6dfeb},
         {0xe5c197, 0x89bdc3, 0x62999f, 0xb1dce9}, {0xcead88, 0xbe9383, 0xa77466, 0xc3bfc9},
         {0x9ec6c3, 0x83acb1, 0x6c899d, 0x8bb7c9}, {0xd5baa0, 0xc3b5a3, 0x9fa8a7, 0xb1c8d3},
         {0xc2bace, 0xaabbd4, 0x8399bb, 0xa1b0d2}, {0xdac0bb, 0xc5bacf, 0x9d94b8, 0xb0afd0}},
        {{0x624a43, 0x503936, 0x3e3434, 0x273f5a}, {0x584e3b, 0x444b3d, 0x333c42, 0x304d62},
         {0x594436, 0x294f58, 0x294048, 0x22516a}, {0x5d4846, 0x4d3c45, 0x3c3540, 0x3a3e54},
         {0x3c5557, 0x304751, 0x28323e, 0x214654}, {0x594b42, 0x464345, 0x3a4148, 0x32465a},
         {0x48445d, 0x374962, 0x293750, 0x172740}, {0x5b4955, 0x494361, 0x30304b, 0x252744}}};
    static const unsigned materials[2][BOOK_GOLD - WOOD + 1] = {
        {0xc79559, 0xa97148, 0x92abb5, 0xc99c52, 0x6cacc0, 0x98c7d7, 0xf5d98a, 0,
         0xb76c61, 0x82946d, 0x6b90ad, 0xc19a5e},
        {0x724c34, 0x543a32, 0x466773, 0x9d733a, 0x285e76, 0x3d7b92, 0xb99650, 0,
         0x854941, 0x476442, 0x416784, 0x896035}};
    const unsigned *colors = district_colors[dark][district];
    unsigned base = rgb_color(dark ? DS_PAPER_NIGHT : DS_PAPER_DAY);
    unsigned ink = rgb_color(dark ? DS_INK_NIGHT : DS_INK_DAY);
    unsigned tint = (seed >> 16) % 14;
    out[PAPER] = blend_rgb(colors[0], base, tint);
    out[WASH] = blend_rgb(colors[1], base, tint);
    out[SHADE] = colors[2];
    out[DEEP] = blend_rgb(colors[2], dark ? base : ink, 27);
    out[FAINT] = blend_rgb(out[WASH], ink, dark ? 26 : 38);
    out[LINE] = blend_rgb(out[WASH], ink, dark ? 53 : 68);
    out[INK] = ink;
    memcpy(out + WOOD, materials[dark], sizeof(materials[0]));
    out[SKY] = colors[3];
    for (unsigned i = 0; i < 4; ++i) {
        out[DOOR_NORTH + i] = rgb_color(ds_cardinal_color(i, dark));
        out[DOOR_NORTH_PALE + i] = blend_rgb(out[WASH], out[DOOR_NORTH + i], dark ? 42 : 52);
    }
}
typedef Vector3 V;
typedef struct {
    const DsWorld *w;
    unsigned pal[TONES];
    unsigned wall;
    int pass;
    float rx, rz, high;
    unsigned region;
    uint32_t seed;
    V door[DS_WORLD_MAX_EXITS], fixture;
    bool gate, switched, detail;
} Room;
static Room scene;

static void ink(unsigned c) {
    unsigned rgb = scene.pal[c];
    /* RGBA readback goes directly into a Windows BGRX DIB. */
    rlColor4ub((unsigned char)rgb, (unsigned char)(rgb >> 8), (unsigned char)(rgb >> 16), 255);
}
static void vertex(V a) {
    rlVertex3f(a.x, a.y, a.z);
}
static V v(float x, float y, float z) {
    return (V){x, y, z};
}
static V world_point(V p) {
    switch (scene.wall) {
    case 1:
        return v(p.z, p.y, p.x);
    case 2:
        return v(-p.x, p.y, p.z);
    case 3:
        return v(-p.z, p.y, -p.x);
    default:
        return v(p.x, p.y, -p.z);
    }
}
static void edge(unsigned c, V a, V b) {
    if (!scene.pass) return;
    ink(c);
    vertex(world_point(a));
    vertex(world_point(b));
}
static void face(unsigned c, V a, V b, V d, V e) {
    if (scene.pass) return;
    ink(c);
    a = world_point(a);
    b = world_point(b);
    d = world_point(d);
    e = world_point(e);
    vertex(a);
    vertex(b);
    vertex(d);
    vertex(a);
    vertex(d);
    vertex(e);
}
static void frame(unsigned c, V a, V b, V d, V e) {
    edge(c, a, b);
    edge(c, b, d);
    edge(c, d, e);
    edge(c, e, a);
}
static void line(unsigned c, float x, float y, float z, float u, float m, float n) {
    edge(c, v(x, y, z), v(u, m, n));
}

#include "ds_architecture.inc"

/* Keep one pair of display lists for the room view and one for thumbnails.
 * Moving the camera only transforms the cached geometry. */
typedef struct {
    uint64_t room_seed, site_seed;
    uint8_t region, kind, width, depth, water, fixture, dark, exit_count;
    uint8_t exits[DS_WORLD_MAX_EXITS][3];
} GeometryKey;
static struct {
    GeometryKey key;
    V fixture;
    bool valid;
    unsigned revision;
} geometry[2];

enum { PREVIEW_PIXELS = 65536 };
static struct {
    unsigned revision, detail;
    int width, height, x, y;
    uint32_t pixels[PREVIEW_PIXELS];
} previews[4];

static GLuint prepare_geometry(bool dark) {
    const DsWorld *w = scene.w;
    GeometryKey key;
    memset(&key, 0, sizeof(key));
    key.room_seed = w->cur_space->seed;
    key.site_seed = w->cur_site->seed;
    key.region = (uint8_t)scene.region;
    key.kind = w->cur_space->space_kind;
    key.width = w->cur_space->width;
    key.depth = w->cur_space->depth;
    key.water = w->vm.space_ch[DS_SPCH_WATER];
    key.fixture = (uint8_t)(scene.gate | ((w->cur_mech != NULL) << 1) | (scene.switched << 2));
    key.dark = dark;
    key.exit_count = (uint8_t)w->exit_count;
    for (unsigned i = 0; i < w->exit_count; ++i) {
        key.exits[i][0] = (uint8_t)(ds_door_bearing(w, i) + 1);
        key.exits[i][1] = w->exits[i].way;
        key.exits[i][2] = (uint8_t)(w->exits[i].state | (w->exits[i].one_way << 4));
    }
    unsigned slot = scene.detail;
    if (!gpu.room_lists) {
        gpu.room_lists = glGenLists(4);
        geometry[0].valid = geometry[1].valid = false;
        for (unsigned i=0;i<4;++i) previews[i].width=0;
        if (!gpu.room_lists) return 0;
    }
    GLuint list = gpu.room_lists + slot * 2;
    if (!geometry[slot].valid || memcmp(&key, &geometry[slot].key, sizeof(key))) {
        for (int pass = 0; pass < 2; ++pass) {
            scene.pass = pass;
            glNewList(list + pass, GL_COMPILE);
            rlBegin(pass ? RL_LINES : RL_TRIANGLES);
            architecture();
            rlEnd();
            glEndList();
        }
        memcpy(&geometry[slot].key, &key, sizeof(key));
        geometry[slot].fixture = scene.fixture;
        geometry[slot].valid = true;
        ++geometry[slot].revision;
    } else
        scene.fixture = geometry[slot].fixture;
    return list;
}

static POINT project(V pos, Matrix view, RECT area, float focal) {
    V p = Vector3Transform(pos, view);
    if (p.z >= -.1f) return (POINT){0};
    int x = (int)lroundf((area.left + area.right) * .5f - focal * p.x / p.z);
    int y = (int)lroundf((area.top + area.bottom) * .5f + focal * p.y / p.z);
    if (x < area.left || x >= area.right || y < area.top || y >= area.bottom) return (POINT){0};
    return (POINT){x, y};
}

static bool blit_room(HDC dc, RECT area, int width, int height, const uint32_t *pixels) {
    BITMAPINFO info = {0};
    info.bmiHeader = (BITMAPINFOHEADER){.biSize = sizeof(BITMAPINFOHEADER),
                                        .biWidth = width, .biHeight = height,
                                        .biPlanes = 1, .biBitCount = 32, .biCompression = BI_RGB};
    return SetDIBitsToDevice(dc, area.left, area.top, width, height, 0, 0, 0, height, pixels, &info,
                             DIB_RGB_COLORS) != 0;
}

bool ds_room3d_draw(HDC dc, RECT area, const DsWorld *w, double bearing, int x, int y, bool dark,
                    DsViewAnchors *anchors, unsigned exit_id, double approach) {
    int width = area.right - area.left, height = area.bottom - area.top;
    if (!w || !w->cur_level || width < 4 || height < 4) return false;
    bool moving = exit_id < w->exit_count;
    bool cardinal = bearing == floor(bearing);
    int aa = !moving && cardinal && (int64_t)width * height <= 520000 ? 2 : 1;
    if (!init_surface(width * aa, height * aa)) return false;
    setup_room(w, dark);
    scene.detail = (int64_t)width * height >= 42000;
    GLuint list = prepare_geometry(dark);
    /* The three surrounding views hold their bearings while the main camera turns. */
    bool cache = list && !anchors && !moving && cardinal && (int64_t)width * height <= PREVIEW_PIXELS;
    unsigned slot = (unsigned)((int)bearing+4)&3u;
    unsigned revision = geometry[scene.detail].revision;
    if (cache && previews[slot].revision==revision && previews[slot].detail==scene.detail &&
        previews[slot].width==width && previews[slot].height==height && previews[slot].x==x && previews[slot].y==y)
        return blit_room(dc,area,width,height,previews[slot].pixels);
    float angle = (float)bearing * PI * .5f;
    V dir = v(sinf(angle), 0, -cosf(angle));
    /* A turn pivots from inside the room. The step keys shift that position
     * and a route translates the camera all the way through its doorway. */
    const DsSpaceRec *room = w->cur_space;
    float u = 2.f * (x + (room->width % 2 ? 0 : .5f)) / fmaxf(1, room->width);
    float t = 2.f * (y + (room->depth % 2 ? 0 : .5f)) / fmaxf(1, room->depth);
    V eye = v(Clamp(u, -.91f, .91f) * scene.rx, 1.65f, Clamp(t, -.91f, .91f) * scene.rz);
    if (moving && approach > 0) {
        V dest = scene.door[exit_id];
        dest.y = eye.y;
        /* Center on the opening before crossing. Continue along its length. */
        V threshold = Vector3Subtract(dest, Vector3Scale(dir, .38f));
        if (approach < .30)
            eye = Vector3Lerp(eye, threshold, (float)(approach / .30));
        else
            eye =
                Vector3Lerp(threshold, Vector3Add(dest, Vector3Scale(dir, 3.55f)), (float)((approach - .30) / .70));
    }
    Matrix view = MatrixLookAt(eye, Vector3Add(eye, dir), v(0, 1, 0));
    float focal = fminf(width * .485f, height * .79f);
    double sx = .05 * width / focal, sy = .05 * height / focal;
    rlViewport(0, 0, width * aa, height * aa);
    rlMatrixMode(RL_PROJECTION);
    rlLoadIdentity();
    rlFrustum(-sx, sx, -sy, sy, .1, 160);
    rlMatrixMode(RL_MODELVIEW);
    rlLoadIdentity();
    rlMultMatrixf(MatrixToFloat(view));
    unsigned sky = scene.pal[SKY];
    rlClearColor((unsigned char)sky, (unsigned char)(sky >> 8), (unsigned char)(sky >> 16), 255);
    rlClearScreenBuffers();
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 2.0f);
    if (list)
        glCallList(list);
    else {
        rlBegin(RL_TRIANGLES);
        architecture();
        rlEnd();
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    scene.pass = 1;
    rlSetLineWidth((float)aa);
    if (list)
        glCallList(list + 1);
    else {
        rlBegin(RL_LINES);
        architecture();
        rlEnd();
    }
    if (anchors) {
        *anchors = (DsViewAnchors){0};
        for (unsigned i = 0; i < w->exit_count; ++i)
            if (scene.door[i].y > 0) anchors->exits[i] = project(scene.door[i], view, area, focal);
        if (scene.fixture.y > 0) {
            POINT p = project(scene.fixture, view, area, focal);
            if (scene.gate)
                anchors->lock = p;
            else
                anchors->inspect = p;
        }
    }
    glReadPixels(0, 0, width * aa, height * aa, GL_RGBA, GL_UNSIGNED_BYTE, gpu.pixels);
    if (glGetError() != GL_NO_ERROR) {
        ds_room3d_close();
        gpu.failed = true;
        return false;
    }
    if (aa == 2) ds_resolve_2x(gpu.pixels, width, height);
    if (cache) {
        previews[slot].revision=revision;
        previews[slot].detail=scene.detail;
        previews[slot].width=width;
        previews[slot].height=height;
        previews[slot].x=x;
        previews[slot].y=y;
        memcpy(previews[slot].pixels,gpu.pixels,(size_t)width*height*sizeof(*gpu.pixels));
    }
    return blit_room(dc,area,width,height,gpu.pixels);
}
