/* Private drawing vocabulary for ds_wireframe.c. A local origin keeps the
 * same piece usable in the foreground, in an alcove, or in a smaller bay. */
static Plate local_plate(const Plate *p, double x, double y, double scale) {
    POINT o = flat_point(p, x, y);
    Plate q = *p;
    q.cx = o.x;
    q.cy = o.y;
    q.scale *= scale;
    return q;
}

/* Front elevations are centered on x = 0 with the floor at y = 150. */
static void cog(Plate *p, double x, double y, double r, int count, double spin) {
    for (int i = 0; i < count; ++i) {
        double a = spin + 2 * PI * i / count, h = 1.42 / count;
        quad(p, BRASS, INK, x + .89 * r * cos(a - h), y + .89 * r * sin(a - h), x + r * cos(a - h * .72),
             y + r * sin(a - h * .72), x + r * cos(a + h * .72), y + r * sin(a + h * .72), x + .89 * r * cos(a + h),
             y + .89 * r * sin(a + h));
    }
    disc(p, BRASS, INK, x, y, .89 * r);
    disc(p, NIGHT, INK, x, y, .74 * r);
    for (int i = 0; i < 6; ++i) {
        double a = spin + i * PI / 3, u = cos(a) * r, v = sin(a) * r;
        quad(p, BRASS, INK, x + v * .05, y - u * .05, x + .78 * u + v * .05, y + .78 * v - u * .05,
             x + .78 * u - v * .05, y + .78 * v + u * .05, x - v * .05, y + u * .05);
    }
    disc(p, RUST, INK, x, y, r * .24);
    disc(p, GLOW, INK, x, y, r * .11);
}

static void clockwork(Plate *p) {
    for (int j = -1; j <= 1; j += 2) {
        for (int i = 0; i < 3; ++i) {
            double x = j * (74 + 17 * i), y = 50 + 28 * i;
            line(p, INK, x, -35, x, y);
            box(p, BRASS, INK, x - 5, y, 10, 32);
            for (int k = 0; k < 4; ++k) line(p, MID, x - 4, y + 6 * k + 5, x + 4, y + 6 * k + 5);
        }
    }
    box(p, SHADE, EDGE, -64, -15, 128, 165);
    box(p, NIGHT, INK, -53, -14, 106, 150);
    cog(p, -18, 78, 35, 18, .13);
    cog(p, 27, 97, 19, 11, .6);
    box(p, BRASS, INK, -4, 15, 8, 95);
    disc(p, BRASS, EDGE, 0, 110, 20);
    disc(p, GLOW, INK, 0, 110, 13);
    disc(p, BRASS, EDGE, 0, -33, 97);
    disc(p, NIGHT, INK, 0, -33, 91);
    bolts(p, 0, -33, 86, 48, 1.35, GLOW);
    disc(p, STONE, BRASS, 0, -33, 81);
    disc(p, NIGHT, INK, 0, -33, 57);
    for (int i = 0; i < 60; ++i) {
        double a = i * PI / 30, r = i % 5 ? 73 : 59;
        line(p, INK, r * cos(a), -33 + r * sin(a), 78 * cos(a), -33 + 78 * sin(a));
        if (i % 5 == 0) disc(p, RUST, INK, 67 * cos(a), -33 + 67 * sin(a), 4.4);
    }
    cog(p, -19, -42, 28, 17, .4);
    cog(p, 21, -35, 17, 10, .06);
    cog(p, 1, -10, 13, 9, .2);
    quad(p, GLOW, INK, -12, -23, 0, -38, 49, -85, 6, -29);
    quad(p, GLOW, INK, 8, -23, -5, -29, -53, -55, -1, -39);
    disc(p, RUST, INK, 0, -33, 8);
    disc(p, GLOW, INK, 0, -33, 3);
}

static void urn(Plate *p) {
    oval(p, SHADE, EDGE, 0, -4, 21, 4);
    quad(p, BRASS, INK, -11, -6, -20, -38, 20, -38, 11, -6);
    oval(p, RUST, INK, 0, -37, 23, 25);
    for (int j = -2; j <= 2; ++j) line(p, BRASS, 6 * j, -54, 8 * j, -25);
    box(p, BRASS, INK, -20, -27, 40, 5);
    box(p, BRASS, INK, -19, -61, 38, 8);
    oval(p, NIGHT, INK, 0, -61, 19, 4);
}

static void fern(Plate *p) {
    urn(p);
    for (int i = -3; i <= 3; ++i) {
        double x = 0, y = -61;
        for (int j = 1; j <= 10; ++j) {
            double t = j * .1, a = i * 19 * t, b = -61 - 103 * t + (14 + 8 * i * i) * t * t;
            line(p, JADE, x, y, a, b);
            for (int d = -1; d <= 1; d += 2) {
                double len = d * (11 - 6 * t);
                quad(p, JADE, MID, x, y, x + len * .55, y - 6, a + len, b - 6, a, b);
            }
            x = a;
            y = b;
        }
    }
}

static void conservatory(Plate *p) {
    disc(p, BRASS, EDGE, 0, -1, 117);
    disc(p, SEA, INK, 0, -1, 111);
    disc(p, GLOW, BRASS, 33, -47, 31);
    for (int i = -5; i <= 5; ++i) {
        double x = i * 20, y = sqrt(110 * 110 - x * x);
        line(p, MID, x, -1 - y, x, y - 1);
        line(p, MID, -y, x - 1, y, x - 1);
    }
    for (int k = -1; k <= 1; k += 2) {
        Plate q = local_plate(p, k * 78, 144, .92);
        fern(&q);
    }
    Plate q = local_plate(p, 0, 149, 1.54);
    fern(&q);
}

static void pipes(Plate *p) {
    for (int i = -9; i <= 9; ++i) {
        int j = abs(i);
        double x = i * 14, top = -120 + 23 * (j <= 5 ? j : 10 - j);
        box(p, j % 2 ? BRASS : SHADE, INK, x - 6, top, 12, top * -1 + 106);
        oval(p, NIGHT, INK, x, top, 6, 3);
        line(p, GLOW, x - 3, top + 5, x - 3, 95);
        box(p, NIGHT, INK, x - 5, top + 18, 10, 4);
        box(p, STONE, INK, x - 7, 12 + j * 3, 14, 5);
    }
    box(p, SHADE, EDGE, -122, 85, 244, 64);
    box(p, RUST, INK, -130, 79, 260, 10);
    for (int j = -1; j <= 1; j += 2) {
        box(p, STONE, INK, 109 * j - 8, 90, 16, 58);
        disc(p, BRASS, INK, 109 * j, 112, 6);
    }
    box(p, NIGHT, INK, -94, 95, 188, 43);
    for (int i = -14; i <= 14; ++i) {
        box(p, PAPER, INK, i * 6 - 3, 101, 6, 23);
        if ((i + 14) % 7 != 2 && (i + 14) % 7 != 6) box(p, NIGHT, INK, i * 6 + 1, 101, 4, 13);
    }
}

static void fish(Plate *p, int side, Tone c) {
    quad(p, c, EDGE, -20 * side, 0, -38 * side, -13, -34 * side, 0, -38 * side, 13);
    quad(p, c, INK, 8 * side, -5, -13 * side, -19, -8 * side, -9, -17 * side, -5);
    oval(p, c, EDGE, 0, 0, 22, 11);
    for (int i = -2; i <= 0; ++i) line(p, INK, i * 6 * side, -8, (i * 6 - 3) * side, 7);
    disc(p, NIGHT, INK, 13 * side, -2, 3);
    disc(p, STAR, STAR, 14 * side, -3, 1);
}

static void aquarium(Plate *p) {
    box(p, BRASS, EDGE, -184, -101, 368, 212);
    box(p, NIGHT, INK, -175, -91, 350, 192);
    for (int i = 0; i < 110; ++i) {
        double x = pick(p, 320) - 168.0, y = pick(p, 180) - 86.0;
        line(p, FOAM, x, y, x + pick(p, 14), y);
    }
    for (int i = -8; i <= 8; ++i) {
        int n = 3 + (i * i) % 9;
        double x = i * 20, y = 98;
        for (int j = 0; j < n; ++j) {
            double a = i * 20 + 6 * sin(i + j), b = y - 11;
            line(p, JADE, x, y, a, b);
            oval(p, JADE, MID, a + (j % 2 ? 4 : -4), b, 4, 8);
            x = a;
            y = b;
        }
    }
    for (int i = -2; i <= 2; ++i) {
        Plate q = local_plate(p, 55 * i, i % 2 ? 10 : -43, i == 0 ? 1.3 : .75);
        fish(&q, i % 2 ? 1 : -1, i % 2 ? BRASS : RUST);
        for (int j = 0; j < 4; ++j)
            disc(p, NIGHT, FOAM, 55 * i + 23 + 4 * sin(j), (i % 2 ? 0 : -50) - j * 9, 2 + j * .3);
    }
    for (int i = -4; i <= 4; ++i) {
        for (int j = -1; j <= 1; j += 2) disc(p, INK, INK, i * 40, 5 + j * 101, 2);
    }
    for (int j = -1; j <= 1; j += 2) box(p, SHADE, INK, j * 111 - 12, 111, 24, 38);
}

static void candlestand(Plate *p) {
    box(p, BRASS, INK, -5, -104, 10, 100);
    for (int j = 0; j < 3; ++j) oval(p, BRASS, INK, 0, -6 - j * 7, 24 - 6 * j, 5);
    for (int i = -2; i <= 2; ++i) {
        double x = i * 19, y = -116 + 9 * abs(i);
        line(p, INK, x, y, x, -79);
        line(p, INK, x, -79, 0, -54);
        line(p, BRASS, x + 2, -79, 2, -54);
        oval(p, BRASS, INK, x, y, 10, 4);
        box(p, PAPER, INK, x - 4, y - 22, 8, 21);
        oval(p, GLOW, BRASS, x, y - 30, 5, 9);
        line(p, RUST, x, y - 22, x, y - 30);
    }
    disc(p, RUST, INK, 0, -58, 9);
}

static void specimen(Plate *p) {
    box(p, STONE, INK, -23, -52, 46, 51);
    box(p, SHADE, INK, -30, -9, 60, 8);
    box(p, BRASS, EDGE, -36, -56, 72, 7);
    disc(p, NIGHT, EDGE, 0, -110, 31);
    box(p, NIGHT, NIGHT, -30, -110, 60, 52);
    for (int i = -1; i <= 1; i += 2) line(p, INK, 31 * i, -110, 31 * i, -56);
    for (int i = -1; i <= 1; i += 2) {
        quad(p, BRASS, RUST, 0, -103, 24 * i, -125, 19 * i, -98, 0, -87);
        oval(p, RUST, BRASS, 10 * i, -85, 9, 12);
        for (int j = 0; j < 4; ++j) {
            line(p, NIGHT, 0, -95, i * (22 - j), -121 + j * 7);
            line(p, NIGHT, 0, -95, i * (6 + j * 4), -76 - j * 2);
        }
        disc(p, SEA, GLOW, 13 * i, -108, 4);
        disc(p, NIGHT, BRASS, 12 * i, -83, 3);
        line(p, FOAM, 0, -104, i * 9, -122);
        disc(p, GLOW, BRASS, i * 9, -122, 1.3);
    }
    oval(p, GLOW, INK, 0, -97, 2, 13);
    disc(p, BRASS, INK, 0, -111, 3);
    line(p, FOAM, -24, -112, -24, -72);
    disc(p, BRASS, INK, 0, -145, 5);
}

/* A fixed vocabulary of drawing operations, with bounded repeats. */
enum { BLOCK, ROUND, STROKE, PANEL, SPOKES, STUDS, PETALS, GEAR, PAIR = 8 };
typedef struct {
    uint8_t op, fill, edge;
    int16_t x, y, a, b, c, d, e, f;
    uint8_t repeats;
    int16_t dx, dy;
} Mark;

typedef struct {
    const Mark *marks;
    size_t count;
    void (*draw)(Plate *);
} Prop;

typedef struct {
    uint8_t light, screen, feature, corners[4], rear[2];
} RoomStyle;

#define SHAPE(name) {name, sizeof(name) / sizeof(name[0]), NULL}
#include "ds_room_data.inc"
#undef SHAPE

static void draw_piece(Plate *p, const Prop *piece, double x, double y, double s) {
    Plate q = local_plate(p, x, y, s);
    if (piece->draw) piece->draw(&q);
    for (size_t i = 0; i < piece->count; ++i) {
        const Mark *m = &piece->marks[i];
        for (int side = 1; side >= (m->op & PAIR ? -1 : 1); side -= 2) {
            int dx = 0, dy = 0;
            for (int k = 0; k == 0 || k < m->repeats; ++k, dx += m->dx, dy += m->dy) {
                int u = side * (m->x + dx), v = m->y + dy;
                Tone fill = (Tone)m->fill, edge = (Tone)m->edge;
                switch (m->op & ~PAIR) {
                case BLOCK:
                    box(&q, fill, edge, u, v, side * m->a, m->b);
                    break;
                case ROUND:
                    oval(&q, fill, edge, u, v, m->a, m->b);
                    break;
                case STROKE:
                    line(&q, edge, u, v, side * (m->a + dx), m->b + dy);
                    break;
                case PANEL:
                    quad(&q, fill, edge, u, v, side * (m->a + dx), m->b + dy, side * (m->c + dx), m->d + dy,
                         side * (m->e + dx), m->f + dy);
                    break;
                case GEAR:
                    cog(&q, u, v, m->a, m->c, m->d * PI / 180);
                    break;
                case STUDS:
                    if (q.scale * m->b >= .75) bolts(&q, u, v, m->a, m->c, m->b, fill);
                    break;
                case SPOKES:
                case PETALS:
                    for (int j = 0; j < m->c; ++j) {
                        double angle = 2 * PI * j / m->c + m->d * PI / 180;
                        double a = cos(angle), b = sin(angle);
                        if ((m->op & ~PAIR) == SPOKES)
                            line(&q, edge, u + m->a * a, v + m->a * b, u + m->b * a, v + m->b * b);
                        else {
                            double mid = (m->a + m->b) * .5;
                            quad(&q, fill, edge, u + m->a * a, v + m->a * b,
                                 u + mid * a - m->e * b, v + mid * b + m->e * a,
                                 u + m->b * a, v + m->b * b, u + mid * a + m->e * b, v + mid * b - m->e * a);
                        }
                    }
                    break;
                }
            }
        }
    }
}

static void floor_piece(Plate *p, unsigned id, double x, double y, double s) {
    if (id < _countof(props)) draw_piece(p, &props[id], x, y, s);
}

/* New light silhouettes share the hanging lamp's attachment point. */
static void pendant(Plate *p, double x, double y, double s, unsigned style, bool lit) {
    line(p, INK, x, -p->half_h, x, y - 19 * s);
    Plate q = local_plate(p, x, y, s);
    Tone light = lit ? GLOW : SHADE;
    if (style == 1) {
        disc(&q, light, INK, 0, 0, 18);
        oval(&q, light, MID, 0, 0, 8, 18);
        for (int j = -1; j <= 1; j += 2) box(&q, BRASS, INK, -7, 17 * j - 3, 14, 6);
        box(&q, RUST, INK, -2, 20, 4, 14);
        disc(&q, BRASS, INK, 0, 35, 4);
    } else {
        for (int j = -1; j <= 1; j += 2) {
            line(&q, INK, 0, -21, 25 * j, 15);
            box(&q, BRASS, INK, 17 * j - 4, 4, 8, 10);
            disc(&q, light, INK, 17 * j, 0, 6);
        }
        quad(&q, light, INK, 0, -19, 12, -3, 0, 18, -12, -3);
        line(&q, BRASS, 0, -19, 0, 18);
        oval(&q, BRASS, INK, 0, 15, 26, 4);
        for (int j = -2; j <= 2; ++j) {
            line(&q, INK, j * 9, 18, j * 9, 33 - abs(j) * 5);
            disc(&q, JADE, INK, j * 9, 33 - abs(j) * 5, 2.5);
        }
    }
}

/* A fretwork screen or a lit wall recess, projected between two ribs. */
static void inset(Plate *p, double a, double b, double f, double g, bool window) {
    quad(p, NIGHT, INK, a, -55 * f, b, -55 * g, b, 80 * g, a, 80 * f);
    for (int j = 0; j < 3; ++j) {
        double y = -52 + j * 44;
        quad(p, window ? SEA : SHADE, INK, a, y * f, b, y * g, b, (y + 37) * g, a, (y + 37) * f);
        for (int k = 0; k < 3; ++k) {
            double u = k / 3., v = (k + 1) / 3.;
            double l = a + (b - a) * u, r = a + (b - a) * v, near_s = f + (g - f) * v, far_s = f + (g - f) * u;
            if (window) {
                line(p, FOAM, l, y * far_s, r, (y + 37) * near_s);
                line(p, BRASS, l, (y + 37) * far_s, r, y * near_s);
            } else {
                double m = (l + r) / 2, s = (near_s + far_s) / 2;
                quad(p, k == j ? RUST : STONE, INK, l, (y + 19) * far_s, m, y * s, r, (y + 19) * near_s, m,
                     (y + 37) * s);
            }
        }
    }
}

static void skyship(Plate *p) {
    /* Envelope gores, aft fins, suspension cables and the passenger gondola. */
    for (int i = -1; i <= 1; i += 2) {
        quad(p, RUST, EDGE, 54, 0, 74, 39 * i, 101, 39 * i, 87, 0);
        line(p, BRASS, 66, 14 * i, 95, 32 * i);
        line(p, INK, 59 * i, 16, 31 * i, 50);
        line(p, INK, 32 * i, 20, 22 * i, 50);
    }
    oval(p, STONE, EDGE, 0, 0, 88, 33);
    for (int i = -2; i <= 2; ++i) {
        for (int j = 0; j < 22; ++j) {
            double a = j * PI / 22, b = (j + 1) * PI / 22;
            line(p, i ? MID : INK, 88 * cos(a), i * 11 * sin(a), 88 * cos(b), i * 11 * sin(b));
        }
    }
    for (int i = -2; i <= 2; ++i) {
        double x = i * 27, h = 33 * sqrt(1 - x * x / (88 * 88));
        box(p, i ? RUST : BRASS, INK, x - 3, -h, 6, h * 2);
    }
    disc(p, BRASS, INK, 0, 0, 14);
    disc(p, NIGHT, INK, 0, 0, 11);
    quad(p, GLOW, BRASS, 0, -10, 4, 0, 0, 10, -4, 0);
    quad(p, RUST, INK, -41, 50, 39, 50, 26, 65, -28, 65);
    box(p, SHADE, INK, -36, 43, 62, 10);
    for (int i = -3; i <= 2; ++i) box(p, GLOW, INK, i * 9 - 3, 45, 6, 5);
    oval(p, STONE, INK, 41, 50, 3, 13);
}

static void roof_frame(Plate *p, double s, unsigned style, bool end_wall) {
    Plate q = local_plate(p, 0, 0, s);
    for (int j = -1; j <= 1; j += 2) {
        double x = 250 * j;
        if (style == 1) {
            /* Timber king-post truss. */
            quad(&q, SHADE, INK, 0, -185, x, -96, x, -78, 0, -166);
            if (end_wall) continue;
            for (int i = 0; i < 4; ++i) {
                double a = i * 52 * j;
                line(&q, INK, a, -100, a + 42 * j, -157 + i * 18);
                line(&q, MID, a + 7 * j, -100, a + 49 * j, -157 + i * 18);
            }
            quad(&q, SHADE, INK, x, -30, x, -10, j * 161, -88, j * 181, -88);
        } else {
            quad(&q, SHADE, EDGE, x, -81, x, -104, j * 149, -173, j * 149, -150);
            box(&q, STONE, INK, j * 75 - 76, -174, 152, 22);
            for (int i = 0; i < 6; ++i) {
                double a = j * (157 + 16 * i), b = -156 + 11 * i;
                disc(&q, BRASS, INK, a, b, 3.5);
                line(&q, INK, j * (15 + i * 22), -171, j * (15 + i * 22), -155);
            }
            box(&q, RUST, INK, j * 242 - 11, -99, 22, 58);
            for (int i = 0; i < 5; ++i) line(&q, INK, j * 235, -93 + 10 * i, j * 249, -86 + 10 * i);
        }
    }
    if (style == 1) {
        if (end_wall) return;
        box(&q, SHADE, INK, -253, -104, 506, 15);
        box(&q, RUST, INK, -9, -182, 18, 99);
        for (int i = -5; i <= 5; ++i) disc(&q, BRASS, INK, i * 44, -96, 3);
    } else {
        box(&q, BRASS, EDGE, -64, -171, 128, 16);
        box(&q, GLOW, INK, -57, -167, 114, 8);
    }
}
