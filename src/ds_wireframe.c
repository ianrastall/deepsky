/* DeepSky perspective plates. Coordinates are in the plane of the back
 * wall, relative to the vanishing point. Nearer cross sections expand by
 * inverse distance. The sky and the surface of water are separate layers. */
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "ds_wireframe.h"
#include "ds_room3d.h"
#include <math.h>
#include <stdlib.h>

#define PI 3.141592653589793
typedef enum {
    PAPER,
    STONE,
    SHADE,
    FAINT,
    MID,
    INK,
    EDGE,
    RUST,
    BRASS,
    GLOW,
    SEA,
    FOAM,
    NIGHT,
    STAR,
    JADE,
    DOOR_NORTH,
    DOOR_EAST,
    DOOR_SOUTH,
    DOOR_WEST,
    N_COLORS
} Tone;

typedef struct { Tone pen, brush; } Selection;

typedef struct {
    HDC dc;
    Selection *selected;
    int cx, cy;
    double focal, horizon, yaw_sin, yaw_cos;
    double scale, half_w, half_h, step;
    HPEN pen[N_COLORS];
    HBRUSH brush[N_COLORS];
    uint32_t seed;
    bool metal;
} Plate;

static const COLORREF parchment[N_COLORS] = {
    RGB(251, 244, 221), RGB(235, 223, 193), RGB(203, 189, 158), RGB(177, 161, 132), RGB(114, 103, 84),
    RGB(60, 53, 44),    RGB(41, 38, 33),    RGB(149, 62, 34),   RGB(202, 137, 56),  RGB(255, 223, 138),
    RGB(145, 185, 183), RGB(52, 102, 111),  RGB(29, 49, 61),    RGB(255, 237, 191), RGB(72, 119, 91)};
static const COLORREF nocturne[N_COLORS] = {
    RGB(19, 27, 35),    RGB(29, 41, 51),    RGB(45, 60, 71),   RGB(60, 79, 90),    RGB(108, 135, 144),
    RGB(188, 202, 194), RGB(221, 221, 196), RGB(232, 132, 82), RGB(251, 186, 100), RGB(255, 221, 146),
    RGB(31, 67, 80),    RGB(113, 188, 198), RGB(8, 15, 26),    RGB(255, 238, 192), RGB(104, 201, 154)};

static unsigned pick(Plate *p, unsigned n) {
    p->seed = 1664525u * p->seed + 1013904223u;
    return (p->seed >> 8) % n;
}

static POINT flat_point(const Plate *p, double x, double y) {
    POINT pt = {(LONG)lround(p->cx + x * p->scale), (LONG)lround(p->cy + y * p->scale)};
    return pt;
}

/* Rotate rays from the two adjacent elevations about the same eye. The
 * viewport clips each elevation at its 45-degree corner. Keep local prop
 * origins in the original plane until all their marks have been placed. */
static POINT point(const Plate *p, double x, double y) {
    if (!p->yaw_sin) return flat_point(p, x, y);
    double f = p->focal, dx = p->cx + x * p->scale - f;
    double z = f * p->yaw_cos + dx * p->yaw_sin;
    double k = f / fmax(z, .1 * f);
    return (POINT){(LONG)lround(f + (dx * p->yaw_cos - f * p->yaw_sin) * k),
                   (LONG)lround(p->horizon + (p->cy + y * p->scale - p->horizon) * k)};
}

static void select_ink(Plate *p, Tone edge, Tone fill) {
    if (edge != p->selected->pen) {
        SelectObject(p->dc, p->pen[edge]);
        p->selected->pen = edge;
    }
    if (fill != N_COLORS && fill != p->selected->brush) {
        SelectObject(p->dc, p->brush[fill]);
        p->selected->brush = fill;
    }
}

static void line(Plate *p, Tone c, double x, double y, double u, double v) {
    POINT pts[] = {point(p, x, y), point(p, u, v)};
    select_ink(p, c, N_COLORS);
    Polyline(p->dc, pts, 2);
}

static void quad(Plate *p, Tone fill, Tone edge, double x, double y, double a, double b, double c, double d,
                 double e, double f) {
    POINT pts[] = {point(p, x, y), point(p, a, b), point(p, c, d), point(p, e, f)};
    select_ink(p, edge, fill);
    Polygon(p->dc, pts, 4);
}

static void box(Plate *p, Tone fill, Tone edge, double x, double y, double w, double h) {
    quad(p, fill, edge, x, y, x + w, y, x + w, y + h, x, y + h);
}

static void oval(Plate *p, Tone fill, Tone edge, double x, double y, double rx, double ry) {
    select_ink(p, edge, fill);
    if (p->yaw_sin && (rx > 4 || ry > 4)) {
        POINT pts[32];
        int n = rx + ry > 64 ? 32 : 16;
        for (int i = 0; i < n; ++i) {
            double a = i * 2 * PI / n;
            pts[i] = point(p, x + rx * cos(a), y + ry * sin(a));
        }
        Polygon(p->dc, pts, n);
        return;
    }
    POINT a = point(p, x - rx, y - ry), b = point(p, x + rx, y + ry);
    Ellipse(p->dc, a.x, a.y, b.x + 1, b.y + 1);
}

static void disc(Plate *p, Tone fill, Tone edge, double x, double y, double r) {
    oval(p, fill, edge, x, y, r, r);
}

static void bolts(Plate *p, double x, double y, double r, int n, double radius, Tone color) {
    for (int i = 0; i < n; ++i) {
        double a = 2 * PI * i / n;
        disc(p, color, color, x + r * cos(a), y + r * sin(a), radius);
    }
}

/* Elliptical stone voussoirs or riveted segments of a pressure bulkhead. */
static void arch(Plate *p, double x, double y, double rx, double ry, double depth, int n) {
    for (int i = 0; i < n; ++i) {
        double a = i * PI / n, b = (i + 1) * PI / n;
        bool key = i == n / 2;
        double u = rx + depth, v = ry + depth + (key ? 0.24 * depth : 0);
        quad(p,
             key     ? BRASS
             : i % 3 ? STONE
                     : SHADE,
             INK, x + rx * cos(a), y - ry * sin(a), x + rx * cos(b), y - ry * sin(b), x + u * cos(b),
             y - v * sin(b), x + u * cos(a), y - v * sin(a));
        double m = (a + b) * 0.5;
        if (p->metal || key)
            disc(p, MID, INK, x + (rx + u) * .5 * cos(m), y - (ry + v) * .5 * sin(m), depth * .085);
        else
            for (int j = 1; j <= 3; ++j) {
                double t = a + (b - a) * j * .13;
                line(p, FAINT, x + (rx + depth * .1) * cos(t), y - (ry + depth * .1) * sin(t),
                     x + (rx + depth * .75) * cos(t + .035), y - (ry + depth * .75) * sin(t + .035));
            }
    }
}

static void lamp(Plate *p, double x, double y, double s, bool lit) {
    line(p, INK, x, -p->half_h, x, y - 21 * s);
    for (double v = y - 24 * s; v > -p->half_h; v -= 8 * s) oval(p, STONE, INK, x, v, 1.6 * s, 3.8 * s);
    quad(p, SHADE, INK, x - 13 * s, y - 12 * s, x - 4 * s, y - 21 * s, x + 4 * s, y - 21 * s, x + 13 * s,
         y - 12 * s);
    box(p, lit ? GLOW : SHADE, INK, x - 9 * s, y - 12 * s, 18 * s, 25 * s);
    if (lit) {
        oval(p, STAR, BRASS, x, y + 2 * s, 4 * s, 8 * s);
        for (int j = -1; j <= 1; ++j)
            for (int side = -1; side <= 1; side += 2)
                line(p, BRASS, x + side * 13 * s, y + j * 6 * s, x + side * 21 * s, y + j * 10 * s);
    }
    for (int side = -1; side <= 1; side += 2) {
        line(p, INK, x + side * 6 * s, y - 12 * s, x + side * 6 * s, y + 13 * s);
        line(p, MID, x + side * 9 * s, y - 11 * s, x - side * 9 * s, y + 12 * s);
    }
    box(p, BRASS, INK, x - 12 * s, y + 13 * s, 24 * s, 4 * s);
    disc(p, SHADE, INK, x, y + 20 * s, 3 * s);
}

static void crate(Plate *p, double x, double y, double s) {
    double w = 62 * s, h = 48 * s, u = (x < 0 ? 1 : -1) * w * .33, v = -h * .24;
    for (int j = 0; j < 7; ++j) line(p, FAINT, x + u - j * s, y + j * s, x + w + u + j * s, y + j * s);
    quad(p, SHADE, INK, x, y, x, y - h, x + u, y - h + v, x + u, y + v);
    quad(p, PAPER, INK, x, y - h, x + u, y - h + v, x + w + u, y - h + v, x + w, y - h);
    quad(p, SHADE, INK, x + w, y - h, x + w + u, y - h + v, x + w + u, y + v, x + w, y);
    box(p, STONE, EDGE, x, y - h, w, h);
    for (int k = 1; k < 7; ++k) {
        double a = x + w * k / 7;
        line(p, MID, a, y - h, a, y);
        line(p, FAINT, a, y - h, a + u, y - h + v);
    }
    for (int i = 0; i < 11; ++i) {
        double a = x + (6 + pick(p, 50)) * s, b = y - (5 + pick(p, 22)) * s;
        line(p, FAINT, a, b, a, b - (4 + pick(p, 11)) * s);
    }
    quad(p, SHADE, INK, x, y - h, x + 7 * s, y - h, x + w, y, x + w - 7 * s, y);
    quad(p, STONE, INK, x, y, x, y - 6 * s, x + w, y - h, x + w, y - h + 6 * s);
    for (int k = 0; k < 2; ++k) {
        double b = y - (k ? h : 4 * s);
        box(p, SHADE, INK, x, b, w, 4 * s);
        disc(p, INK, INK, x + 3 * s, b + 2 * s, s);
        disc(p, INK, INK, x + w - 3 * s, b + 2 * s, s);
    }
}

static void barrel(Plate *p, double x, double y, double s) {
    oval(p, SHADE, MID, x + 6 * s, y + 4 * s, 31 * s, 7 * s);
    for (int j = 0; j < 8; ++j) {
        double t = PI * j / 8, u = t + PI / 8;
        double a = cos(t), b = cos(u), v = sin(t), w = sin(u);
        Tone fill = j < 2 ? SHADE : j < 6 ? STONE : PAPER;
        quad(p, fill, MID, x + 21 * a * s, y + (5 * v - 63) * s, x + 21 * b * s, y + (5 * w - 63) * s,
             x + 26 * b * s, y + (6 * w - 31) * s, x + 26 * a * s, y + (6 * v - 31) * s);
        quad(p, fill, MID, x + 26 * a * s, y + (6 * v - 31) * s, x + 26 * b * s, y + (6 * w - 31) * s,
             x + 21 * b * s, y + 5 * w * s, x + 21 * a * s, y + 5 * v * s);
        for (int k = 0; k < 3; ++k) {
            double c = y + (k * 23 - 56) * s, r = (k == 1 ? 27 : 23) * s;
            quad(p, SHADE, INK, x + a * r, c + v * 6 * s, x + b * r, c + w * 6 * s, x + b * r, c + (w * 6 + 4) * s,
                 x + a * r, c + (v * 6 + 4) * s);
        }
    }
    oval(p, STONE, INK, x, y - 63 * s, 22 * s, 6 * s);
    oval(p, SHADE, MID, x, y - 63 * s, 18 * s, 4 * s);
    disc(p, BRASS, INK, x - 7 * s, y - 63 * s, 2 * s);
}

/* Survey instrument on a braced tripod. Each band is a tilted orbital ellipse. */
static void armillary(Plate *p, double x, double y, double s) {
    double top = y - 114 * s;
    oval(p, SHADE, MID, x, y, 47 * s, 7 * s);
    for (int i = -1; i <= 1; ++i) {
        double u = x + 35 * i * s, v = y + (i == 0 ? 6 : -3) * s;
        quad(p, SHADE, EDGE, x - 3 * s, y - 57 * s, x + 3 * s, y - 57 * s, u + 2 * s, v, u - 2 * s, v);
        box(p, BRASS, INK, u - 4 * s, v - 4 * s, 8 * s, 4 * s);
    }
    box(p, BRASS, INK, x - 5 * s, y - 77 * s, 10 * s, 24 * s);
    oval(p, STONE, INK, x, y - 57 * s, 18 * s, 4 * s);
    disc(p, BRASS, INK, x, top, 44 * s);
    disc(p, PAPER, INK, x, top, 40 * s);
    bolts(p, x, top, 42 * s, 36, .8 * s, MID);
    for (int half = 1; half >= 0; --half) {
        if (!half) {
            disc(p, SEA, INK, x, top, 22 * s);
            for (int j = 1; j < 3; ++j) oval(p, SEA, FOAM, x, top, (22 - 7 * j) * s, 22 * s);
            line(p, INK, x - 20 * s, top - 51 * s, x + 20 * s, top + 51 * s);
        }
        for (int j = -1; j <= 1; j += 2) {
            disc(p, BRASS, INK, x + 20 * j * s, top + 51 * j * s, 3.5 * s);
            for (int i = half * 30; i < (half + 1) * 30; ++i) {
                double a = i * PI / 30, b = a + PI / 30;
                double u = x + 48 * s * cos(a), v = top + s * (j * 19 * cos(a) + 10 * sin(a));
                double m = x + 48 * s * cos(b), n = top + s * (j * 19 * cos(b) + 10 * sin(b));
                quad(p, j == 1 ? BRASS : RUST, INK, u, v, m, n, m, n + 3 * s, u, v + 3 * s);
            }
        }
    }
}

/* Celestial chart through a glazed observation port. */
static void sky(Plate *p, double x, double y, double r) {
    disc(p, NIGHT, EDGE, x, y, r);
    for (int i = 0; i < 155; ++i) {
        double a = pick(p, 6283) * .001, d = r * sqrt(pick(p, 10000) * .0001) * .98;
        double u = x + d * cos(a), v = y + d * sin(a);
        if (i % 19 == 0) {
            line(p, STAR, u - 3, v, u + 3, v);
            line(p, STAR, u, v - 4, u, v + 4);
        } else
            disc(p, i % 4 ? STAR : BRASS, STAR, u, v, .55);
    }
    double a = x - r * .15, b = y + r * .04, rad = r * .47;
    disc(p, SEA, STAR, a, b, rad);
    for (int i = -13; i <= 13; ++i) {
        double u = i * rad / 14, d = sqrt(rad * rad - u * u);
        line(p, i % 3 ? FOAM : STAR, a - d, b + u, a + d, b + u);
    }
    /* Night hemisphere and two arcs of the ring system. */
    for (int i = -15; i <= 15; ++i) {
        double t = i * rad / 15.1, d = sqrt(rad * rad - t * t);
        line(p, NIGHT, a + d * .44, b + t, a + d, b + t);
    }
    for (int k = 0; k < 3; ++k) {
        for (int i = 0; i < 96; ++i) {
            double t = 2 * PI * i / 96, u = t + PI / 48;
            if (i >= 48 && fabs(cos(t)) < .56) continue;
            double w = rad * (1.57 + k * .085);
            line(p, k == 1 ? BRASS : STAR, a + w * cos(t), b + w * (.22 * sin(t) - .31 * cos(t)), a + w * cos(u),
                 b + w * (.22 * sin(u) - .31 * cos(u)));
        }
    }
    disc(p, BRASS, STAR, x + .54 * r, y - .55 * r, .092 * r);
}

static void oculus(Plate *p, double x, double y, double r) {
    disc(p, SHADE, EDGE, x, y, r + 18);
    disc(p, STONE, INK, x, y, r + 14);
    bolts(p, x, y, r + 9, 28, 1.8, INK);
    disc(p, BRASS, INK, x, y, r + 4);
    sky(p, x, y, r);
    for (int i = 0; i < 8; ++i) {
        double a = i * PI / 4;
        line(p, BRASS, x + r * cos(a), y + r * sin(a), x + r * .86 * cos(a), y + r * .86 * sin(a));
    }
}

static void machine(Plate *p, bool on, bool gate) {
    Tone active = on ? JADE : RUST;
    for (int i = -1; i <= 1; i += 2) {
        double x = i * 92.0;
        box(p, SHADE, INK, x - 17, -121, 34, 269);
        box(p, STONE, MID, x - 9, -118, 7, 264);
        for (int j = -2; j <= 2; ++j) {
            box(p, SHADE, INK, x - 21, 52 * j, 42, 10);
            for (int k = -1; k <= 1; k += 2) disc(p, INK, INK, x + k * 14, 52 * j + 5, 1.7);
        }
        disc(p, PAPER, EDGE, x, -54, 21);
        for (int k = 0; k < 9; ++k) {
            double t = PI * (.1 + .1 * k);
            line(p, MID, x + 13 * cos(t), -54 - 13 * sin(t), x + 17 * cos(t), -54 - 17 * sin(t));
        }
        line(p, RUST, x, -54, x + (on ? 11 : -11), -65);
        disc(p, INK, INK, x, -54, 2);
    }
    box(p, SHADE, EDGE, -64, -79, 128, 227);
    box(p, STONE, INK, -59, -75, 118, 217);
    for (int i = -4; i <= 4; ++i) box(p, MID, INK, i * 11 - 2, 96, 4, 33);
    disc(p, SHADE, EDGE, 0, 7, 77);
    bolts(p, 0, 7, 69, 24, 2.2, INK);
    disc(p, PAPER, INK, 0, 7, 62);
    disc(p, active, EDGE, 0, 7, 54);
    disc(p, STONE, INK, 0, 7, 47);
    for (int i = 0; i < 8; ++i) {
        double t = i * PI / 4 + (on ? PI / 8 : 0), x = cos(t), y = sin(t);
        quad(p, active, INK, -y * 4, 7 + x * 4, x * 50 - y * 3, 7 + y * 50 + x * 3, x * 50 + y * 3,
             7 + y * 50 - x * 3, y * 4, 7 - x * 4);
    }
    disc(p, BRASS, INK, 0, 7, 18);
    disc(p, INK, EDGE, 0, 7, gate ? 8 : 5);
    if (gate) box(p, INK, INK, -4, 7, 8, 13);
    for (int j = -1; j <= 1; ++j) disc(p, j == (on ? 1 : -1) ? active : SHADE, INK, j * 14, -95, 4);
}

static void shelves(Plate *p, double x, double w) {
    box(p, SHADE, INK, x, -86, w, 226);
    for (int row = 0; row < 6; ++row) {
        double b = 135 - row * 36;
        for (double a = x + 6; a < x + w - 12;) {
            double u = 4 + pick(p, 7), h = 16 + pick(p, 15);
            box(p, pick(p, 8) == 1 ? RUST : pick(p, 2) ? STONE : SHADE, MID, a, b - h, u, h);
            line(p, BRASS, a + 1, b - 6, a + u - 1, b - 6);
            line(p, FAINT, a + 1, b - h + 3, a + u - 1, b - h + 3);
            a += u + 1;
        }
        box(p, STONE, INK, x - 2, b, w + 4, 5);
    }
}

static void passage(Plate *p, double x, bool shut, bool stair, unsigned style) {
    if (style && !shut) {
        /* The rectangular lintel and chamfered hatch have their own profiles
         * all the way down the corridor. */
        box(p, NIGHT, EDGE, x - 77, -109, 154, 259);
        for (int k = 0; k < 5; ++k) {
            double s = pow(.68, k), width = 68 * s;
            box(p, SHADE, INK, x - width, -89 * s, 2 * width, 239 * s);
            for (int side = -1; side <= 1; side += 2) {
                double u = x + side * width;
                box(p, STONE, INK, u - 9 * s, -92 * s, 18 * s, 242 * s);
                if (style == 2) {
                    quad(p, SHADE, INK, u, -40 * s, u, -68 * s, x + side * 42 * s, -94 * s, x + side * 14 * s,
                         -94 * s);
                    box(p, GLOW, INK, u - 4 * s, -25 * s, 8 * s, 60 * s);
                    for (int j = 0; j < 4; ++j) disc(p, BRASS, INK, u, (47 + 25 * j) * s, 3 * s);
                } else {
                    box(p, RUST, INK, u - 12 * s, 100 * s, 24 * s, 16 * s);
                    box(p, RUST, INK, u - 12 * s, -67 * s, 24 * s, 12 * s);
                }
                line(p, MID, u, 150 * s, x + .68 * side * width, 102 * s);
            }
            box(p, style == 1 ? RUST : STONE, INK, x - 83 * s, -103 * s, 166 * s, 16 * s);
            box(p, style == 1 ? BRASS : GLOW, INK, x - 23 * s, -100 * s, 46 * s, 10 * s);
        }
        box(p, NIGHT, INK, x - 12, -15, 24, 48);
        if (stair)
            for (int i = 0; i < 12; ++i) {
                double s = 1 / (1 + .095 * i);
                box(p, STONE, INK, x - 58 * s, 150 * s - 10 * s * s, 116 * s, 10 * s * s);
            }
        return;
    }
    disc(p, SHADE, INK, x, -40, 69);
    box(p, SHADE, SHADE, x - 69, -40, 138, 190);
    arch(p, x, -40, 69, 69, 17, 15);
    if (shut) {
        for (int k = -6; k <= 6; ++k) {
            double a = k * 10.0;
            line(p, INK, x + a, -40 - sqrt(69 * 69 - a * a), x + a, 150);
        }
        for (int k = 0; k < 3; ++k) box(p, MID, INK, x - 68, 8 + 57 * k, 136, 8);
        disc(p, RUST, EDGE, x, 49, 12);
    } else {
        /* The receding passage shares the room's horizon. */
        for (int k = 0; k < 5; ++k) {
            double s = pow(.71, k);
            if (k > 0) {
                for (int i = 0; i < 7; ++i) {
                    double t = (i + .5) * PI / 7;
                    line(p, MID, x + 66 * s * cos(t), s * (-38 - 66 * sin(t)), x + 89 * s * cos(t),
                         s * (-52 - 89 * sin(t)));
                }
            }
            for (int j = -1; j <= 1; j += 2) {
                double u = j * 66 * s;
                box(p, STONE, INK, x + u - 3 * s, -38 * s, 6 * s, 188 * s);
                line(p, MID, x + u, 150 * s, x + u * .71, 150 * s * .71);
            }
            arch(p, x, -38 * s, 63 * s, 63 * s, 6 * s, 9);
            if (!stair) line(p, MID, x - 63 * s, 150 * s, x + 63 * s, 150 * s);
        }
        if (stair) {
            for (int k = 0; k < 12; ++k) {
                double s = 1 / (1 + .095 * k);
                box(p, STONE, INK, x - 62 * s, 150 * s - 10 * s * s, 124 * s, 10 * s * s);
            }
        }
        box(p, NIGHT, INK, x - 12, -10, 24, 44);
        line(p, BRASS, x - 4, 6, x + 4, 6);
    }
    for (int side = -1; side <= 1; side += 2) {
        double a = x + side * 78;
        box(p, STONE, EDGE, a - 9, -39, 18, 189);
        box(p, SHADE, INK, a - 13, -44, 26, 10);
        box(p, SHADE, INK, a - 13, 134, 26, 16);
        line(p, MID, a + 3, -34, a + 3, 134);
    }
}

static void passage_mark(Plate *p, double x, unsigned facing, bool stair) {
    Tone trim = (Tone)(DOOR_NORTH + facing);
    for (int side = -1; side <= 1; side += 2)
        box(p, trim, INK, x + side * 78 - 5, -32, 10, 151);
    box(p, stair ? SHADE : BRASS, INK, x - 24, -129, 48, 19);
    for (unsigned i = 0; i <= facing; ++i) {
        double a = x + ((double)i - facing * .5) * 9;
        box(p, trim, INK, a - 2.5, -126, 5, 12);
    }
}

/* At close range the joints, lamps and fluting lead the eye down the
 * passage. Skip subpixel work in the small previews on the survey plan. */
static void threshold(Plate *p, double x, unsigned style, unsigned motif) {
    if (p->scale < .6) return;
    Tone enamel = (Tone[]){JADE, FOAM, RUST, BRASS}[motif % 4];
    for (int side = -1; side <= 1; side += 2) {
        double post = x + side * (style ? 68 : 78);
        if (style != 2) {
            for (int j = -1; j <= 1; ++j) line(p, MID, post + j * 4, -30, post + j * 4, 94);
            box(p, enamel, INK, post - 8, 77, 16, 12);
            disc(p, BRASS, INK, post, 83, 3);
        }
        for (int k = 0; k < 4; ++k) {
            double s = pow(style ? .68 : .71, k);
            if (s * p->scale < .48) break;
            double next = style ? .68 : .71;
            double u = x + side * (style ? 59 : 63) * s;
            double v = x + side * (style ? 77 : 69) * s * next;
            for (int j = -1; j <= 3; ++j) {
                double y = j * 33 * s;
                line(p, MID, u, y, v, y * next);
            }
            if (k % 2 == 0) {
                box(p, enamel, INK, u - 4 * s, -21 * s, 8 * s, 32 * s);
                box(p, GLOW, INK, u - 2 * s, -17 * s, 4 * s, 24 * s);
            }
            line(p, INK, x + side * 43 * s, 150 * s, x + side * 43 * s * next, 150 * s * next);
        }
    }
    double y = style ? -111 : -120;
    disc(p, enamel, EDGE, x, y, 13);
    for (unsigned i = 0; i < 4 + motif % 5; ++i) {
        double a = i * 2 * PI / (4 + motif % 5);
        line(p, GLOW, x, y, x + 10 * cos(a), y + 10 * sin(a));
    }
    disc(p, BRASS, INK, x, y, 4);
}

/* Inverse-distance projection. A step changes the near bays more than the
 * far wall. Steps are bounded independently of the values in older saves. */
static double zscale(const Plate *p, double z) {
    return 1.0 / fmax(.08, z + p->step);
}

static void floor_grid(Plate *p, double s) {
    double b = 150 * s;
    for (int i = -6; i <= 6; ++i) {
        double x = i * 40.0;
        line(p, i % 4 ? FAINT : MID, x * s, b, x * p->half_h / 150, p->half_h);
    }
    for (int i = 0; i < 18; ++i) {
        double t = zscale(p, 1 - i * .069);
        if (150 * t > p->half_h) break;
        line(p, MID, -260 * t, 150 * t, 260 * t, 150 * t);
        for (int j = 0; j < 17; ++j) {
            double x = (pick(p, 460) - 230.0) * t, y = (152 + pick(p, 7)) * t;
            line(p, FAINT, x, y, x + t * (1 + pick(p, 9)), y);
        }
    }
    for (int i = -1; i <= 1; i += 2) {
        double a = i * 115.0, c = i * 144.0, h = p->half_h / 150;
        quad(p, SHADE, INK, a * s, b, c * s, b, c * h, p->half_h, a * h, p->half_h);
        for (int j = 0; j < 72; ++j) {
            double t = zscale(p, 1 - j * .019);
            if (150 * t > p->half_h) break;
            line(p, j % 5 ? MID : INK, a * t, 150 * t, c * t, 150 * t);
        }
    }
}

static void masonry(Plate *p) {
    int rows = p->metal ? 5 : 13;
    double h = 325.0 / rows, w = p->metal ? 86 : 54;
    for (int i = 0; i < rows; ++i) {
        double y = 150 - i * h;
        line(p, FAINT, -260, y, 260, y);
        for (double x = -258 + (i % 2) * w * .5; x < 260; x += w) {
            line(p, FAINT, x, y, x, y - h);
            if (p->metal) {
                for (int k = 0; k < 2; ++k) disc(p, MID, MID, x + 6, y - 6 - k * (h - 12), 1.4);
            } else {
                double a = x + pick(p, 34), b = y - pick(p, 15);
                line(p, FAINT, a, b, a + 3 + pick(p, 9), b - 1);
            }
        }
    }
    for (int i = -1; i <= 1; i += 2) {
        for (int k = 0; k < 3; ++k) {
            double x = i * (213 + k * 12);
            box(p, k == 1 ? SHADE : STONE, INK, x - 4, -152, 8, 302);
            for (int j = -2; j <= 2; ++j) box(p, SHADE, INK, x - 6, 62 * j, 12, 6);
        }
    }
    box(p, SHADE, INK, -260, 135, 520, 15);
}

#include "ds_room_art.inc"

static void wall_bay(Plate *p, double far_s, double near_s, int side, bool door, bool closed, unsigned panel) {
    double a = 260 * side * far_s, b = 260 * side * near_s;
    quad(p, STONE, INK, a, -120 * far_s, b, -120 * near_s, b, 150 * near_s, a, 150 * far_s);
    int n = p->metal ? 4 : 11;
    for (int j = 0; j < n; ++j) {
        double y = 150 - j * 270.0 / n;
        line(p, FAINT, a, y * far_s, b, y * near_s);
        int count = p->metal ? 2 : 4;
        for (int i = 0; i < count; ++i) {
            double s = far_s + (near_s - far_s) * (i + .25 + (j % 2) * .5) / count;
            line(p, FAINT, side * 260 * s, y * s, side * 260 * s, (y - 270.0 / n) * s);
            if (p->metal) disc(p, MID, MID, side * 266 * s, (y - 6) * s, 1.2 * s);
        }
    }
    for (int j = 0; j < 3; ++j) {
        double y = j == 0 ? 128 : -89 + j * 11;
        quad(p, j == 1 ? BRASS : SHADE, INK, a, y * far_s, b, y * near_s, b, (y + 6) * near_s, a, (y + 6) * far_s);
    }
    double f = far_s * .85 + near_s * .15, g = far_s * .15 + near_s * .85;
    a = 260 * side * f;
    b = 260 * side * g;
    if (door) {
        quad(p, closed ? SHADE : NIGHT, EDGE, a, -45 * f, b, -45 * g, b, 150 * g, a, 150 * f);
        for (int j = 0; j < 5; ++j) {
            double y = 132 - 6 * j;
            line(p, MID, a, y * f, b, y * g);
        }
        if (closed)
            for (int j = 0; j < 7; ++j) {
                double s = f + (g - f) * j / 7;
                line(p, INK, 260 * side * s, -45 * s, 260 * side * s, 150 * s);
            }
        quad(p, RUST, INK, a, -52 * f, b, -52 * g, b, -44 * g, a, -44 * f);
        line(p, BRASS, a, -43 * f, a, 148 * f);
    } else if (panel) {
        inset(p, a, b, f, g, panel == 1);
    } else if (p->metal) {
        quad(p, SHADE, INK, a, -41 * f, b, -41 * g, b, 62 * g, a, 62 * f);
        for (int j = 0; j < 11; ++j) {
            double y = -32 + 8 * j;
            line(p, INK, a, y * f, b, y * g);
        }
    } else {
        /* Narrow decorated hanging pennants. */
        double mid = (a + b) / 2, s = (f + g) / 2;
        quad(p, SHADE, INK, a, -58 * f, b, -58 * g, b, 42 * g, a, 42 * f);
        quad(p, STONE, INK, a, 42 * f, b, 42 * g, mid, 63 * s, mid, 63 * s);
        quad(p, RUST, RUST, a, -55 * f, b, -55 * g, b, -45 * g, a, -45 * f);
        double d = (b - a) * .34;
        quad(p, STONE, RUST, mid, -31 * s, mid + d, -3 * s, mid, 25 * s, mid - d, -3 * s);
        quad(p, RUST, RUST, mid, -24 * s, mid + d * .27, -3 * s, mid, 17 * s, mid - d * .27, -3 * s);
        quad(p, BRASS, RUST, mid - d * .78, -3 * s, mid, -8 * s, mid + d * .78, -3 * s, mid, 2 * s);
        for (int j = 1; j < 5; ++j) {
            double u = (b - a) * j / 5.0, z = f + (g - f) * j / 5;
            line(p, MID, a + u, 31 * z, a + u, 39 * z);
        }
    }
}

static void rib(Plate *p, double s, unsigned roof, bool end_wall) {
    if (roof)
        roof_frame(p, s, roof, end_wall);
    else
        arch(p, 0, -88 * s, 242 * s, 79 * s, 16 * s, p->metal ? 13 : 19);
    for (int side = -1; side <= 1; side += 2) {
        double x = side * 250 * s;
        if (roof == 1) {
            box(p, SHADE, EDGE, x - 12 * s, -101 * s, 24 * s, 251 * s);
            for (int j = 0; j < 4; ++j) {
                double y = (-98 + 72 * j) * s;
                box(p, RUST, INK, x - 15 * s, y, 30 * s, 13 * s);
                disc(p, BRASS, INK, x, y + 6 * s, 3 * s);
            }
            line(p, MID, x + 5 * s, -87 * s, x + 5 * s, 147 * s);
            continue;
        }
        box(p, STONE, EDGE, x - 9 * s, -89 * s, 18 * s, 239 * s);
        box(p, SHADE, INK, x - 6 * s, -82 * s, 4 * s, 220 * s);
        for (int j = 0; j < 4; ++j) {
            double y = j < 2 ? -92 + 8 * j : 112 + 10 * j;
            box(p, SHADE, INK, x - 15 * s, y * s, 30 * s, 7 * s);
            line(p, MID, x - 13 * s, (y + 2) * s, x + 13 * s, (y + 2) * s);
        }
        for (int j = 0; j < 7; ++j) {
            double y = -64 + 30 * j;
            if (p->metal)
                disc(p, INK, INK, x + 4 * s, y * s, 1.5 * s);
            else
                line(p, MID, x - 9 * s, y * s, x + 9 * s, y * s);
        }
    }
}

static void water(Plate *p, int level, double s) {
    double y = (150 - level * 1.24) * s, e = p->half_w;
    box(p, SEA, FOAM, -e, y, 2 * e, p->half_h - y);
    for (int i = 0; i < 240; ++i) {
        double t = pick(p, 1000) * .001, x = e * (pick(p, 2000) * .001 - 1);
        double v = y + t * (p->half_h - y), len = (3 + pick(p, 33)) * (.5 + t);
        line(p, i % 4 ? FOAM : PAPER, x, v, x + len, v);
    }
    for (int j = -1; j <= 1; j += 2)
        for (int i = 0; i < 20; ++i) {
            double x = j * (213 + pick(p, 25)) * s, v = y + i * 4 * s;
            line(p, i % 3 ? FOAM : GLOW, x - 11 * s, v, x + 8 * s, v);
        }
    for (int i = 0; i < 32; ++i) {
        double t = i / 32.0, v = y + (p->half_h - y) * t;
        for (int side = -1; side <= 1; side += 2) {
            double a = side * (150 + pick(p, 14) - 7) * s, r = (3 + pick(p, 13)) * s * (1 + t);
            line(p, i % 3 ? GLOW : BRASS, a - r, v, a + r, v);
        }
    }
}

static bool current_switch(const DsWorld *w) {
    for (uint32_t i = 0; i < w->vm.mech_state_count; ++i) {
        const DsMechStateEntry *m = &w->vm.mech_states[i];
        if (m->body_id == w->planet.body_id && m->mech_id == w->cur_mech->mech_id) return m->state != 0;
    }
    return w->cur_mech->init_state != 0;
}

int ds_door_bearing(const DsWorld *w, unsigned id) {
    if (!w->cur_level || id >= w->exit_count || w->exits[id].to_body_id != DS_NONE_U16) return -1;
    unsigned way = w->exits[id].way;
    if (way < 4) return (int)way;
    if (way > 5) return -1;
    /* Four-way hubs have a second arch on the south wall for stairs. */
    if (w->cur_space->space_kind == DS_SPACE_HUB) return 2;
    /* Elsewhere stairs occupy the first spare wall after the port window or machinery. */
    bool busy[4] = {0};
    for (unsigned i = 0; i < w->exit_count; ++i) {
        unsigned dir = w->exits[i].way;
        if (dir < 4) busy[dir] = true;
    }
    bool reserve = ds_world_at_port(w) || w->cur_mech || w->cur_space->space_kind == 6 ||
                   (w->cur_lock && w->cur_lock->level_id == w->cur_space->level_id &&
                    w->cur_lock->space_id == w->cur_space->space_id);
    for (int i = 0; i < 4; ++i) {
        if (busy[i]) continue;
        if (!reserve) return i;
        reserve = false;
    }
    return -1;
}

static void hall(Plate *p, const DsWorld *w, unsigned face, DsViewAnchors *anchors) {
    const DsExitView *ways[4] = {0};
    const DsExitView *front[2] = {0};
    unsigned ahead = 0;
    const DsExitView *stairs = NULL;
    for (uint32_t i = 0; i < w->exit_count; ++i) {
        const DsExitView *e = &w->exits[i];
        if (e->way < 4) {
            unsigned side = (e->way + 4 - face) % 4;
            if (!side && ahead < 2) front[ahead++] = e;
            ways[side] = e;
        }
        if (e->way == 4 || e->way == 5) stairs = e;
    }
    bool gate = w->cur_lock && w->cur_lock->level_id == w->cur_space->level_id &&
                w->cur_lock->space_id == w->cur_space->space_id;
    /* Give fixtures a fixed wall. Reserve the first free bearing for the
     * mechanism, lock or port, the next for stairs, then furnish spare walls. */
    unsigned free_wall = 0;
    for (unsigned i = 0; i < face; ++i) {
        if (!ways[(i + 4 - face) % 4]) ++free_wall;
    }
    bool port = ds_world_at_port(w);
    if (stairs && ahead == 1 && ds_door_bearing(w, (unsigned)(stairs - w->exits)) == (int)face)
        front[ahead++] = stairs;
    bool fixture = free_wall == 0 && !ahead;
    /* Stagger adjacent rooms, using the level seed to shift the sequence.
     * Choices must not depend on how many random strokes were clipped. */
    unsigned level = (uint32_t)(w->cur_level->seed >> 32);
    unsigned room = w->cur_space->space_id;
    unsigned corner = (face + (unsigned)(w->cur_space->seed >> 32)) % 4;
    const RoomStyle *style = &styles[((level >> 12) + 1 + room) % (sizeof(styles) / sizeof(styles[0]))];
    unsigned roof = port ? 0 : p->metal ? 2 : (level % 3 + room / 2) % 3;
    unsigned light = port ? 0 : style->light;
    unsigned feature = (style->feature + 5 * free_wall) % (6 + _countof(wall_pieces));
    bool wide = false;
    bool lit = !p->metal || w->vm.space_ch[DS_SPCH_POWER] > 0;
    double s = zscale(p, 1);
    /* Ceiling ribs and the receding longitudinal seams. */
    for (int i = 0; i <= 24; ++i) {
        double a = PI * i / 24, x = 254 * cos(a), y = -88 - 91 * sin(a);
        line(p, i % 4 ? FAINT : MID, x * s, y * s, x * 6, y * 6);
    }
    uint32_t wall_seed = p->seed;
    floor_grid(p, s);
    p->seed = wall_seed; /* Clipping floor rows must not reroll the sky or walls. */
    double scale = p->scale;
    p->scale *= s;
    box(p, STONE, MID, -260, -182, 520, 332);
    masonry(p);
    if (ahead) {
        for (unsigned i = 0; i < ahead; ++i) {
            bool shut = front[i]->state == 1 || front[i]->state == 2;
            double x = ahead == 1 ? 0 : i == 0 ? -97 : 97;
            bool stair = front[i] == stairs;
            passage(p, x, shut, stair, stair ? 0 : roof);
            if (!shut) threshold(p, x, stair ? 0 : roof, level + front[i]->link_id);
            passage_mark(p, x, face, stair);
            if (anchors) anchors->exits[front[i] - w->exits] = point(p, x, 101);
        }
    } else if (fixture && (gate || w->cur_mech)) {
        machine(p, gate ? ds_world_lock_is_solved(w, w->cur_lock->lock_id) : current_switch(w), gate);
        if (anchors) {
            if (gate)
                anchors->lock = point(p, 0, 103);
            else
                anchors->inspect = point(p, 0, 103);
        }
    } else if (fixture && (port || w->cur_space->space_kind == 6)) {
        oculus(p, 0, -9, 100);
        if (anchors && !w->cur_mech) anchors->inspect = point(p, 0, 111);
    } else if (stairs && ds_door_bearing(w, (unsigned)(stairs - w->exits)) == (int)face) {
        passage(p, 0, false, true, roof);
        threshold(p, 0, roof, level + stairs->link_id);
        passage_mark(p, 0, face, true);
        if (anchors) anchors->exits[stairs - w->exits] = point(p, 0, 101);
    } else {
        if (port || (fixture && w->cur_space->space_kind == 5))
            feature = 0;
        else if (fixture && w->vm.space_ch[DS_SPCH_WATER] && room % 2 == 0)
            feature = 4;
        wide = true;
        switch (feature) {
        case 0:
            for (int i = -1; i <= 1; ++i) shelves(p, i * 127 - 59, 118);
            break;
        case 1:
            clockwork(p);
            wide = false;
            break;
        case 2:
            conservatory(p);
            break;
        case 3:
            pipes(p);
            break;
        case 4:
            aquarium(p);
            break;
        case 5:
            oculus(p, 0, -22, 68);
            shelves(p, -201, 92);
            shelves(p, 109, 92);
            break;
        default:
            draw_piece(p, &wall_pieces[feature - 6], 0, 150, 1);
            wide = feature != 6;
            break;
        }
        if (anchors && !w->cur_mech) anchors->inspect = point(p, 0, 119);
    }
    if (ahead <= 1 && !wide) {
        if (port && !face && ahead) {
            oculus(p, 171, -17, 50);
            armillary(p, -165, 149, 1.15);
        } else if (port || corner == 1) {
            crate(p, -202, 150, 1.05);
            crate(p, -193, 92, .71);
        } else
            floor_piece(p, style->rear[corner % 2], -167, 149, .78);
        if (port || corner == 2) {
            barrel(p, 163, 144, 1.04);
            barrel(p, 201, 150, .82);
        } else
            floor_piece(p, style->rear[1 - corner % 2], 167, 149, .77);
    }
    p->scale = scale;
    for (int bay = 0; bay < 5; ++bay) {
        double a = zscale(p, 1 - .215 * bay), b = zscale(p, 1 - .215 * (bay + 1));
        if (a * 225 > p->half_w) break;
        for (int side = -1; side <= 1; side += 2) {
            const DsExitView *e = ways[side == 1 ? 1 : 3];
            unsigned panel = port ? 0 : (style->screen + bay / 2) % 3;
            wall_bay(p, a, b, side, bay == 1 && e, e && (e->state == 1 || e->state == 2), panel);
            if (anchors && bay == 1 && e) {
                int n = 0;
                for (uint32_t i = 0; i < w->exit_count; ++i) {
                    if (w->exits[i].way == e->way)
                        anchors->exits[i] = point(p, side * 250 * (a + b) / 2, (46 - 105 * n++) * a);
                }
            }
        }
        rib(p, a, roof, bay == 0);
    }
    for (int side = -1; side <= 1; side += 2) {
        if (light)
            pendant(p, side * 156 * s, -69 * s, 1.08 * s, light, lit);
        else
            lamp(p, side * 150 * s, -64 * s, 1.13 * s, lit);
    }
    double near_s = zscale(p, .61);
    if (port && fixture && !ways[3]) {
        armillary(p, -188 * near_s, 139 * near_s, near_s);
    } else if (!ways[3]) {
        floor_piece(p, style->corners[corner], -181 * near_s, 145 * near_s, near_s);
    }
    if (!ways[1] && (room % 2 || ways[3]))
        floor_piece(p, style->corners[(corner + 1) % 4], 177 * near_s, 146 * near_s, near_s);
    if (w->vm.space_ch[DS_SPCH_WATER]) water(p, w->vm.space_ch[DS_SPCH_WATER], s);
}

static void spire(Plate *p, double x, double y, double s) {
    double w = 18 * s;
    box(p, SHADE, INK, x - w, y - 102 * s, w * 2, 102 * s);
    for (int j = 1; j < 12; ++j) line(p, MID, x - w, y - 8 * s * j, x + w, y - 8 * s * j);
    box(p, STONE, INK, x - 22 * s, y - 106 * s, 44 * s, 9 * s);
    quad(p, RUST, INK, x - 23 * s, y - 106 * s, x, y - 149 * s, x + 23 * s, y - 106 * s, x, y - 103 * s);
    line(p, INK, x, y - 170 * s, x, y - 104 * s);
    for (int j = -1; j <= 1; ++j) box(p, NIGHT, INK, x + j * 10 * s - 2 * s, y - 88 * s, 4 * s, 14 * s);
}

static void landscape(Plate *p, unsigned water_level) {
    double e = p->half_w;
    if (p->metal) {
        box(p, NIGHT, NIGHT, -e, -p->half_h, 2 * e, p->half_h + 80);
        sky(p, 0, -p->half_h * .46, p->half_h * .54);
        for (int i = 0; i < 240; ++i)
            disc(p, STAR, STAR, e * (pick(p, 2000) * .001 - 1), -p->half_h * pick(p, 1000) * .001, .6);
    } else {
        double x = pick(p, 500) - 250.0;
        disc(p, GLOW, BRASS, x, -116, 71);
        for (int j = 0; j < 48; ++j) {
            double a = 2 * PI * j / 48;
            line(p, BRASS, x + 77 * cos(a), -116 + 77 * sin(a), x + 92 * cos(a), -116 + 92 * sin(a));
        }
        for (int j = 0; j < 48; ++j) {
            double a = pick(p, 1800) - 900.0, y = -60.0 - pick(p, 150);
            line(p, FAINT, a, y, a + pick(p, 150), y);
        }
    }
    for (int layer = 0; layer < 3; ++layer) {
        double y = 0;
        for (int i = -32; i < 32; ++i) {
            double x = 56.0 * i, v = layer * 50.0 - pick(p, 110) - 20;
            Tone edge = layer == 0 ? FAINT : layer == 1 ? MID : INK;
            Tone fill = layer == 0 ? PAPER : layer == 1 ? STONE : SHADE;
            quad(p, fill, fill, x, y, x + 56, v, x + 56, 120, x, 120);
            line(p, edge, x, y, x + 56, v);
            for (int j = 0; j < 9; ++j) {
                double a = x + 6 * j, b = y + (v - y) * j * 6 / 56;
                line(p, edge, a, b, a - 8, b + 5 + pick(p, 17));
            }
            y = v;
        }
    }
    double x = pick(p, 300) - 150.0;
    for (int i = -6; i <= 6; ++i) spire(p, x + i * 32, 85, .38 + pick(p, 65) * .01);
    spire(p, x, 85, 1.45);
    if (p->seed & 0x10000) {
        Plate q = local_plate(p, x < 0 ? 245 : -245, -126, .86);
        skyship(&q);
    }
    if (water_level)
        water(p, water_level, 85 / (150 - 1.24 * water_level));
    else {
        box(p, STONE, MID, -e, 85, 2 * e, p->half_h);
        for (int j = 0; j < 420; ++j) {
            double a = pick(p, 2400) - 1200.0, b = 85 + pick(p, 480);
            line(p, FAINT, a, b, a + pick(p, 22), b);
        }
    }
    double h = p->half_h;
    quad(p, PAPER, INK, -49, 86, 49, 86, h * .85, h, -h * .85, h);
    for (int j = 0; j < 22; ++j) {
        double t = j / 22.0, b = 86 + (h - 86) * t * t, a = 49 + (.85 * h - 49) * t * t;
        line(p, MID, -a, b, a, b);
    }
    for (int side = -1; side <= 1; side += 2) {
        double last_x = 0, last_y = 0;
        for (int j = 0; j < 8; ++j) {
            double t = j / 7.0, a = side * (49 + (.85 * h - 49) * t * t), b = 86 + (h - 86) * t * t;
            double s = (.22 + t * t) * zscale(p, 1);
            if (j > 0) {
                line(p, INK, last_x, last_y, a, b - 64 * s);
                line(p, MID, last_x, last_y + 4, a, b - 64 * s + 4);
            }
            box(p, SHADE, INK, a - 6 * s, b - 76 * s, 12 * s, 76 * s);
            oval(p, PAPER, INK, a, b - 76 * s, 6 * s, 2 * s);
            last_x = a;
            last_y = b - 64 * s;
        }
    }
    if (water_level) {
        /* A moored cutter beside the pier. */
        double a = -h * 1.33, b = 134, s = h / 230;
        quad(p, RUST, INK, a - 73 * s, b, a + 73 * s, b, a + 47 * s, b + 18 * s, a - 47 * s, b + 18 * s);
        line(p, INK, a, b, a, b - 148 * s);
        quad(p, PAPER, INK, a - 5 * s, b - 137 * s, a - 63 * s, b - 14 * s, a - 5 * s, b - 9 * s, a - 5 * s,
             b - 137 * s);
        quad(p, STONE, INK, a + 4 * s, b - 120 * s, a + 57 * s, b - 23 * s, a + 4 * s, b - 13 * s, a + 4 * s,
             b - 120 * s);
        line(p, BRASS, a - 60 * s, b + 6 * s, a + 59 * s, b + 6 * s);
        for (int j = 0; j < 14; ++j) {
            double u = a + (pick(p, 70) - 35.0) * s;
            line(p, j % 3 ? FOAM : RUST, u, b + (20 + j * 2) * s, u + 25 * s, b + (20 + j * 2) * s);
        }
    } else
        crate(p, -h * 1.25, h * .92, h / 210);
}

/* Average each 2x2 block in place. Some display drivers simply drop thin
 * strokes when StretchBlt downsamples a compatible bitmap. */
void ds_resolve_2x(uint32_t *pixels, int width, int height) {
    for (int y = 0; y < height; ++y) {
        const uint32_t *a = pixels + y * 4 * width, *b = a + 2 * width;
        for (int x = 0; x < width; ++x, a += 2, b += 2) {
            uint32_t rb = (a[0] & 0xff00ff) + (a[1] & 0xff00ff) + (b[0] & 0xff00ff) + (b[1] & 0xff00ff);
            uint32_t g = (a[0] & 0xff00) + (a[1] & 0xff00) + (b[0] & 0xff00) + (b[1] & 0xff00);
            pixels[y * width + x] = (((rb + 0x20002) >> 2) & 0xff00ff) | (((g + 0x200) >> 2) & 0xff00);
        }
    }
}

static void elevation(Plate p, const DsWorld *world, unsigned face, DsViewAnchors *anchors) {
    p.seed = (uint32_t)world->cur_space->seed ^ (uint32_t)(world->cur_space->seed >> 32) ^ (face * 0x9e3779b9u);
    if (world->cur_level) hall(&p, world, face, anchors);
    else landscape(&p, world->vm.space_ch[DS_SPCH_WATER]);
}

void ds_view_close(void) {
    ds_room3d_close();
}

static bool render_scene(HDC target, RECT area, const DsWorld *world, double bearing, int grid_x, int grid_y, bool dark,
                         DsViewAnchors *anchors, unsigned exit_id, double approach) {
    if (anchors) *anchors = (DsViewAnchors){0};
    int width = area.right - area.left, height = area.bottom - area.top;
    if (!world || !world->cur_space || width < 4 || height < 4) return false;
    if (ds_room3d_draw(target,area,world,bearing,grid_x,grid_y,dark,anchors,exit_id,approach)) return true;
    bool moving = exit_id < world->exit_count;
    int factor = (int64_t)width * height <= (moving ? 400000 : 2400000) ? 2 : 1;
    int w = width * factor, h = height * factor;
    HDC dc = CreateCompatibleDC(target);
    if (!dc) return false;
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void *pixels = NULL;
    HBITMAP bitmap = CreateDIBSection(target, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
    if (!bitmap) {
        DeleteDC(dc);
        return false;
    }
    HGDIOBJ old = SelectObject(dc, bitmap);
    Plate plate = {0};
    Plate *p = &plate;
    Selection selected = {N_COLORS, N_COLORS};
    p->selected = &selected;
    p->dc = dc;
    p->cx = w / 2;
    p->cy = h / 2;
    p->scale = fmin(w / 850.0, h / 505.0);
    p->half_w = w * .51 / p->scale;
    p->half_h = h * .51 / p->scale;
    p->step = (grid_y*cos(bearing*PI/2) - grid_x*sin(bearing*PI/2)) * .16;
    double lateral = grid_x * cos(bearing * PI / 2) + grid_y * sin(bearing * PI / 2);
    p->cx -= (int)lround(lateral * 42 * p->scale * zscale(p, 1));
    p->metal = world->cur_space->tech_tier >= 5;
    double base = floor(bearing);
    unsigned facing = (unsigned)((int)base + 4) & 3u;
    double angle = (bearing - base) * PI / 2;
    if (moving && approach > 0) {
        /* Interpolate the apparent size logarithmically to avoid a sudden
         * burst of acceleration at the last few feet of the approach. */
        p->step = (1 + p->step) * pow(.085 / (1 + p->step), approach) - 1;
        /* A road and a passage can share a bearing. Aim at the chosen doorway. */
        unsigned count = 0, slot = 0;
        for (unsigned i = 0; i < world->exit_count; ++i) {
            if (ds_door_bearing(world,i) != (int)facing) continue;
            if (i == exit_id) slot = count;
            ++count;
        }
        if (count == 2) {
            double align = approach * (2 - approach);
            p->cx -= (int)lround((slot ? 97 : -97) * align * p->scale * zscale(p, 1));
        }
    }
    const COLORREF *palette = dark ? nocturne : parchment;
    bool ok = false;
    int saved = SaveDC(dc);
    if (!saved) goto done;
    for (int i = 0; i < N_COLORS; ++i) {
        double weight = i == EDGE ? 2.4 : i == INK || i == RUST ? 1.65 : i == MID ? 1.1 : .73;
        COLORREF color = i < DOOR_NORTH ? palette[i] : ds_cardinal_color(i - DOOR_NORTH, dark);
        if (i == PAPER && world->vm.space_ch[DS_SPCH_LIGHT] < 45) color = palette[STONE];
        p->pen[i] = CreatePen(PS_SOLID, (int)fmax(1, lround(weight * p->scale)), color);
        p->brush[i] = CreateSolidBrush(color);
        if (!p->pen[i] || !p->brush[i]) goto done;
    }
    RECT bounds = {0, 0, w, h};
    FillRect(dc, &bounds, p->brush[PAPER]);
    if (angle > 0 && moving) {
        p->focal = w * .5;
        p->horizon = h * .5;
        int seam = (int)lround(p->focal * (1 + tan(PI / 4 - angle)));
        for (unsigned i = 0; i < 2; ++i) {
            double yaw = angle - i * PI / 2;
            p->yaw_sin = sin(yaw);
            p->yaw_cos = cos(yaw);
            int clip = SaveDC(dc);
            if (!clip) goto done;
            IntersectClipRect(dc, i ? seam : 0, 0, i ? w : seam, h);
            elevation(*p, world, (facing + i) % 4, NULL);
            RestoreDC(dc, clip);
            selected = (Selection){N_COLORS, N_COLORS};
        }
        /* Cover the join between the two wall elevations with a corner post. */
        p->yaw_sin = 0;
        double x = (seam - p->cx) / p->scale;
        double r = 18 * sin(2 * angle);
        box(p, SHADE, INK, x - r, -p->half_h, 2 * r, 2 * p->half_h);
        box(p, STONE, INK, x - r * .6, -p->half_h, r * 1.2, 2 * p->half_h);
        for (int i = -2; i <= 2; ++i) {
            double y = i * 96.;
            box(p, BRASS, INK, x - r * 1.2, y - 6, 2.4 * r, 12);
            disc(p, RUST, INK, x, y, r * .22);
        }
    } else {
        elevation(*p, world, facing, anchors);
        if (anchors) {
            POINT *pts[2 + DS_WORLD_MAX_EXITS] = {&anchors->inspect, &anchors->lock};
            for (unsigned i = 0; i < world->exit_count; ++i) pts[2 + i] = &anchors->exits[i];
            for (unsigned i = 0; i < 2 + world->exit_count; ++i) {
                POINT *a = pts[i];
                if (!a->x && !a->y) continue;
                a->x = area.left + a->x / factor;
                a->y = area.top + a->y / factor;
            }
        }
    }
    GdiFlush();
    if (factor == 2) ds_resolve_2x(pixels, width, height);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    ok = SetDIBitsToDevice(target, area.left, area.top, (DWORD)width, (DWORD)height, 0, 0, 0, (UINT)height, pixels,
                           &info, DIB_RGB_COLORS) != 0;
done:
    if (saved) RestoreDC(dc, saved);
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    for (int i = 0; i < N_COLORS; ++i) {
        if (p->pen[i]) DeleteObject(p->pen[i]);
        if (p->brush[i]) DeleteObject(p->brush[i]);
    }
    return ok;
}

bool ds_wireframe_walk(HDC target, RECT area, const DsWorld *world, double bearing, int x, int y, bool dark,
                       unsigned exit_id, double approach) {
    return render_scene(target, area, world, bearing, x,y, dark, NULL, exit_id, approach);
}

bool ds_wireframe_scene(HDC target, RECT area, const DsWorld *world, unsigned facing, int x, int y, bool dark,
                        DsViewAnchors *anchors) {
    return render_scene(target, area, world, facing & 3u, x,y, dark, anchors, UINT_MAX, 0);
}

bool ds_wireframe_draw(HDC target, RECT area, const DsWorld *world, unsigned facing, int x, int y, bool dark) {
    return ds_wireframe_scene(target, area, world, facing, x,y, dark, NULL);
}
