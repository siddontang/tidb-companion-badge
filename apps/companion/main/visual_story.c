#include <stdio.h>
#include <string.h>
#include "visual_story.h"

extern const uint8_t diagram_data[] asm("_binary_diagram_rgb_start");
#define ICON(W, H, O) { .header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = W, .h = H}, \
                        .data_size = (W)*(H)*2, .data = diagram_data+(O) }
#include "diagram_data.h"

enum { WIDTH = 288, HEIGHT = 113, HOOK_AGENTS = 4, NODES = 4, COLS = 12, ROWS = 5, CELLS = COLS * ROWS,
       START_AGENTS = 12, BURST_AGENTS = 1000, STRIP = 24 };
enum { BLUE = 0x9dd6ff, MINT = 0x85e6c9, TEXT = 0xd5e4f2, PATH = 0x45627d, WARN = 0xffb27a,
       NAVY = 0x101c30, PILL = 0x1d2c44, WHITE = 0xffffff };
static const char *const titles[] = {"Agents multiplying?", "Your turn!", "Proven at scale", "That's TiDB!"};
static const char *const QR_URL = "https://www.linkedin.com/in/siddontang/";
static lv_obj_t *stage, *meter_fill, *meter_text, *counter, *node_note;
static lv_obj_t *agents[HOOK_AGENTS], *flow[3], *nodes[NODES], *cells[CELLS], *strip[STRIP];
static int current_scene;

static lv_obj_t *shape(int x, int y, int w, int h, uint32_t color, int radius)
{
    lv_obj_t *obj = lv_obj_create(stage);
    lv_obj_remove_style_all(obj);
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    return obj;
}

static lv_obj_t *picture(const lv_img_dsc_t *asset, int x, int y)
{
    lv_obj_t *obj = lv_img_create(stage);
    lv_img_set_src(obj, asset);
    lv_obj_set_pos(obj, x, y);
    return obj;
}

static lv_obj_t *legend(const char *str, int center, int y, uint32_t color, const lv_font_t *font)
{
    lv_obj_t *label = lv_label_create(stage);
    lv_label_set_text(label, str);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(label, LV_ALIGN_TOP_MID, center - WIDTH / 2, y);
    return label;
}

lv_obj_t *story_create(lv_obj_t *parent)
{
    stage = lv_obj_create(parent);
    lv_obj_remove_style_all(stage);
    lv_obj_clear_flag(stage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(stage, WIDTH, HEIGHT);
    lv_obj_align(stage, LV_ALIGN_TOP_MID, 0, 91);
    current_scene = -1;
    return stage;
}

static void appear(lv_obj_t *obj, int y, int amount)
{
    lv_obj_set_y(obj, y + (1000 - amount) * 7 / 1000);
    lv_obj_set_style_img_opa(obj, (lv_opa_t)(255 * amount / 1000), 0);
}

static int node_y(int i) { return 4 + (i / 2) * 50; }

const char *story_set_scene(story_scene_t scene)
{
    if (current_scene == (int)scene) return titles[scene];
    lv_obj_clean(stage);
    current_scene = scene;
    switch (scene) {
    case SCENE_HOOK:
        for (int i = 0; i < HOOK_AGENTS; ++i) {
            agents[i] = picture(&agent_icon, 6 + (i % 2) * 46, 6 + (i / 2) * 54);
            appear(agents[i], 6 + (i / 2) * 54, 0);
        }
        shape(100, 50, 82, 3, PATH, 1);
        for (int i = 0; i < 3; ++i) flow[i] = shape(100, 46, 10, 10, BLUE, 5);
        picture(&database_icon, 196, 0);
        shape(190, 84, 92, 12, PILL, 6);
        meter_fill = shape(190, 84, 28, 12, BLUE, 6);
        meter_text = legend("Load", 141, 79, TEXT, &lv_font_montserrat_18);
        break;
    case SCENE_SCALE:
        // Left: one small database per agent. Right: TiDB compute nodes.
        counter = legend("12 agents", 72, 0, TEXT, &lv_font_montserrat_18);
        for (int i = 0; i < CELLS; ++i)
            cells[i] = shape(2 + (i % COLS) * 12, 28 + (i / COLS) * 12, 9, 9, i < START_AGENTS ? MINT : PILL, 2);
        legend("1 database each", 72, 92, TEXT, &lv_font_montserrat_14);
        for (int i = 0; i < NODES; ++i) {
            nodes[i] = picture(&cpu_icon, 182 + (i % 2) * 52, node_y(i));
            if (i >= 2) appear(nodes[i], node_y(i), 0);
        }
        node_note = legend("TiDB nodes", 230, 96, TEXT, &lv_font_montserrat_14);
        break;
    case SCENE_PROOF:
        legend("1,000,000+", 144, 6, MINT, &lv_font_montserrat_24);
        legend("databases on TiDB at Manus", 144, 42, TEXT, &lv_font_montserrat_18);
        for (int i = 0; i < STRIP; ++i) strip[i] = shape(6 + i * 12, 86, 9, 9, PILL, 2);
        break;
    case SCENE_CLOSE: {
        lv_obj_t *qr = lv_qrcode_create(stage, 99, lv_color_hex(NAVY), lv_color_hex(WHITE));
        lv_qrcode_update(qr, QR_URL, strlen(QR_URL));
        lv_obj_set_style_border_color(qr, lv_color_hex(WHITE), 0);
        lv_obj_set_style_border_width(qr, 5, 0);
        lv_obj_align(qr, LV_ALIGN_CENTER, 0, 0);
        break;
    }
    }
    return titles[scene];
}

const char *story_tap(story_beat_t beat)
{
    if (beat == BEAT_LAUNCH_PROMPT) return "Scale out";
    if (beat == BEAT_REST_PROMPT) return "Scale to zero";
    return current_scene >= 0 ? titles[current_scene] : "";
}

// Each interval is measured within its spoken cue, in thousandths.
static int ramp(uint32_t t, int start, int end)
{
    if ((int)t <= start) return 0;
    if ((int)t >= end) return 1000;
    return ((int)t - start) * 1000 / (end - start);
}

static void show_count(int agents_now, const char *suffix)
{
    char text[40];
    if (agents_now >= 1000) snprintf(text, sizeof(text), "%d,%03d %s", agents_now / 1000, agents_now % 1000, *suffix ? suffix : "agents");
    else snprintf(text, sizeof(text), "%d agents%s", agents_now, suffix);
    lv_label_set_text(counter, text);
}

static void fill_cells(int lit, uint32_t color)
{
    for (int i = 0; i < CELLS; ++i)
        lv_obj_set_style_bg_color(cells[i], lv_color_hex(i < lit ? color : PILL), 0);
}

void story_animate(story_beat_t beat, uint32_t t)
{
    switch (beat) {
    case BEAT_HOOK: {
        int shown = 0;
        for (int i = 0; i < HOOK_AGENTS; ++i) {
            int a = ramp(t, 60 + i * 150, 160 + i * 150);
            appear(agents[i], 6 + (i / 2) * 54, a);
            if (a) ++shown;
        }
        // More agents send more requests: the stream gets denser as they arrive.
        uint32_t now = lv_tick_get();
        for (int i = 0; i < 3; ++i) {
            lv_obj_set_x(flow[i], 100 + (int)((now / 6 + i * 27) % 76));
            lv_obj_set_style_bg_opa(flow[i], shown > i ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        }
        int load = ramp(t, 150, 760);
        lv_obj_set_width(meter_fill, 28 + 61 * load / 1000);
        bool hot = load > 700;
        lv_obj_set_style_bg_color(meter_fill, lv_color_hex(hot ? WARN : BLUE), 0);
        lv_label_set_text(meter_text, hot ? "97%" : "Load");
        lv_obj_set_style_text_color(meter_text, lv_color_hex(hot ? WARN : TEXT), 0);
        break;
    }
    case BEAT_LAUNCH_PROMPT:
        break;
    case BEAT_BURST: {
        int grow = ramp(t, 0, 550);
        show_count(START_AGENTS + (BURST_AGENTS - START_AGENTS) * grow / 1000, "");
        fill_cells(START_AGENTS + (CELLS - START_AGENTS) * grow / 1000, MINT);
        appear(nodes[2], node_y(2), ramp(t, 180, 330));
        appear(nodes[3], node_y(3), ramp(t, 360, 510));
        break;
    }
    case BEAT_REST_PROMPT:
        show_count(BURST_AGENTS, "");
        fill_cells(CELLS, MINT);
        for (int i = 0; i < NODES; ++i) appear(nodes[i], node_y(i), 1000);
        break;
    case BEAT_REST: {
        // Agents go quiet, then the compute nodes leave one by one.
        int quiet = ramp(t, 0, 300);
        fill_cells(CELLS, quiet >= 1000 ? PATH : MINT);
        if (quiet) for (int i = 0; i < CELLS * quiet / 1000; ++i)
            lv_obj_set_style_bg_color(cells[i], lv_color_hex(PATH), 0);
        for (int i = 0; i < NODES; ++i) {
            int gone = ramp(t, 250 + (NODES - 1 - i) * 110, 350 + (NODES - 1 - i) * 110);
            lv_obj_set_style_img_opa(nodes[i], (lv_opa_t)(255 * (1000 - gone) / 1000), 0);
        }
        bool zero = t >= 700;
        show_count(BURST_AGENTS, quiet >= 1000 ? "idle" : "");
        lv_label_set_text(node_note, zero ? "0 nodes" : "TiDB nodes");
        lv_obj_set_style_text_color(node_note, lv_color_hex(zero ? MINT : TEXT), 0);
        break;
    }
    case BEAT_PROOF: {
        int lit = STRIP * ramp(t, 50, 800) / 1000;
        for (int i = 0; i < STRIP; ++i)
            lv_obj_set_style_bg_color(strip[i], lv_color_hex(i < lit ? MINT : PILL), 0);
        break;
    }
    case BEAT_CLOSE:
        break;
    }
}
