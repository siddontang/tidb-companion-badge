#include "home.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include "home_geometry.h"

/* Each loop: rest, grow (with a little overshoot), one show-off act, shrink. The acts take
 * turns, so the home screen does not repeat itself every four seconds. */
enum { GROW_AT = 1000, GROW_MS = 520, SHOWN_AT = GROW_AT + GROW_MS, SHRINK_AT = 2900, SHRINK_MS = 520 };
typedef enum { ACT_SHINE, ACT_FLIP, ACT_RIPPLE, ACT_COUNT } act_t;
enum { SHINE_AT = 1650, SHINE_MS = 750 };          /* a glint sweeps across */
enum { FLIP_AT = 1600, FLIP_MS = 800 };            /* one coin-like turn */
enum { RIPPLES = 3, RIPPLE_AT = 1560, RIPPLE_EVERY = 300, RIPPLE_MS = 900 };  /* hex waves */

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
    if (t < SHOWN_AT) return ease_out_back((float)(t - GROW_AT) / GROW_MS);
    if (t < SHRINK_AT) return 1.f;
    if (t < SHRINK_AT + SHRINK_MS) return 1.f - ease_in_out((float)(t - SHRINK_AT) / SHRINK_MS);
    return 0.f;
}

static inline uint16_t swap16(uint16_t v) { return (uint16_t)(v << 8 | v >> 8); }

/* Composite premultiplied r, g, b (0..255) with coverage a over one big-endian RGB565 pixel.
 * Shifts only: this runs for every covered pixel, 20 times a second. */
static inline void blend(uint16_t *pixel, int r, int g, int b, int a)
{
    const uint16_t v = swap16(*pixel);
    const int keep = 256 - a - (a >> 7);              /* ~ (255 - a) / 255, in 1/256 */
    const int dr = (v >> 8 & 0xf8) | (v >> 13), dg = (v >> 3 & 0xfc) | (v >> 9 & 3), db = (v << 3 & 0xf8) | (v >> 2 & 7);
    r += dr * keep >> 8; g += dg * keep >> 8; b += db * keep >> 8;
    r = r > 255 ? 255 : r; g = g > 255 ? 255 : g; b = b > 255 ? 255 : b;
    *pixel = swap16((uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3));
}

/* Four-point sparkle. */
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

/* Hexagonal waves leaving the mark. Distance to a pointy-top hexagon's outline, measured as
 * its apothem: max(|x|, |x|/2 + |y|*sqrt(3)/2). */
/* Returns the topmost row drawn on (edge if none). */
static int ripples(uint16_t *frame, int edge, float cx, float cy, float apothem, uint32_t t)
{
    float radius[RIPPLES], strength[RIPPLES], outer = 0.f;
    int live = 0;
    for (int i = 0; i < RIPPLES; ++i) {
        const int age = (int)t - RIPPLE_AT - i * RIPPLE_EVERY;
        if (age < 0 || age >= RIPPLE_MS) continue;
        const float p = (float)age / RIPPLE_MS;
        radius[live] = apothem * (1.f + 1.1f * (1.f - (1.f - p) * (1.f - p)));
        strength[live] = 300.f * (1.f - p);
        if (radius[live] > outer) outer = radius[live];
        ++live;
    }
    if (!live) return edge;
    // Each row crosses a ring in at most two spans (left and right); visit only those.
    // Along a row d(|x|) = max(|x|, |x|/2 + c) rises with |x|, so |x| = D <=> D >= 2c ? D : 2(D - c).
    const float width = 3.4f;
    const int ya = (int)fmaxf(0.f, cy - (outer + width) * 1.1548f), yb = (int)fminf((float)edge, cy + (outer + width) * 1.1548f + 1.f);
    for (int y = ya; y < yb; ++y) {
        const float c = fabsf(y + .5f - cy) * .8660254f;
        for (int i = 0; i < live; ++i) {
            const float lo = radius[i] - width, hi = radius[i] + width;
            if (hi <= c) continue;
            const float from = lo <= c ? 0.f : lo >= 2.f * c ? lo : 2.f * (lo - c);
            const float to = hi >= 2.f * c ? hi : 2.f * (hi - c);
            for (int side = -1; side <= 1; side += 2) {
                int xa = (int)(side < 0 ? cx - to : cx + from), xb = (int)(side < 0 ? cx - from : cx + to) + 1;
                if (side > 0 && from == 0.f) xa = (int)cx + 1;   /* the centre column once */
                if (xa < 0) xa = 0;
                if (xb > edge) xb = edge;
                const float fade = strength[i] / width;
                for (int x = xa; x < xb; ++x) {
                    const float dx = fabsf(x + .5f - cx), slant = .5f * dx + c;
                    const float e = fabsf((dx > slant ? dx : slant) - radius[i]);
                    if (e >= width) continue;
                    const int a = (int)(strength[i] - e * fade);
                    if (a <= 0) continue;
                    const int k = a > 255 ? 255 : a;
                    blend(&frame[y * edge + x], k, k * 150 >> 8, k * 130 >> 8, k);  /* coral glow */
                }
            }
        }
    }
    return ya;
}

int home_draw(uint16_t *frame, const uint16_t *portrait, int edge, int bob, uint32_t ms,
               const uint8_t *logo, const uint8_t *hands)
{
    const uint32_t t = ms % HOME_PERIOD_MS;
    const act_t act = (act_t)(ms / HOME_PERIOD_MS % ACT_COUNT);
    const float shown = lift(t);
    const bool holding = t >= SHOWN_AT && t < SHRINK_AT;

    // Size: grow, then breathe (shine), pulse with each wave (ripple) or hold still (flip).
    float size = 1.f;
    if (holding && act == ACT_SHINE) size += .025f * sinf((t - SHOWN_AT) * (6.2831853f / 1100));
    if (act == ACT_RIPPLE)
        for (int i = 0; i < RIPPLES; ++i) {
            const int age = (int)t - RIPPLE_AT - i * RIPPLE_EVERY;
            if (age >= 0 && age < 260) size += .06f * sinf(age * (3.14159265f / 260));
        }
    // Flip: width follows cos(angle); past a quarter turn the plain back of the coin shows.
    float turn = 1.f;
    if (act == ACT_FLIP && t >= FLIP_AT && t < FLIP_AT + FLIP_MS)
        turn = cosf(6.2831853f * ease_in_out((float)(t - FLIP_AT) / FLIP_MS));
    const bool back = turn < 0.f;
    const float squeeze = fabsf(turn) < .04f ? .04f : fabsf(turn);
    const int shade = (int)(160 + 95 * squeeze);

    const int h_q8 = (int)((LOGO_REST_H_Q8 + (LOGO_SHOW_H_Q8 - LOGO_REST_H_Q8) * shown) * size);
    const int full_w_q8 = h_q8 * LOGO_W / LOGO_H, w_q8 = (int)(full_w_q8 * squeeze);
    // Small sizes sample the half-resolution level so the edges stay smooth.
    const bool half = h_q8 < LOGO_H * 256 * 6 / 10;
    const int sw = half ? LOGO_W / 2 : LOGO_W, sh = half ? LOGO_H / 2 : LOGO_H;
    const uint8_t *src = half ? logo + LOGO_W * LOGO_H * 4 : logo;
    const int ystep_q8 = sh * 65536 / h_q8;
    const int xstep_q8 = (int)((int64_t)sw * 65536 / (w_q8 > 64 ? w_q8 : 64));
    const int x0_q8 = LOGO_CX_Q8 - w_q8 / 2, y0_q8 = LOGO_TOP_Q8 + bob * 256;
    const float shine = act == ACT_SHINE && t >= SHINE_AT && t < SHINE_AT + SHINE_MS
        ? -.4f + 2.3f * (t - SHINE_AT) / SHINE_MS : -9.f;

    int top = edge;
    if (act == ACT_RIPPLE)
        top = ripples(frame, edge, LOGO_CX_Q8 / 256.f, (y0_q8 + h_q8 / 2) / 256.f, full_w_q8 / 512.f, t);

    int ya = y0_q8 >> 8, yb = (y0_q8 + h_q8 + 255) >> 8, xa = x0_q8 >> 8, xb = (x0_q8 + w_q8 + 255) >> 8;
    if (ya < 0) ya = 0;
    if (yb > edge) yb = edge;
    if (xa < 0) xa = 0;
    if (xb > edge) xb = edge;
    if (ya < top) top = ya;
    if (HANDS_Y + bob < top) top = HANDS_Y + bob < 0 ? 0 : HANDS_Y + bob;
    // Source column and weight for each frame column, once per frame.
    int16_t col[360];
    uint8_t col_w[360];
    for (int x = xa; x < xb; ++x) {
        const int u_q8 = (int)(((int64_t)(x * 256 + 128 - x0_q8) * xstep_q8) >> 8) - 128;
        col[x] = (int16_t)(u_q8 >> 8);
        col_w[x] = (uint8_t)(u_q8 & 255);
    }
    const float shine_x = shine > -1.f ? (float)xstep_q8 / (sw * 256) : 0.f;
    for (int y = ya; y < yb; ++y) {
        const int v_q8 = (int)(((int64_t)(y * 256 + 128 - y0_q8) * ystep_q8) >> 8) - 128;
        const int iv = v_q8 >> 8, fv = v_q8 & 255;
        // RGBA bytes read as one little-endian word: r = bits 0-7 ... a = bits 24-31.
        const uint32_t *row0 = iv >= 0 && iv < sh ? (const uint32_t *)src + iv * sw : NULL;
        const uint32_t *row1 = iv + 1 >= 0 && iv + 1 < sh ? (const uint32_t *)src + (iv + 1) * sw : NULL;
        if (!row0 && !row1) continue;
        // Shine: d = u/sw + v/(2 sh) - shine, stepped along the row.
        float d = shine > -1.f ? ((float)(((int64_t)(xa * 256 + 128 - x0_q8) * xstep_q8) >> 8) - 128) / (sw * 256)
                                 + .5f * v_q8 / (sh * 256) - shine : 9.f;
        uint16_t *out = frame + y * edge;
        for (int x = xa; x < xb; ++x, d += shine_x) {
            const int iu = col[x], fu = col_w[x];
            // The four neighbours (outside the image counts as transparent). Inside the flat
            // red and white areas they are equal, which skips the bilinear weights.
            const bool left = iu >= 0 && iu < sw, right = iu + 1 >= 0 && iu + 1 < sw;
            const uint32_t q00 = row0 && left ? row0[iu] : 0, q10 = row0 && right ? row0[iu + 1] : 0;
            const uint32_t q01 = row1 && left ? row1[iu] : 0, q11 = row1 && right ? row1[iu + 1] : 0;
            int r, g, b, a;
            if (q00 == q10 && q00 == q01 && q00 == q11) {
                if (!q00) continue;
                r = q00 & 255; g = q00 >> 8 & 255; b = q00 >> 16 & 255; a = q00 >> 24;
            } else {
                const int w00 = (256 - fu) * (256 - fv) >> 8, w10 = fu * (256 - fv) >> 8;
                const int w01 = (256 - fu) * fv >> 8, w11 = 256 - w00 - w10 - w01;   /* sum is 256 */
                #define MIX(shift) (int)(((q00 >> (shift) & 255) * w00 + (q10 >> (shift) & 255) * w10 \
                                      + (q01 >> (shift) & 255) * w01 + (q11 >> (shift) & 255) * w11) >> 8)
                a = MIX(24);
                if (!a) continue;
                r = MIX(0); g = MIX(8); b = MIX(16);
                #undef MIX
            }
            if (back) { r = a * 220 >> 8; g = a * 21 >> 8; b = a * 11 >> 8; }  /* plain red */
            if (d > -.12f && d < .12f) {
                // A diagonal glint crossing the mark, as if it caught the light.
                const int s = (int)((1.f - fabsf(d) / .12f) * 150);
                r += (a - r) * s >> 8; g += (a - g) * s >> 8; b += (a - b) * s >> 8;
            }
            if (shade < 255) { r = r * shade >> 8; g = g * shade >> 8; b = b * shade >> 8; }
            if (a >= 255)   // most of the mark is opaque: no need to read the frame (PSRAM) back
                out[x] = swap16((uint16_t)((r > 255 ? 255 : r) >> 3 << 11 | (g > 255 ? 255 : g) >> 2 << 5 | (b > 255 ? 255 : b) >> 3));
            else
                blend(&out[x], r, g, b, a);
        }
    }

    // Sparkles around the shown mark (after the turn, when flipping), each on its own beat.
    const int sparkle_from = act == ACT_FLIP ? FLIP_AT + FLIP_MS - 250 : SHOWN_AT;
    if (holding && act != ACT_RIPPLE) {
        static const int spots[3][3] = {{-64, 16, 0}, {62, 40, 260}, {50, -6, 520}};
        const int cx = LOGO_CX_Q8 >> 8, cy = (y0_q8 + h_q8 / 2) >> 8, w = full_w_q8 >> 8, h = h_q8 >> 8;
        for (int i = 0; i < 3; ++i) {
            const int age = (int)t - sparkle_from - spots[i][2];
            if (age < 0 || age > 700) continue;
            const float glow = sinf(age * (3.14159265f / 700));
            sparkle(frame, edge, cx + spots[i][0] * w / 100, cy + spots[i][1] * h / 100,
                    3 + (int)(6 * glow), (int)(255 * glow));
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
    return top;
}
