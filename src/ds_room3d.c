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
    bool failed;
} Surface;
static Surface gpu;

void ds_room3d_close(void) {
    if (gpu.context) {
        if (wglGetCurrentContext() == gpu.context) {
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

/* Faces write depth and a paper tone. Only the explicitly drafted edges
 * get strokes, so there are no triangulation diagonals or hidden lines. */
enum Ink { PAPER, WASH, SHADE, DEEP, FAINT, LINE, INK, TONES };
static void mix_ink(unsigned *out, bool dark) {
    static const unsigned density[TONES] = {0, 6, 13, 23, 36, 65, 100};
    COLORREF paper = dark ? DS_PAPER_NIGHT : DS_PAPER_DAY;
    COLORREF black = dark ? DS_INK_NIGHT : DS_INK_DAY;
    for (int i = 0; i < TONES; ++i) {
        unsigned rgb = 0;
        for (int c = 0; c < 24; c += 8) {
            unsigned a = (paper >> c) & 255, b = (black >> c) & 255;
            rgb = (rgb << 8) | ((a * (100 - density[i]) + b * density[i]) / 100);
        }
        out[i] = rgb;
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
    bool gate, switched;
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

static POINT project(V pos, Matrix view, RECT area, float focal) {
    V p = Vector3Transform(pos, view);
    if (p.z >= -.1f) return (POINT){0};
    int x = (int)lroundf((area.left + area.right) * .5f - focal * p.x / p.z);
    int y = (int)lroundf((area.top + area.bottom) * .5f + focal * p.y / p.z);
    if (x < area.left || x >= area.right || y < area.top || y >= area.bottom) return (POINT){0};
    return (POINT){x, y};
}

bool ds_room3d_draw(HDC dc, RECT area, const DsWorld *w, double bearing, int x, int y, bool dark,
                    DsViewAnchors *anchors, unsigned exit_id, double approach) {
    int width = area.right - area.left, height = area.bottom - area.top;
    if (!w || !w->cur_level || width < 4 || height < 4) return false;
    bool moving = exit_id < w->exit_count;
    int aa = !moving && (int64_t)width * height <= 520000 ? 2 : 1;
    if (!init_surface(width * aa, height * aa)) return false;
    setup_room(w, dark);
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
    unsigned sky = scene.pal[PAPER];
    rlClearColor((unsigned char)sky, (unsigned char)(sky >> 8), (unsigned char)(sky >> 16), 255);
    rlClearScreenBuffers();
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 2.0f);
    rlBegin(RL_TRIANGLES);
    architecture();
    rlEnd();
    glDisable(GL_POLYGON_OFFSET_FILL);
    scene.pass = 1;
    rlSetLineWidth((float)aa);
    rlBegin(RL_LINES);
    architecture();
    rlEnd();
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
    BITMAPINFO info = {0};
    info.bmiHeader = (BITMAPINFOHEADER){.biSize = sizeof(BITMAPINFOHEADER),
                                        .biWidth = width,
                                        .biHeight = height,
                                        .biPlanes = 1,
                                        .biBitCount = 32,
                                        .biCompression = BI_RGB};
    return SetDIBitsToDevice(dc, area.left, area.top, width, height, 0, 0, 0, height, gpu.pixels, &info,
                             DIB_RGB_COLORS) != 0;
}
