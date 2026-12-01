/* Render the home animation off-device: compiles main/home.c for the host and writes raw
 * RGB565 (big-endian) portrait frames, one per 50 ms (the badge's animation tick), to stdout.
 * Used by tools/home_preview.sh. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "home.h"
#include "portraits.h"

static void *slurp(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    void *data = malloc(n);
    if (fread(data, 1, n, f) != (size_t)n) exit(1);
    fclose(f);
    return data;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "apps/companion/main";
    char path[512];
    enum { EDGE = PORTRAIT_SIZE };
    snprintf(path, sizeof path, "%s/portrait.rgb", dir); uint16_t *portrait = slurp(path);
    snprintf(path, sizeof path, "%s/logo.rgba", dir); uint8_t *logo = slurp(path);
    snprintf(path, sizeof path, "%s/hands.a8", dir); uint8_t *hands = slurp(path);
    static uint16_t frame[EDGE * EDGE];
    for (uint32_t ms = 0; ms < 3 * HOME_PERIOD_MS; ms += 50)   /* every act once */ {
        // Same body bob as demo.c move_art() on the home page (hair drift omitted).
        const int bob = (int)lroundf(1.5f * sinf((ms % 4000) * (6.2831853f / 4000)));
        for (int y = 0; y < EDGE; ++y) {
            int sy = y - bob; sy = sy < 0 ? 0 : sy >= EDGE ? EDGE - 1 : sy;
            memcpy(frame + y * EDGE, portrait + sy * EDGE, EDGE * 2);
        }
        home_draw(frame, portrait, EDGE, bob, ms, logo, hands);
        fwrite(frame, 2, EDGE * EDGE, stdout);
    }
    return 0;
}
