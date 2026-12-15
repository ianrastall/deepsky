/* Build-only vector artwork. Rasterize each shell size separately so the
 * ring and stars remain clear even at taskbar scale. */
#define _CRT_SECURE_NO_WARNINGS
#include <math.h>
#include <stdint.h>
#include <stdio.h>

typedef struct {
    double r, g, b;
} Color;
static Color blend(Color a, Color b, double t) {
    t = fmin(1, fmax(0, t));
    return (Color){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

static int star(double x, double y, double r) {
    return sqrt(fabs(x) / (.82 * r)) + sqrt(fabs(y) / r) < 1.14;
}

static Color sky(double x, double y, int size) {
    const Color cream = {255, 246, 201}, gold = {255, 186, 83};
    Color c = blend((Color){27, 57, 83}, (Color){6, 16, 37}, .5 + y * .5);
    double u = .914 * x - .406 * y, v = .406 * x + .914 * y;
    double radius = hypot(u, v);
    double ring = hypot(u, v * 3.44);
    double width = size <= 24 ? .095 : .071;
    if (star(x - .57, y + .61, size <= 24 ? .21 : .16) || star(x + .63, y + .39, .075)) c = cream;
    if (size >= 32 && (star(x + .43, y - .69, .072) || star(x - .73, y - .33, .055))) c = gold;
    if (size >= 48 && (star(x + .24, y + .78, .052) || star(x - .63, y + .07, .035))) c = cream;

    if (radius < .558) {
        double z = sqrt(fmax(0, .558 * .558 - radius * radius));
        double diffuse = (.72 * z - .61 * u - .36 * v) / .558;
        c = blend((Color){17, 70, 100}, (Color){98, 226, 218}, .21 + .82 * diffuse);
        if (size >= 24) {
            double lat = v - .12 * z;
            if (lat < -.18 && lat > -.26) c = blend(c, cream, .28);
            if (lat > -.09 && lat < -.055) c = blend(c, (Color){7, 51, 83}, .23);
            if (lat > .26 && lat < .35) c = blend(c, (Color){13, 47, 80}, .37);
        }
        if (radius > .535 && x + y < .16) c = blend(c, cream, .84);
        if (v > 0 && ring > .95 && ring < 1.13) c = blend(c, (Color){6, 22, 44}, .55);
    }
    if (v > 0 || radius > .558) {
        if (fabs(ring - .876) < width) c = blend(gold, cream, .55 - .54 * u);
        if (size >= 48 && fabs(ring - .75) < .018) c = gold;
    }
    return c;
}

static void word(FILE *out, unsigned x) {
    fputc((int)(x & 255), out);
    fputc((int)((x >> 8) & 255), out);
}
static void dword(FILE *out, unsigned x) {
    word(out, x);
    word(out, x >> 16);
}

int main(void) {
    const int sizes[] = {16, 20, 24, 32, 40, 48, 64, 96, 128, 256};
    const int count = (int)(sizeof(sizes) / sizeof(sizes[0]));
    FILE *out = fopen("DeepSky.ico", "wb");
    if (!out) return 1;
    word(out, 0);
    word(out, 1);
    word(out, count);
    unsigned offset = 6 + 16 * count;
    for (int i = 0; i < count; ++i) {
        int s = sizes[i];
        unsigned bytes = 40 + 4 * s * s + 4 * ((s + 31) / 32) * s;
        fputc(s & 255, out);
        fputc(s & 255, out);
        word(out, 0);
        word(out, 1);
        word(out, 32);
        dword(out, bytes);
        dword(out, offset);
        offset += bytes;
    }
    for (int i = 0; i < count; ++i) {
        int s = sizes[i];
        dword(out, 40);
        dword(out, s);
        dword(out, s * 2);
        word(out, 1);
        word(out, 32);
        for (int j = 0; j < 6; ++j) dword(out, 0);
        for (int py = s - 1; py >= 0; --py) {
            for (int px = 0; px < s; ++px) {
                Color pixel = {0};
                int n = 0;
                for (int j = 0; j < 6; ++j)
                    for (int k = 0; k < 6; ++k) {
                        double x = 2 * (px + (j + .5) / 6) / s - 1, y = 2 * (py + (k + .5) / 6) / s - 1;
                        if (hypot(fmax(0, fabs(x) - .56), fmax(0, fabs(y) - .56)) > .44) continue;
                        Color c = sky(x, y, s);
                        pixel.r += c.r;
                        pixel.g += c.g;
                        pixel.b += c.b;
                        ++n;
                    }
                fputc(n ? (int)(pixel.b / n) : 0, out);
                fputc(n ? (int)(pixel.g / n) : 0, out);
                fputc(n ? (int)(pixel.r / n) : 0, out);
                fputc((255 * n + 18) / 36, out);
            }
        }
        for (int j = 0; j < ((s + 31) / 32) * s; ++j) dword(out, 0);
    }
    int failed = ferror(out);
    return fclose(out) != 0 || failed;
}
