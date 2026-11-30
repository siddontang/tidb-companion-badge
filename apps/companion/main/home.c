#include "home.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include "home_geometry.h"

/* Loop: rest, grow (with a little overshoot), hold with a shine sweep and sparkles, shrink. */
enum { GROW_AT = 1000, GROW_MS = 520, SHRINK_AT = 2900, SHRINK_MS = 520,
       SHINE_AT = 1650, SHINE_MS = 750 };

static float ease_out_back(float t)
{
    const float c1 = 1.70158f, c3 = c1 + 1.f, u = t - 1.f;
    return 1.f + c3 * u * u * u + c1 * u * u;
}

static float ease_in_out(float t)
{
    return t < .5f ? 2.f * t * t : 1.f - (2.f - 2.f * t) * (2.f - 2.f * t) / 2.f;
}

/* 0 = held at her chest, 1 = shown. */
static float lift(uint32_t t)
{
    if (t < GROW_AT) return 0.f;
    if (t < GROW_AT + GROW_MS) return ease_out_back((float)(t - GROW_AT) / GROW_MS);
    if (t < SHRINK_AT) return 1.f;
    if (t < SHRINK_AT + SHRINK_MS) return 1.f - ease_in_out((float)(t - SHRINK_AT) / SHRINK_MS);
    return 0.f;
}

static inline uint16_t swap16(uint16_t v) { return (uint16_t)(v << 8 | v >> 8); }

/* Composite premultiplied r, g, b (0..255) with coverage a over one big-endian RGB565 pixel. */
static inline void blend(uint16_t *pixel, int r, int g, int b, int a)
{
    const uint16_t v = swap16(*pixel);
    const int keep = 255 - a;
    const int dr = (v >> 11) * 255 / 31, dg = (v >> 5 & 63) * 255 / 63, db = (v & 31) * 255 / 31;
    r += dr * keep / 255; g += dg * keep / 255; b += db * keep / 255;
    r = r > 255 ? 255 : r; g = g > 255 ? 255 : g; b = b > 255 ? 255 : b;
    *pixel = swap16((uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3));
}

/* Four-point sparkle, added on top. */
static void sparkle(uint16_t *frame, int edge, int cx, int cy, int radius, int strength)
{
    for (int d = -radius; d <= radius; ++d) {
        const int fall = strength * (radius + 1 - abs(d)) / (radius + 1);
        const int points[2][2] = {{cx + d, cy}, {cx, cy + d}};
        for (int i = 0; i < (d ? 2 : 1); ++i) {
            const int x = points[i][0], y = points[i][1];
            if (x >= 0 && y >= 0 && x < edge && y < edge)
                blend(&frame[y * edge + x], fall, fall * 236 / 255, fall * 170 / 255, fall);
        }
    }
}

void home_draw(uint16_t *frame, const uint16_t *portrait, int edge, int bob, uint32_t ms,
               const uint8_t *logo, const uint8_t *hands)
{
    const uint32_t t = ms % HOME_PERIOD_MS;
    const float shown = lift(t);
    const bool holding = t >= GROW_AT + GROW_MS && t < SHRINK_AT;
    // While shown it breathes a little, so the pose never freezes.
    const float breathe = holding ? .025f * sinf((t - GROW_AT - GROW_MS) * (6.2831853f / 1100)) : 0.f;
    const int h_q8 = (int)((LOGO_REST_H_Q8 + (LOGO_SHOW_H_Q8 - LOGO_REST_H_Q8) * shown) * (1.f + breathe));
    const int w_q8 = h_q8 * LOGO_W / LOGO_H;
    // Small sizes sample the half-resolution level so the edges stay smooth.
    const bool half = h_q8 < LOGO_H * 256 * 6 / 10;
    const int sw = half ? LOGO_W / 2 : LOGO_W, sh = half ? LOGO_H / 2 : LOGO_H;
    const uint8_t *src = half ? logo + LOGO_W * LOGO_H * 4 : logo;
    const int step_q8 = sh * 65536 / h_q8;          /* source pixels per frame pixel, Q8 */
    const int x0_q8 = LOGO_CX_Q8 - w_q8 / 2, y0_q8 = LOGO_TOP_Q8 + bob * 256;
    const float shine = t >= SHINE_AT && t < SHINE_AT + SHINE_MS
        ? -.4f + 2.3f * (t - SHINE_AT) / SHINE_MS : -9.f;

    int ya = y0_q8 >> 8, yb = (y0_q8 + h_q8 + 255) >> 8, xa = x0_q8 >> 8, xb = (x0_q8 + w_q8 + 255) >> 8;
    if (ya < 0) ya = 0;
    if (yb > edge) yb = edge;
    if (xa < 0) xa = 0;
    if (xb > edge) xb = edge;
    for (int y = ya; y < yb; ++y) {
        const int v_q8 = (int)(((int64_t)(y * 256 + 128 - y0_q8) * step_q8) >> 8) - 128;
        const int iv = v_q8 >> 8, fv = v_q8 & 255;
        for (int x = xa; x < xb; ++x) {
            const int u_q8 = (int)(((int64_t)(x * 256 + 128 - x0_q8) * step_q8) >> 8) - 128;
            const int iu = u_q8 >> 8, fu = u_q8 & 255;
            int c[4] = {0, 0, 0, 0};
            // Bilinear over the four neighbours; outside the image counts as transparent.
            for (int k = 0; k < 4; ++k) {
                const int sx = iu + (k & 1), sy = iv + (k >> 1);
                if (sx < 0 || sy < 0 || sx >= sw || sy >= sh) continue;
                const int weight = ((k & 1) ? fu : 256 - fu) * ((k >> 1) ? fv : 256 - fv);
                const uint8_t *p = src + (sy * sw + sx) * 4;
                for (int ch = 0; ch < 4; ++ch) c[ch] += p[ch] * weight;
            }
            const int a = c[3] >> 16;
            if (!a) continue;
            int r = c[0] >> 16, g = c[1] >> 16, b = c[2] >> 16;
            if (shine > -1.f) {
                // A diagonal glint crossing the mark, as if it caught the light.
                const float d = (float)u_q8 / (sw * 256) + .5f * v_q8 / (sh * 256) - shine;
                const float band = 1.f - fabsf(d) / .12f;
                if (band > 0.f) {
                    const int s = (int)(band * 150);
                    r += (a - r) * s / 255; g += (a - g) * s / 255; b += (a - b) * s / 255;
                }
            }
            blend(&frame[y * edge + x], r, g, b, a);
        }
    }

    if (holding) {
        // Sparkles around the shown mark, each fading in and out on its own beat.
        static const int spots[3][3] = {{-62, 18, 0}, {60, 40, 260}, {48, -8, 520}};
        const int cx = LOGO_CX_Q8 >> 8, cy = (y0_q8 + h_q8 / 2) >> 8, w = w_q8 >> 8, h = h_q8 >> 8;
        for (int i = 0; i < 3; ++i) {
            const int age = (int)(t - GROW_AT - GROW_MS) - spots[i][2];
            if (age < 0 || age > 700) continue;
            const float glow = sinf(age * (3.14159265f / 700));
            sparkle(frame, edge, cx + spots[i][0] * w / 100, cy + spots[i][1] * h / 100,
                    3 + (int)(5 * glow), (int)(255 * glow));
        }
    }

    // Her hands stay in front: she is gripping its upper corners.
    for (int my = 0; my < HANDS_H; ++my) {
        const int sy = HANDS_Y + my, y = sy + bob;
        if (y < 0 || y >= edge) continue;
        for (int mx = 0; mx < HANDS_W; ++mx) {
            const int m = hands[my * HANDS_W + mx], x = HANDS_X + mx;
            if (!m) continue;
            const uint16_t skin = swap16(portrait[sy * edge + x]);
            const int r = (skin >> 11) * 255 / 31, g = (skin >> 5 & 63) * 255 / 63, b = (skin & 31) * 255 / 31;
            blend(&frame[y * edge + x], r * m / 255, g * m / 255, b * m / 255, m);
        }
    }
}
