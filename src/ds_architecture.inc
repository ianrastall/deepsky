/* Local elevations in metres, x right, y up, z away from the camera.
 * Each wall uses the same coordinate convention, including its landmarks. */
static unsigned mix(unsigned a) {
    a ^= a >> 16;
    a *= 0x7feb352d;
    a ^= a >> 15;
    a *= 0x846ca68b;
    return a ^ (a >> 16);
}
static float noise(unsigned i) {
    return (mix(i + scene.seed) & 65535) / 65535.f;
}
static void setup_room(const DsWorld *w, bool dark) {
    scene = (Room){.w = w, .seed = (uint32_t)w->cur_space->seed};
    const DsDomainRec *d = w->cur_domain;
    scene.region = ds_world_at_port(w) || (d && d->domain_kind == 4) ? ORBIT
                   : w->sys.bodies[w->planet.body_id].body_kind != 0 ? MOON
                   : d                                               ? d->domain_id % 6
                                                                     : RIDGE;
    room_palette(scene.pal, dark, scene.region, scene.seed);
    bool hub = w->cur_space->space_kind == DS_SPACE_HUB;
    unsigned kind = w->cur_space->space_kind;
    scene.rx = (hub ? 5.6f : kind == 1 ? 3.5f : 4.25f) + .2f * (scene.seed % 4);
    scene.rz = (hub ? 5.6f : kind == 1 ? 5.7f : 4.3f) + .25f * ((scene.seed >> 4) % 4);
    scene.high = hub ? 5.25f : kind == 2 ? 3.65f : kind == 1 ? 5.6f : 4.4f;
    if (scene.region == MINE) scene.high -= .42f;
    scene.gate = w->cur_lock && w->cur_lock->level_id == w->cur_space->level_id &&
                 w->cur_lock->space_id == w->cur_space->space_id;
    if (scene.gate) scene.switched = ds_world_lock_is_solved(w, w->cur_lock->lock_id);
    if (w->cur_mech) {
        scene.switched = w->cur_mech->init_state != 0;
        for (unsigned i = 0; i < w->vm.mech_state_count; ++i) {
            const DsMechStateEntry *m = &w->vm.mech_states[i];
            if (m->body_id == w->planet.body_id && m->mech_id == w->cur_mech->mech_id)
                scene.switched = m->state != 0;
        }
    }
    for (unsigned i = 0; i < w->exit_count; ++i) {
        int side = ds_door_bearing(w, i);
        if (side < 0) continue;
        unsigned count = 0, slot = 0;
        for (unsigned j = 0; j < w->exit_count; ++j)
            if (ds_door_bearing(w, j) == side) {
                if (j < i) ++slot;
                ++count;
            }
        scene.wall = (unsigned)side;
        scene.door[i] = world_point(v((slot - (count - 1) * .5f) * 2.7f, .72f, (side & 1) ? scene.rx : scene.rz));
    }
}
static void plate(unsigned fill, unsigned stroke, float x, float y, float z, float u, float m) {
    V a = v(x, y, z), b = v(u, y, z), c = v(u, m, z), d = v(x, m, z);
    face(fill, a, b, c, d);
    frame(stroke, a, b, c, d);
}
static void block(unsigned fill, unsigned pen, float x, float y, float z, float width, float h, float depth) {
    float l = x - width / 2, r = x + width / 2, t = y + h, a = z - depth / 2, b = z + depth / 2;
    V p = v(l, y, a), q = v(r, y, a), s = v(r, t, a), u = v(l, t, a);
    V P = v(l, y, b), Q = v(r, y, b), S = v(r, t, b), U = v(l, t, b);
    face(fill, p, q, s, u);
    face(fill, P, Q, S, U);
    unsigned side = fill == WOOD ? WOOD_DARK : fill >= WOOD ? fill : SHADE;
    face(side, p, P, U, u);
    face(side, q, Q, S, s);
    face(fill >= WOOD ? fill : PAPER, u, s, S, U);
    face(fill >= WOOD ? side : DEEP, p, q, Q, P);
    frame(pen, p, q, s, u);
    frame(pen, P, Q, S, U);
    edge(pen, p, P);
    edge(pen, q, Q);
    edge(pen, s, S);
    edge(pen, u, U);
}
static V arc(float x, float y, float z, float radius, float a) {
    return v(x + radius * cosf(a), y + radius * sinf(a), z);
}
static void dial(float x, float y, float z, float r, unsigned fill, unsigned pen, int spokes) {
    V center = v(x, y, z);
    int count = r < .06f ? 8 : r < .16f || !scene.detail ? 12 : 48;
    V last = arc(x, y, z, r, 0);
    for (int i = 1; i <= count; ++i) {
        V next = arc(x, y, z, r, 2 * PI * i / count);
        if (fill < TONES) face(fill, center, last, next, center);
        edge(pen, last, next);
        last = next;
    }
    for (int i = 0; i < spokes; ++i) edge(pen, center, arc(x, y, z, r, 2 * PI * i / spokes));
}
static V polar(float x, float y, float z, float r, float a) {
    return v(x + r * cosf(a), y, z + r * sinf(a));
}
static void turned(float x, float y, float z, float r, float h, unsigned fill, unsigned shade, unsigned pen,
                   int flutes) {
    V base = v(x, y + h, z), p = polar(x, y, z, r, 0), u = polar(x, y + h, z, r, 0);
    for (int i = 1; i <= 24; ++i) {
        float a = 2 * PI * i / 24;
        V q = polar(x, y, z, r, a), s = polar(x, y + h, z, r, a);
        face(i < 13 ? shade : fill, p, q, s, u);
        face(fill, base, u, s, base);
        edge(pen, p, q);
        edge(pen, u, s);
        if (i % flutes == 0) edge(i % 12 ? FAINT : pen, q, s);
        p = q;
        u = s;
    }
}
static void drum(float x, float y, float z, float r, float h, unsigned pen, int flutes) {
    turned(x, y, z, r, h, METAL, SHADE, pen, flutes);
}
static void beam(V a, V b, float radius) {
    V d = Vector3Normalize(Vector3Subtract(a, b));
    V n =
        Vector3Scale(Vector3Normalize(Vector3CrossProduct(d, fabsf(d.y) > .98f ? v(1, 0, 0) : v(0, 1, 0))), radius);
    V m = Vector3CrossProduct(d, n);
    V offset[] = {Vector3Add(n, m), Vector3Subtract(n, m), Vector3Negate(Vector3Add(n, m)), Vector3Subtract(m, n)};
    for (int i = 0; i < 4; ++i) {
        V p = Vector3Add(a, offset[i]), q = Vector3Add(b, offset[i]);
        V s = Vector3Add(b, offset[(i + 1) % 4]), u = Vector3Add(a, offset[(i + 1) % 4]);
        face(i % 2 ? SHADE : WASH, p, q, s, u);
        edge(LINE, p, q);
        edge(LINE, q, s);
        edge(LINE, u, p);
    }
}

/* A turned metal tube, with a dark face and visible rim at the far end. */
static void tube(V a, V b, float radius, unsigned material, unsigned cap) {
    V axis = Vector3Normalize(Vector3Subtract(b, a));
    V right = Vector3Scale(
        Vector3Normalize(Vector3CrossProduct(axis, fabsf(axis.y) > .98f ? v(1, 0, 0) : v(0, 1, 0))), radius);
    V up = Vector3CrossProduct(axis, right);
    int sides = scene.detail ? 32 : 12;
    V offset = right;
    for (int i = 1; i <= sides; ++i) {
        float angle = 2 * PI * i / sides;
        V next = Vector3Add(Vector3Scale(right, cosf(angle)), Vector3Scale(up, sinf(angle)));
        V p = Vector3Add(a, offset), q = Vector3Add(a, next);
        V r = Vector3Add(b, next), s = Vector3Add(b, offset);
        face(i < sides / 2 ? material : material == BRASS ? WOOD_DARK : SHADE, p, q, r, s);
        face(cap, b, r, s, b);
        face(SHADE, a, p, q, a);
        edge(INK, p, q);
        edge(INK, r, s);
        if (i % (sides / 4) == 0) edge(FAINT, q, r);
        offset = next;
    }
}
static void crate(float x, float y, float z, float s) {
    block(WOOD_DARK, INK, x, y, z, s, s, s);
    float a = z - s * .51f, b = s * .43f;
    plate(WOOD, LINE, x - b, y + s * .07f, a, x + b, y + s * .93f);
    for (int i = -2; i <= 2; ++i) line(FAINT, x + b * i * .4f, y + .07f * s, a, x + b * i * .4f, y + .93f * s, a);
    for (int i = -1; i <= 1; i += 2) beam(v(x - b * i, y + .08f * s, a), v(x + b * i, y + .92f * s, a), .027f * s);
    if (scene.detail) {
        for (int j = -1; j <= 1; j += 2)
            for (int k = 0; k < 2; ++k)
                dial(x + j * b * .84f, y + s * (.12f + k * .76f), a - .036f * s, .023f * s, SHADE, LINE, 0);
        for (int i = -2; i <= 2; ++i)
            line(FAINT, x + i * s * .15f, y + s + .002f, z - s * .48f, x + i * s * .15f, y + s + .002f,
                 z + s * .48f);
    }
}
static void post(float x, float z, float h) {
    bool metal = scene.region >= ABYSS;
    if (scene.region == MINE || scene.region == HARBOR) {
        block(WOOD, INK, x, 0, z, .34f, h, .36f);
        for (int i = -2; i <= 2; ++i) line(LINE, x + i * .052f, .1f, z - .181f, x + i * .052f, h, z - .181f);
    } else
        drum(x, 0, z, .18f, h, INK, metal ? 6 : 2);
    for (int i = 0; i < 2; ++i) {
        float y = i ? h - .29f : 0;
        block(SHADE, INK, x, y, z, .56f, .28f, .56f);
        drum(x, i ? y - .13f : .28f, z, .247f, .12f, INK, 6);
        drum(x, i ? y - .21f : .44f, z, .207f, .055f, LINE, 6);
    }
    if (metal)
        for (int i = 0; i < 4; ++i) drum(x, h * .3f + i * .17f, z, .21f, .08f, LINE, 6);
}
static void pendant(float x, float z, float h, float drop) {
    float y = h - drop;
    line(INK, x, h, z, x, y, z);
    drum(x, y - .13f, z, .10f, .13f, INK, 6);
    turned(x, y - .18f, z, .24f, .055f, BRASS, WOOD_DARK, INK, 4);
    turned(x, y - .55f, z, .18f, .37f, LAMP, BRASS, INK, 4);
    turned(x, y - .61f, z, .21f, .06f, BRASS, WOOD_DARK, INK, 4);
    line(INK, x, y - .61f, z, x, y - .77f, z);
    if (scene.detail)
        for (int j = 0; j < 8; ++j) {
            float angle = j * PI / 4;
            V a = polar(x, y - .18f, z, .195f, angle), b = polar(x, y - .55f, z, .195f, angle);
            edge(INK, a, b);
        }
}
static void arch(float x, float y, float z, float r, float thickness, int count, unsigned light, unsigned dark) {
    for (int i = 0; i < count; ++i) {
        float a = PI * i / count, b = PI * (i + 1) / count;
        V p = arc(x, y, z, r, a), q = arc(x, y, z, r, b), s = arc(x, y, z, r + thickness, b),
          u = arc(x, y, z, r + thickness, a);
        face(i % 2 ? light : dark, p, q, s, u);
        frame(INK, p, q, s, u);
        edge(LINE, arc(x, y, z, r + .045f, a), arc(x, y, z, r + .045f, b));
    }
}
static void floorplan(void) {
    scene.wall = 0;
    float x = scene.rx, z = scene.rz;
    bool water = scene.w->vm.space_ch[DS_SPCH_WATER] >= 25;
    face(water ? WATER : PAPER, v(-x, 0, -z), v(x, 0, -z), v(x, 0, z), v(-x, 0, z));
    if (water) {
        for (int i = 0; i < 370; ++i) {
            float a = x * (2 * noise(i * 2) - 1), b = z * (2 * noise(i * 2 + 1) - 1);
            line(i % 7 ? FAINT : LINE, a, .005f, b, a + .15f + noise(i + 99) * .65f, .005f, b + .025f);
        }
        for (int j = 0; j < 2; ++j) {
            scene.wall = j;
            float len = j ? x : z;
            for (float k = -len; k < len; k += .4f) block(WOOD, LINE, 0, .02f, k + .195f, 1.78f, .08f, .389f);
        }
        scene.wall = 0;
    } else {
        unsigned columns = scene.w->cur_space->width * 3u, rows = scene.w->cur_space->depth * 3u;
        for (unsigned i = 1; i < columns; ++i) {
            float side = -x + 2 * x * i / columns;
            line(i % 3 ? FAINT : LINE, side, .004f, -z, side, .004f, z);
        }
        for (unsigned i = 1; i < rows; ++i) {
            float side = -z + 2 * z * i / rows;
            line(i % 3 ? FAINT : LINE, -x, .004f, side, x, .004f, side);
        }
        for (int j = 0; j < 4; ++j) {
            scene.wall = j;
            float w = (j & 1) ? z : x, d = (j & 1) ? x : z;
            for (int k = 0; k < 3; ++k) line(LINE, -w, .006f, d - .5f - k * .09f, w, .006f, d - .5f - k * .09f);
        }
    }
    scene.wall = 0;
    if (scene.w->cur_space->space_kind == DS_SPACE_HUB) {
        float y = water ? .111f : .012f, r = 1.70f;
        for (int i = 0; i < 96; ++i) {
            float a = 2 * PI * i / 96, b = 2 * PI * (i + 1) / 96;
            V p = polar(0, y, 0, r, a), q = polar(0, y, 0, r, b), center = v(0, y, 0);
            face(PAPER, p, q, center, center);
            edge(INK, p, q);
            edge(LINE, p, polar(0, y, 0, r - (i % 4 ? .1f : .22f), a));
            edge(LINE, polar(0, y, 0, r - .24f, a), polar(0, y, 0, r - .24f, b));
            if (i % 6 == 0) {
                V tip = polar(0, y, 0, i % 12 ? .85f : 1.43f, a);
                V l = polar(0, y, 0, .56f, a - PI / 16), u = polar(0, y, 0, .56f, a + PI / 16);
                static const unsigned compass_tones[] = {DOOR_EAST, DOOR_NORTH, DOOR_WEST, DOOR_SOUTH};
                face(i % 24 ? DEEP : compass_tones[i / 24], center, l, tip, center);
                face(i % 24 ? SHADE : compass_tones[i / 24], center, tip, u, center);
                frame(INK, center, l, tip, u);
            }
        }
    }
}

#include "ds_landmarks.inc"

static void architecture(void) {
    floorplan();
    for (unsigned i = 0; i < 4; ++i) {
        scene.wall = i;
        elevation3d((i & 1) ? scene.rz : scene.rx, (i & 1) ? scene.rx : scene.rz, scene.high);
    }
}
