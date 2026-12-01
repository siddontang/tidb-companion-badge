#include <string.h>
#include "stage.h"

extern const uint8_t diagram_data[] asm("_binary_diagram_rgb_start");
#define ICON(W, H, O) { .header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = W, .h = H}, \
                        .data_size = (W)*(H)*2, .data = diagram_data+(O) }
#include "diagram_data.h"

enum { STRIP = 24 };
static const char *const QR_URL = "https://www.linkedin.com/in/siddontang/";
static lv_obj_t *stage, *strip[STRIP];
static int current_scene;

lv_obj_t *shape(int x, int y, int w, int h, uint32_t color, int radius)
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

lv_obj_t *picture(const lv_img_dsc_t *asset, int x, int y)
{
    lv_obj_t *obj = lv_img_create(stage);
    lv_img_set_src(obj, asset);
    lv_obj_set_pos(obj, x, y);
    return obj;
}

lv_obj_t *legend(const char *text, int center_x, int y, uint32_t color, const lv_font_t *font)
{
    lv_obj_t *label = lv_label_create(stage);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_y(label, y);
    legend_text(label, text, center_x);
    return label;
}

void legend_text(lv_obj_t *label, const char *text, int center_x)
{
    // Centre on center_x, but keep the whole text inside the stage so no glyph is cut off.
    enum { MARGIN = 4 };
    lv_label_set_text(label, text);
    lv_point_t size;
    const lv_font_t *font = lv_obj_get_style_text_font(label, 0);
    lv_txt_get_size(&size, text, font, 0, lv_obj_get_style_text_line_space(label, 0), LV_COORD_MAX,
                    LV_TEXT_FLAG_NONE);
    int x = center_x - size.x / 2;
    if (x > STAGE_W - MARGIN - size.x) x = STAGE_W - MARGIN - size.x;
    if (x < MARGIN) x = MARGIN;
    lv_obj_set_x(label, x);
}

void appear(lv_obj_t *obj, int y, int amount)
{
    lv_obj_set_y(obj, y + (1000 - amount) * 7 / 1000);
    lv_obj_set_style_img_opa(obj, (lv_opa_t)(255 * amount / 1000), 0);
}

void fade(lv_obj_t *obj, int amount)
{
    lv_obj_set_style_opa(obj, (lv_opa_t)(255 * amount / 1000), 0);
}

int ramp(uint32_t t, int start, int end)
{
    if ((int)t <= start) return 0;
    if ((int)t >= end) return 1000;
    return ((int)t - start) * 1000 / (end - start);
}

void dots(lv_obj_t *const *dot, int n, int x0, int span, int active)
{
    uint32_t now = lv_tick_get();
    for (int i = 0; i < n; ++i) {
        lv_obj_set_x(dot[i], x0 + (int)((now / 6 + i * (span / n + 2)) % span));
        lv_obj_set_style_bg_opa(dot[i], i < active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    }
}

lv_obj_t *stage_create(lv_obj_t *parent)
{
    stage = lv_obj_create(parent);
    lv_obj_remove_style_all(stage);
    lv_obj_clear_flag(stage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(stage, STAGE_W, STAGE_H);
    lv_obj_align(stage, LV_ALIGN_TOP_MID, 0, 111);
    current_scene = -1;
    return stage;
}

static const char *title(const story_t *story, story_scene_t scene)
{
    switch (scene) {
    case SCENE_HOOK: return story->hook_title;
    case SCENE_ACT: return "Your turn!";
    case SCENE_PROOF: return "Proven at scale";
    default: return "That's TiDB!";
    }
}

const char *stage_set_scene(const story_t *story, story_scene_t scene)
{
    if (current_scene == (int)scene) return title(story, scene);
    lv_obj_clean(stage);
    current_scene = scene;
    switch (scene) {
    case SCENE_HOOK:
    case SCENE_ACT:
        story->build(scene);
        break;
    case SCENE_PROOF:
        legend(story->proof_figure, STAGE_W / 2, 6, MINT, &lv_font_montserrat_24);
        legend(story->proof_text, STAGE_W / 2, 42, TEXT, &lv_font_montserrat_18);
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
    return title(story, scene);
}

void stage_animate(const story_t *story, story_beat_t beat, uint32_t t)
{
    if (beat == BEAT_PROOF) {
        int lit = STRIP * ramp(t, 50, 800) / 1000;
        for (int i = 0; i < STRIP; ++i)
            lv_obj_set_style_bg_color(strip[i], lv_color_hex(i < lit ? MINT : PILL), 0);
    } else if (beat != BEAT_CLOSE) {
        story->animate(beat, t);
    }
}
