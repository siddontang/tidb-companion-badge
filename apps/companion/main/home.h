#pragma once
/* Home screen: Tia holds up the TiDB mark, which keeps growing toward the viewer and settling
 * back. Pure pixel code (no LVGL), so tools can render it off-device too. */
#include <stdint.h>

enum {
    HOME_PERIOD_MS = 4000,   /* one rest -> show -> rest loop; the show-off act changes each loop */
    HOME_PRESENT_MS = 1520,  /* the mark is fully shown (Tia nods here) */
};

/* Draw the mark and Tia's hands into an RGB565 (big-endian) portrait frame.
 * portrait: the unmodified artwork the frame was built from; bob: its vertical offset;
 * logo: logo.rgba; hands: hands.a8 (assets/home.py).
 * Returns the topmost frame row it drew on; rows above it are the plain portrait. */
int home_draw(uint16_t *frame, const uint16_t *portrait, int edge, int bob, uint32_t ms,
               const uint8_t *logo, const uint8_t *hands);
