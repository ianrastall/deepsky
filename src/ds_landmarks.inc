/* Recessed doorways are aligned with the actual exits, including the
 * second arch where a road or stair shares a wall with a room passage. */
static void passage3d(unsigned id, float x, float z) {
    const DsExitView *e = &scene.w->exits[id];
    bool stair = e->way == 4 || e->way == 5, shut = e->state == 1 || e->state == 2;
    bool archway = scene.region == RIDGE || scene.region == MINE || scene.region == COURT;
    unsigned trim = DOOR_NORTH + scene.wall, stone = DOOR_NORTH_PALE + scene.wall;
    float r = .90f, y = archway ? 1.85f : 2.58f;
    float end = z + 4.2f;
    for (int j = -1; j <= 1; j += 2) {
        float a = x + j * r;
        face(stone, v(a, 0, z), v(a, y, z), v(a, y, end), v(a, 0, end));
        for (int k = 0; k < 5; ++k) {
            float d = z + k * .96f;
            block(k % 2 ? stone : trim, LINE, a, 0, d, .11f, y, .15f);
            if (j == 1) {
                if (archway)
                    arch(x, y, d, r - .055f, .144f, 15, stone, trim);
                else
                    block(k % 2 ? stone : trim, LINE, x, y - .1f, d, 2 * r, .18f, .15f);
            }
            if (scene.detail) {
                float ix = a - j * .035f;
                for (int l = 0; l < 5; ++l) {
                    float h = .19f + l * .105f;
                    line(FAINT, ix, h, d + .13f, ix, h, d + .78f);
                    if (l % 2) line(FAINT, ix, h, d + .39f, ix, h + .105f, d + .39f);
                }
                if (k > 0 && k % 2 == 0) block(PAPER, INK, ix, y - .47f, d + .34f, .12f, .28f, .20f);
            }
        }
        for (int k = 0; k < 7; ++k)
            block(k % 2 ? stone : trim, LINE, a + .12f * j, k * y / 7, z - .12f, .35f, y / 7 - .015f, .36f);
        for (int k = 0; k < 2; ++k)
            block(stair ? METAL : BRASS, INK, a + .12f * j, k ? y - .14f : 0, z - .12f, .44f, .14f, .4f);
    }
    if (archway)
        arch(x, y, z - .31f, r - .04f, .34f, 17, trim, stone);
    else {
        block(trim, INK, x, y - .1f, z - .13f, 2.48f, .35f, .42f);
        for (int j = -1; j <= 1; j += 2)
            beam(v(x + j * .9f, y - .6f, z - .37f), v(x + j * .42f, y - .1f, z - .37f), .068f);
    }
    float crest = archway ? y + r + .16f : y + .12f;
    float plaque_z = z - .43f;
    plate(stair ? METAL : x > .01f ? BRASS : stone, INK, x - .36f, crest - .16f, plaque_z, x + .36f, crest + .18f);
    /* One to four inlays remain distinguishable without the compass colors. */
    int marks = (int)scene.wall + 1;
    for (int i = 0; i < marks; ++i) {
        float a = x + (i - (marks - 1) * .5f) * .15f;
        float h = .085f + (stair ? .02f * i : 0);
        plate(trim, LINE, a - .047f, crest - .086f, plaque_z - .01f, a + .047f, crest + h);
    }
    if (e->one_way) {
        V a = v(x - .13f, crest - .18f, plaque_z), b = v(x + .13f, crest - .18f, plaque_z);
        V tip = v(x, crest - .32f, plaque_z);
        face(trim, a, b, tip, tip);
        frame(INK, a, b, tip, tip);
    }
    block(trim, INK, x, -.1f, z - .24f, 2.45f, .16f, .44f);
    face(stone, v(x - r, 0, z), v(x + r, 0, z), v(x + r, 0, end), v(x - r, 0, end));
    for (int k = 0; k < 12; ++k) {
        float t = z + .18f + k * .32f;
        if (stair)
            block(k % 2 ? stone : METAL, LINE, x, 0, t, 1.78f, (k + 1) * .115f, .32f);
        else
            line(FAINT, x - r, .005f, t, x + r, .005f, t);
    }
    if (!stair)
        for (int j = -1; j <= 1; j += 2) {
            float a = x + j * .63f, b = x + j * .78f;
            face(trim, v(a, .009f, z), v(b, .009f, z), v(b, .009f, end), v(a, .009f, end));
            for (int k = 0; scene.detail && k < 12; ++k) {
                float d = z + .22f + k * .32f;
                line(LINE, x + j * .68f, .012f, d, x + j * .82f, .012f, d + .075f);
            }
        }
    if (shut) {
        plate(METAL, INK, x - r, 0, z, x + r, y + .1f);
        for (int j = -5; j <= 5; ++j) line(LINE, x + j * .15f, 0, z, x + j * .15f, y, z);
        block(DEEP, INK, x, .85f, z - .08f, 1.8f, .17f, .12f);
    }
}
static void distant(float z);
static void furnishings(float half, float z, int doors);

/* Stamped iron, carved plaster and stone lintels share the same ink.
 * These shallow cuts read as texture only in the full room view. */
static void wall_relief(float x, float y, float z, float half) {
    if (!scene.detail) return;
    static const float profiles[][6] = {{0, .12f, .22f, .22f, .12f, 0},
                                        {0, .09f, .17f, .24f, .34f, .34f},
                                        {.05f, .05f, .13f, .23f, .13f, .05f},
                                        {.03f, .16f, .09f, .21f, .12f, .25f}};
    unsigned motif = (unsigned)((scene.w->cur_site->seed >> 8) + scene.wall) % _countof(profiles);
    const float *profile = profiles[motif];
    for (int j = -1; j <= 1; j += 2) {
        for (unsigned i = 0; i < 5; ++i) {
            float a = x + j * half * i / 5, b = x + j * half * (i + 1) / 5;
            line(LINE, a, y + profile[i], z, b, y + profile[i + 1], z);
            line(FAINT, a, y + profile[i] - .075f, z, b, y + profile[i + 1] - .075f, z);
            if (i % 2 == 0) line(FAINT, b, y - .12f, z, b, y + profile[i + 1] - .08f, z);
        }
    }
    dial(x, y, z - .008f, .12f, WASH, INK, motif + 3);
}

static void wall_panels(float half, float z, float h, const float *doors, int count) {
    if (scene.region == HARBOR || scene.region == ABYSS) return;
    float stops[2 * DS_WORLD_MAX_EXITS + 4] = {-half};
    int used = 1;
    for (int i = 0; i < count; ++i) {
        stops[used++] = doors[i] - 1.04f;
        stops[used++] = doors[i] + 1.04f;
    }
    stops[used++] = half;
    bool window = scene.region == ORBIT && scene.wall % 2 == 0 && count < 2;
    float px = count ? half * .69f : 0;
    for (int i = 0; i < used - 1; ++i) {
        float a = stops[i], b = stops[i + 1];
        if (i % 2) {
            plate(WASH, FAINT, a, 2.86f, z, b, h);
            if (h > 3.55f) wall_relief((a + b) * .5f, 3.19f, z - .018f, .71f);
            continue;
        }
        if (window && a < px - 1.10f && b > px + 1.10f) {
            const float l = px - 1.10f, r = px + 1.10f, low = 1.74f, high = 3.70f;
            plate(WASH, FAINT, a, .58f, z, l, h);
            plate(WASH, FAINT, r, .58f, z, b, h);
            plate(WASH, LINE, l, .58f, z, r, low);
            plate(WASH, LINE, l, high, z, r, h);
            frame(INK, v(l, low, z - .02f), v(r, low, z - .02f), v(r, high, z - .02f), v(l, high, z - .02f));
            block(METAL, LINE, px, low - .12f, z - .10f, 2.37f, .115f, .27f);
            for (int j = -1; j <= 1; j += 2)
                line(LINE, px + j * .37f, low, z - .025f, px + j * .37f, high, z - .025f);
        } else {
            plate(WASH, FAINT, a, .58f, z, b, h);
            if (scene.region == RIDGE || scene.region == MINE) {
                for (float y = .93f; y < h - .3f; y += .38f) {
                    line(FAINT, a, y, z - .007f, b, y, z - .007f);
                    for (float x = a + .22f + noise((unsigned)(y * 100)) * .5f; x < b; x += .82f)
                        line(FAINT, x, y, z - .007f, x, y + .38f, z - .007f);
                }
            } else {
                for (float x = a + .48f; x + 1.02f < b; x += 1.18f) {
                    float inset = z - .012f, top = h - .65f;
                    frame(FAINT, v(x, .84f, inset), v(x + .94f, .84f, inset), v(x + .94f, top, inset),
                          v(x, top, inset));
                    for (int j = 0; j < 5; ++j)
                        line(FAINT, x + .2f, 1.17f + .075f * j, inset, x + .74f, 1.17f + .075f * j, inset);
                    for (int j = 0; j < 2; ++j)
                        for (int k = 0; k < 2; ++k)
                            dial(x + .08f + j * .78f, 1.f + k * (top - 1.16f), inset - .002f, .026f, TONES, LINE,
                                 0);
                }
            }
        }
    }
}
static void elevation3d(float half, float depth, float h) {
    float z = depth;
    unsigned d = scene.wall;
    distant(z);
    int count = 0;
    float door_x[DS_WORLD_MAX_EXITS];
    for (unsigned i = 0; i < scene.w->exit_count; ++i) {
        if (ds_door_bearing(scene.w, i) != (int)d) continue;
        V p = scene.door[i];
        float x = d == 0 ? p.x : d == 1 ? p.z : d == 2 ? -p.x : -p.z;
        passage3d(i, x, z);
        door_x[count++] = x;
    }
    wall_panels(half, z, h, door_x, count);
    for (int j = -1; j <= 1; j += 2) {
        float x = j * (half - .34f);
        post(x, z - .34f, h);
        beam(v(x, .60f * h, z - .34f), v(x - j * 1.15f, h - .22f, z - .34f), .105f);
        float a = count ? count > 1 ? 2.62f : 1.26f : 0;
        float span = half - a;
        block(WASH, LINE, j * (a + span * .5f), 0, z, span, .54f, .26f);
        block(SHADE, INK, j * (a + span * .5f), .54f, z, span + .02f, .09f, .42f);
        if (count) post(j * (a + .23f), z + .02f, h);
        if (span > 2.9f && (scene.region == HARBOR || scene.region == ABYSS)) {
            for (int k = 1; k < 6; ++k)
                line(FAINT, j * (a + span * k / 6), .63f, z, j * (a + span * k / 6), h - .35f, z);
            for (int k = 1; k < 4; ++k)
                line(FAINT, j * a, .63f + (h - 1) * k / 4, z, j * half, .63f + (h - 1) * k / 4, z);
        }
        pendant(j * half * .55f, z * .61f, h, 1.34f + noise(21 + d) * .45f);
    }
    block(WASH, INK, 0, h - .38f, z - .22f, 2 * half, .38f, .46f);
    block(SHADE, LINE, 0, h - .42f, z - .22f, 2 * half, .085f, .59f);
    for (int i = -8; i <= 8; ++i) block(WASH, LINE, i * half / 9, h - .30f, z - .5f, .15f, .18f, .10f);
    face(SHADE, v(-half, h, z), v(half, h, z), v(0, h + 1.6f, 0), v(0, h + 1.6f, 0));
    for (int i = -4; i <= 4; ++i) {
        V point = v(i * half / 4, h, z);
        edge(LINE, point, v(0, h + 1.6f, 0));
        if (i % 2 == 0) beam(point, v(0, h + 1.56f, 0), .066f);
    }
    if (scene.detail)
        for (int i = 1; i <= 5; ++i) {
            float t = i / 6.f;
            float row = z * t, y = h + 1.6f * (1 - t) - .012f, span = half * t;
            line(FAINT, -span, y, row, span, y, row);
            for (int j = -3; j < 4; ++j) {
                float offset = (j + (i % 2) * .5f) / 4;
                line(FAINT, span * offset, y, row, half * (t + 1.f / 6) * offset, y - 1.6f / 6, row + z / 6);
            }
        }
    furnishings(half, z, count);
}
static void distant(float z) {
    if (scene.region != ORBIT && scene.region != HARBOR && scene.region != ABYSS) {
        plate(WASH, FAINT, -18, 0, z + 5, 18, 12);
        return;
    }
    if (scene.region == ORBIT) {
        float distant_z = z + 19;
        unsigned doors = 0;
        for (unsigned i = 0; i < scene.w->exit_count; ++i)
            if (ds_door_bearing(scene.w, i) == (int)scene.wall) ++doors;
        float centre = (doors ? scene.rx * .69f : 0) * distant_z / z;
        float altitude = 1.65f + 1.1f * distant_z / z;
        dial(centre, altitude, distant_z, 3.1f, GLASS, INK, 0);
        for (int j = -3; j <= 3; ++j) {
            float y = .65f * j, span = sqrtf(8.7f - y * y);
            line(FAINT, centre - span, altitude + y, distant_z - .01f, centre + span, altitude + y,
                 distant_z - .01f);
        }
        for (int i = 0; i < 56; ++i) {
            float a = 2 * PI * i / 56, b = 2 * PI * (i + 1) / 56;
            if (i > 32 && i < 53) continue;
            line(LINE, centre + 5 * cosf(a), altitude + 1.3f * sinf(a), distant_z - .02f, centre + 5 * cosf(b),
                 altitude + 1.3f * sinf(b), distant_z - .02f);
        }
        for (int i = 0; i < 48; ++i) {
            float x = 30 * (noise(20 + i) - .5f), y = 9 * noise(i + 240);
            line(LINE, x, y, distant_z + 1, x + .04f, y + .04f, distant_z + 1);
        }
        return;
    }
    face(WATER, v(-38, -.35f, z), v(38, -.35f, z), v(38, -.35f, z + 48), v(-38, -.35f, z + 48));
    for (int i = 0; i < 150; ++i) {
        float a = 50 * (noise(i) - .5f), b = z + 36 * noise(i + 190);
        line(FAINT, a, -.34f, b, a + 1.25f, -.34f, b);
    }
    for (int i = -4; i <= 4; ++i) {
        float x = i * 2.4f, a = z + 18 + noise(i + 60) * 6;
        block(SHADE, FAINT, x, -.3f, a, 2, 1.8f + 1.5f * noise(i + 10), 1.3f);
    }
}
static void bookcase(float x, float z, float h, float width) {
    block(WOOD_DARK, INK, x, 0, z, width, h, .25f);
    for (int row = 0; row < 5; ++row) {
        float y = .25f + row * (h - .4f) / 5;
        block(WOOD, INK, x, y, z - .23f, width + .09f, .075f, .6f);
        float at = x - width * .46f;
        for (int i = 0; i < 14 && at < x + width * .41f; ++i) {
            float s = .09f + .12f * noise(i + row * 17), top = .20f + .30f * noise(i + row * 22);
            unsigned binding = BOOK_RED + (mix(scene.seed + i + 17 * row + 97 * scene.wall) % 4);
            block(binding, LINE, at + s * .5f, y + .08f, z - .27f, s - .016f, top, .32f);
            line(FAINT, at + .02f, y + .23f, z - .44f, at + s - .02f, y + .23f, z - .44f);
            if (scene.detail && i % 3 != 1)
                for (int j = 0; j < 3; ++j) {
                    float spine = y + .22f + top * .42f + j * .023f;
                    line(LINE, at + .022f, spine, z - .437f, at + s - .024f, spine, z - .437f);
                }
            at += s;
        }
    }
    block(WOOD_DARK, INK, x, h - .16f, z - .16f, width + .18f, .18f, .49f);
    if (scene.detail) {
        for (int j = -1; j <= 1; j += 2) {
            float end = x + j * (width * .5f - .036f);
            block(WASH, LINE, end, .06f, z - .46f, .071f, h - .13f, .16f);
            line(FAINT, end, .26f, z - .546f, end, h - .26f, z - .546f);
        }
        for (int j = -3; j <= 3; ++j) {
            float a = x + j * width / 8;
            frame(LINE, v(a - .038f, h - .13f, z - .412f), v(a, h - .047f, z - .412f),
                  v(a + .038f, h - .13f, z - .412f), v(a, h - .16f, z - .412f));
        }
    }
}
static void control_panel(float x, float z) {
    block(METAL, INK, x, 0, z, 1.5f, 2.7f, .5f);
    for (int j = -1; j <= 1; j += 2) {
        beam(v(x + j * .62f, .14f, z - .34f), v(x + j * .62f, 2.9f, z - .34f), .08f);
        beam(v(x + j * .62f, 2.9f, z - .34f), v(x + j * 1.19f, 3.32f, z - .59f), .08f);
        beam(v(x + j * 1.19f, 3.32f, z - .59f), v(x + j * 1.19f, scene.high, z - .59f), .08f);
        dial(x + j * .42f, 2.28f, z - .266f, .145f, LAMP, INK, 6);
    }
    float r = .51f, zf = z - .57f, y = 1.43f;
    dial(x, y, zf, r, BRASS, INK, 0);
    dial(x, y, zf - .016f, r * .86f, TONES, INK, 0);
    for (int i = 0; i < 6; ++i) {
        float a = 2 * PI * (i + (scene.switched ? .5f : 0)) / 6;
        edge(INK, v(x, y, zf - .03f), arc(x, y, zf - .03f, r * .86f, a));
    }
    dial(x, y, zf - .046f, .13f, GLASS, INK, 0);
    block(scene.switched ? BOOK_GREEN : BOOK_RED, INK, x, .34f, z - .31f, .64f, .24f, .09f);
    if (scene.detail) {
        for (int j = -1; j <= 1; j += 2)
            for (int k = 0; k < 8; ++k) dial(x + j * .63f, .34f + k * .27f, z - .285f, .027f, SHADE, INK, 0);
        for (int i = 0; i < 36; ++i) {
            float a = i * PI / 18;
            edge(LINE, arc(x, y, zf - .018f, r * .93f, a), arc(x, y, zf - .018f, r * (i % 3 ? .98f : .87f), a));
        }
    }
    scene.fixture = world_point(v(x, .9f, z - .62f));
}
static void scope(float x, float z) {
    drum(x, 0, z, .62f, .2f, INK, 4);
    drum(x, .2f, z, .26f, 1.64f, INK, 3);
    V a = v(x - 1.0f, 1.62f, z - .45f), b = v(x + .68f, 3.13f, z + .21f);
    tube(a, b, .19f, METAL, SHADE);
    tube(Vector3Lerp(a, b, .39f), b, .30f, METAL, DEEP);
    tube(Vector3Lerp(a, b, .84f), Vector3Lerp(a, b, 1.02f), .37f, BRASS, DEEP);
    if (scene.detail) {
        for (int i = 0; i < 4; ++i) {
            float t = .43f + i * .104f;
            tube(Vector3Lerp(a, b, t), Vector3Lerp(a, b, t + .027f), .322f, BRASS, SHADE);
        }
        tube(Vector3Lerp(a, b, 1.015f), Vector3Lerp(a, b, 1.035f), .30f, BRASS, GLASS);
        tube(Vector3Lerp(a, b, -.09f), Vector3Lerp(a, b, .04f), .126f, METAL, DEEP);
        for (int i = 0; i < 3; ++i) drum(x, .35f + i * .21f, z, .31f, .055f, LINE, 3);
    }
    for (int j = -1; j <= 1; j += 2) beam(v(x + j * .36f, 1.12f, z), v(x + j * .36f, 2.29f, z), .085f);
}
static void rig(float x, float z) {
    float h = scene.high * .86f;
    beam(v(x, 0, z), v(x, h, z), .09f);
    beam(v(x - 1.3f, h - .41f, z), v(x + 1.3f, h - .41f, z), .048f);
    for (int i = -3; i <= 3; ++i) {
        float t = i * .38f;
        line(LINE, x + .1f, h, z, x + t, 0, z - .7f);
        line(LINE, x + t, h - .42f, z, x + t, .92f, z - .30f);
    }
    for (int i = 0; i < 5; ++i) {
        float y = .20f + i * .16f;
        drum(x + .87f, y, z - .52f, .18f, .036f, LINE, 6);
    }
    crate(x - .68f, 0, z - .53f, .58f);
}
static void furnishings(float half, float z, int doors) {
    unsigned region = scene.region, kind = scene.w->cur_space->space_kind;
    float left = doors ? -half * .70f : -half * .47f;
    float right = -left;
    if ((scene.gate || scene.w->cur_mech) && scene.wall == 0) {
        control_panel(doors ? left : 0, z - .53f);
        crate(right, 0, z - 1.05f, .77f);
        return;
    }
    if ((kind == 1 || (region == COURT && kind == 0)) && scene.wall % 2 == 0) {
        bookcase(left, z - .48f, scene.high * .74f, doors > 1 ? 1.15f : 1.75f);
        bookcase(right, z - .48f, scene.high * .74f, doors > 1 ? 1.15f : 1.75f);
        if (!doors) block(WASH, INK, 0, .8f, z - 1.9f, 2.05f, .12f, 1.1f);
        return;
    }
    if (region == ORBIT && scene.wall % 2 == 0) {
        scope(left, z - 1.22f);
        return;
    }
    if (region == HARBOR || region == ABYSS) {
        rig(right, z - .96f);
        if (!doors)
            for (int i = -4; i <= 4; ++i) {
                float x = i * .64f;
                post(x, z - 1.25f, 1.04f);
                if (i < 4) line(INK, x, .88f, z - 1.25f, x + .64f, .88f, z - 1.25f);
            }
        return;
    }
    if (region == WORKS || region == MOON || kind == 4) {
        float x = right;
        drum(x, .14f, z - .84f, .46f, 2.22f, INK, 3);
        for (int i = 0; i < 3; ++i) drum(x, .2f + i * .99f, z - .84f, .49f, .095f, LINE, 6);
        beam(v(x, 2.34f, z - .84f), v(x, scene.high * .8f, z - .84f), .12f);
        beam(v(x, scene.high * .8f, z - .84f), v(-x, scene.high * .8f, z - .84f), .12f);
        beam(v(-x, scene.high * .8f, z - .84f), v(-x, .28f, z - .84f), .12f);
        return;
    }
    if (region == MINE) {
        for (int i = 0; i < 9; ++i) {
            float x = half * (noise(i + 1) * 1.6f - .8f), h = .25f + noise(i + 19) * .95f;
            if (fabsf(x) < half * .5f && doors) continue;
            beam(v(x, 0, z - .7f), v(x + .2f, h, z - 1.05f), .10f);
        }
        return;
    }
    crate(half - .98f, 0, z - 1.08f, .87f);
    crate(-half + .92f, 0, z - .87f, .66f);
}
