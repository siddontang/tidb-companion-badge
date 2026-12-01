/* USB-serial test keys for this app (overrides the board's weak default; see
 * components/sdgoods_board/src/sdgoods_console.c). Keeps the default gesture keys and adds
 * 'a'..'d' = tap story tile 1..4 on the picker, so tools/drive.sh can walk every story. */
#include "esp_log.h"
#include "sdgoods_tap.h"

void sdgoods_console_ext_cmd(char c)
{
    switch (c) {
    case '0': sdgoods_tap_synth(180, 218, 0, 0, 1); break;
    case '1': sdgoods_tap_synth(180, 180, 0, 0, 1); break;
    case '2': sdgoods_tap_synth(180, 40, 0, 25, 3); break;     /* swipe down: control center */
    case '3': sdgoods_tap_synth(180, 320, 0, -25, 3); break;   /* swipe up: close overlay */
    case '6': sdgoods_tap_synth(180, 300, 0, 0, 1); break;     /* home: tap to meet TiDB */
    case '8': sdgoods_tap_synth(180, 75, 0, 0, 1); break;
    case 'a': case 'b': case 'c': case 'd': {
        const int i = c - 'a';                                 /* Tile geometry: demo.c tile(). */
        sdgoods_tap_synth(i % 2 ? 248 : 112, i / 2 ? 256 : 150, 0, 0, 1);
        break;
    }
    default: ESP_LOGI("tia", "console key '%c' not used", c); break;
    }
}
