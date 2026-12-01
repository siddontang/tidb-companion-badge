#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "miniz.h"
#include "nvs.h"
#include "sdgoods_nvs.h"
#include "sdgoods_board.h"
#include "sdgoods_cc.h"
#include "sdgoods_tap.h"
#include "sugarat_audio.h"

#include "home.h"
#include "home_geometry.h"
#include "portraits.h"
#include "stage.h"

extern const uint8_t bundle_start[] asm("_binary_show_z_start");
extern const uint8_t bundle_end[] asm("_binary_show_z_end");
extern const uint8_t face_art[] asm("_binary_mini_rgb_start");
extern const uint16_t full_eyes[] asm("_binary_portrait_eyes_rgb_start");
extern const uint16_t close_eyes[] asm("_binary_outfit_eyes_rgb_start");
extern const uint8_t talk_art[] asm("_binary_talk_rgb_start");
static int16_t *speech_pcm;          /* The selected story's narration, decoded. */
static const story_t *story;
typedef enum { HOME, CLOSE_UP, PICK, INTRO } page_t;
typedef enum { GREET, START, RESET, INTERACT, CHOOSE } action_t;  /* CHOOSE + i picks story i. */
static size_t segment;
static uint32_t segment_started;
static lv_obj_t *heading, *caption, *hint, *note, *stage;
static bool waiting, prompt_heard, responding;
static uint32_t prompt_done_at, agent_number;
enum { AUTO_TAP_MS = 7000, HOLD_MS = 15000, FADE_MS = 420 };
static bool ending_hold, fading;
static uint32_t hold_started;
static const uint32_t background = 0x101c30, pale = 0xb8dbff, white = 0xf6f8ff;
static lv_obj_t *screen, *content, *art;
static lv_obj_t *small_face;
static bool mouth_open;
static uint16_t *pixels;
static const uint8_t *logo_art, *hands_mask;   /* assets/home.py, in the media bundle */
static uint32_t presented_loop;                  /* home loop in which Tia last nodded */
static bool art_drawn, drawn_blink;              /* what `pixels` holds (move_art) */
static int drawn_bob, drawn_top;
static lv_img_dsc_t frame;
static const lv_img_dsc_t face = {
    .header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = 86, .h = 76},
    .data_size = 86 * 76 * 2, .data = face_art
};
static const lv_img_dsc_t talking = {
    .header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = 86, .h = 76},
    .data_size = 86 * 76 * 2, .data = talk_art
};
static sdgoods_tap_ctx_t taps[8];
static unsigned tap_count;
static page_t page;
static bool audio_ready;
static uint32_t entered, greeted_at;
static bool greeting;
typedef struct {
    const uint8_t *artwork;
    const uint16_t *closed_eyes;
    int edge, eye_x, eye_y, eye_width, eye_height;
} portrait_view_t;
static portrait_view_t full_view = {NULL, full_eyes, PORTRAIT_GEOMETRY};
static portrait_view_t close_view = {NULL, close_eyes, OUTFIT_GEOMETRY};
static const char *const page_names[] = {"portrait","close-up","picker","introduction"};

static void show(page_t next);

static bool is_prompt(story_beat_t beat) { return beat == BEAT_PROMPT1 || beat == BEAT_PROMPT2; }

/* Narration is IMA ADPCM at 12 kHz (4 bits per sample, low nibble first, state starts at 0),
 * upsampled 3:4 to the 16 kHz I2S rate. Mirrors badge_playback() in assets/speech.py. */
typedef struct { const uint8_t *code; uint32_t next; int predicted, index; } adpcm_t;

static int16_t adpcm_sample(adpcm_t *d)
{
    static const int16_t steps[89] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
        73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
        449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
        2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
        9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static const int8_t index_step[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
    const int code = (d->code[d->next / 2] >> ((d->next & 1) * 4)) & 15, step = steps[d->index];
    int delta = step >> 3;
    if (code & 4) delta += step;
    if (code & 2) delta += step >> 1;
    if (code & 1) delta += step >> 2;
    d->predicted += code & 8 ? -delta : delta;
    d->predicted = d->predicted > 32767 ? 32767 : d->predicted < -32768 ? -32768 : d->predicted;
    d->index += index_step[code & 7];
    d->index = d->index < 0 ? 0 : d->index > 88 ? 88 : d->index;
    ++d->next;
    return (int16_t)d->predicted;
}

static void decode_speech(const story_t *chosen)
{
    // speech.py stores ceil(samples * 3/4) + 1 low-rate samples, so i + 1 is always present.
    const uint32_t needed = (chosen->samples * 3 + 3) / 4 + 1;
    ESP_ERROR_CHECK((uint32_t)(chosen->adpcm_end - chosen->adpcm) * 2 >= needed ? ESP_OK : ESP_ERR_INVALID_SIZE);
    adpcm_t d = {.code = chosen->adpcm};
    int a = adpcm_sample(&d), b = adpcm_sample(&d);
    for (uint32_t j = 0; j < chosen->samples; ++j) {
        const uint32_t i = (j * 3) >> 2, frac = (j * 3) & 3;
        while (d.next < i + 2) { a = b; b = adpcm_sample(&d); }
        speech_pcm[j] = (int16_t)(a + (b - a) * (int)frac / 4);
    }
}

static void load_media(void)
{
    size_t full_bytes = full_view.edge * full_view.edge * 2;
    size_t close_bytes = close_view.edge * close_view.edge * 2;
    const size_t logo_bytes = LOGO_W * LOGO_H * 4 + (LOGO_W / 2) * (LOGO_H / 2) * 4;
    size_t total = full_bytes + close_bytes + logo_bytes + HANDS_W * HANDS_H;
    uint32_t longest = 0;
    for (size_t i = 0; i < story_count; ++i)
        if (stories[i]->samples > longest) longest = stories[i]->samples;
    speech_pcm = heap_caps_malloc(longest * sizeof(*speech_pcm), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    uint8_t *buffer = heap_caps_malloc(total, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    tinfl_decompressor *decoder = heap_caps_calloc(1, sizeof(*decoder), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(buffer && decoder && speech_pcm ? ESP_OK : ESP_ERR_NO_MEM);
    tinfl_init(decoder);
    size_t input = bundle_end - bundle_start, output = total;
    tinfl_status result = tinfl_decompress(decoder, bundle_start, &input, buffer, buffer, &output,
        TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    heap_caps_free(decoder);
    ESP_ERROR_CHECK(result == TINFL_STATUS_DONE && output == total ? ESP_OK : ESP_ERR_INVALID_SIZE);
    full_view.artwork = buffer;
    close_view.artwork = buffer + full_bytes;
    logo_art = buffer + full_bytes + close_bytes;
    hands_mask = logo_art + logo_bytes;
}

static void present_segment(size_t index)
{
    segment = index;
    segment_started = lv_tick_get();
    const story_cue_t *item = &story->cues[index];
    lv_label_set_text(heading, stage_set_scene(story, item->scene));
    stage_animate(story, item->beat, 0);
    lv_label_set_text(caption, item->caption);
    waiting = is_prompt(item->beat);
    prompt_heard = false;
    if (waiting) {
        // No button: the whole screen (or the side key) answers the prompt.
        lv_label_set_text(hint, "Tap anywhere");
        lv_obj_set_style_text_color(hint, lv_color_hex(0x85e6c9), 0);
        lv_obj_clear_flag(hint, LV_OBJ_FLAG_HIDDEN);
    } else if (!responding) {
        lv_obj_add_flag(hint, LV_OBJ_FLAG_HIDDEN);
    }
    if (item->scene == SCENE_CLOSE) {
        lv_label_set_text_fmt(note, "You were visitor #%lu", (unsigned long)agent_number);
        lv_obj_clear_flag(note, LV_OBJ_FLAG_HIDDEN);
    }
    if (audio_ready) {
        const int16_t *pcm = speech_pcm + item->start;
        esp_err_t status = sugarat_audio_play_pcm(pcm, item->samples);
        if (status != ESP_OK) ESP_LOGW("tia", "Narration: %s", esp_err_to_name(status));
    }
    ESP_LOGI("tia", "%s cue %u: %s", story->id, (unsigned)index + 1, item->caption);
}

static void count_agent(void)
{
    // One number per visitor run, kept across power cycles in this app's own namespace.
    sdgoods_nvs_ensure();
    nvs_handle_t handle;
    uint32_t stored = agent_number;
    if (nvs_open("tia", NVS_READWRITE, &handle) == ESP_OK) {
        if (nvs_get_u32(handle, "agents", &stored) != ESP_OK) stored = 0;
        agent_number = stored + 1;
        if (nvs_set_u32(handle, "agents", agent_number) != ESP_OK || nvs_commit(handle) != ESP_OK)
            ESP_LOGW("tia", "agent counter not saved");
        nvs_close(handle);
    } else {
        agent_number += 1;
        ESP_LOGW("tia", "agent counter unavailable");
    }
}

static void answer(bool automatic)
{
    const story_cue_t *item = &story->cues[segment];
    const int which = item->beat == BEAT_PROMPT1 ? 0 : 1;
    waiting = false;
    if (audio_ready) sugarat_audio_stop();
    lv_label_set_text_fmt(hint, LV_SYMBOL_OK "  %s", story->done[which]);
    lv_obj_set_style_text_color(hint, lv_color_hex(0x7f93b0), 0);
    lv_obj_set_style_text_opa(hint, LV_OPA_COVER, 0);
    ESP_LOGI("tia", "visitor %s: %s", automatic ? "timeout" : "tap", story->done[which]);
    responding = true;
    present_segment(segment + 1);
    lv_label_set_text(heading, story->tap_title[which]);
}

static void interact(void)
{
    if (waiting) answer(false);
}

static void replay(void)
{
    if (audio_ready) sugarat_audio_stop();
    show(INTRO);
}

static void tap(void *arg)
{
    action_t action = (action_t)(uintptr_t)arg;
    if (action >= CHOOSE) {
        if (page != PICK) return;
        story = stories[action - CHOOSE];
        decode_speech(story);
        ESP_LOGI("tia", "story %s", story->id);
        show(INTRO);
        return;
    }
    switch (action) {
    case GREET:
        greeted_at = lv_tick_get();
        greeting = true;
        ESP_LOGI("tia", "greeting in %s", page_names[page]);
        break;
    case START: show(PICK); break;
    case INTERACT:
        if (page != INTRO) break;
        if (ending_hold) replay();
        else interact();
        break;
    case RESET:
        if (page == INTRO && (waiting || responding)) {
            // The side key answers a prompt; it never stops the demo mid-tap.
            interact();
            break;
        }
        if (audio_ready) sugarat_audio_stop();
        show(HOME); break;
    case CHOOSE: break;   /* Handled above. */
    }
}

static void bind(lv_obj_t *object, action_t action)
{
    assert(tap_count < sizeof(taps) / sizeof(taps[0]));
    sdgoods_tap_keep_interactive(object);
    sdgoods_tap_bind(object, &taps[tap_count++], tap, (void *)(uintptr_t)action);
}

static lv_obj_t *label(const char *text, int y, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *item = lv_label_create(content);
    lv_label_set_text(item, text);
    lv_obj_set_style_text_font(item, font, 0);
    lv_obj_set_style_text_color(item, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(item, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(item, LV_ALIGN_TOP_MID, 0, y);
    return item;
}

static void tile(const story_t *item, int index)
{
    lv_obj_t *box = lv_obj_create(content);
    lv_obj_remove_style_all(box);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(box, 132, 100);
    lv_obj_set_pos(box, index % 2 ? 182 : 46, index / 2 ? 206 : 100);
    lv_obj_set_style_radius(box, 18, 0);
    // Navy fill like the icons' own background, so the artwork has no visible box.
    lv_obj_set_style_bg_color(box, lv_color_hex(background), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(box, lv_color_hex(0x35507a), 0);
    lv_obj_set_style_border_width(box, 2, 0);
    lv_obj_set_style_border_color(box, lv_color_hex(0x99cbff), LV_STATE_PRESSED);
    lv_obj_t *icon = lv_img_create(box);
    lv_img_set_src(icon, item->icon);
    int h = item->icon->header.h;
    if (h > 42) lv_img_set_zoom(icon, 256 * 42 / h);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 34 - h / 2);
    lv_obj_t *name = lv_label_create(box);
    lv_label_set_text(name, item->label);
    lv_obj_set_style_text_font(name, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(name, lv_color_hex(white), 0);
    lv_obj_align(name, LV_ALIGN_TOP_MID, 0, 64);
    bind(box, (action_t)(CHOOSE + index));
}

static void move_art(uint32_t elapsed)
{
    bool zoom = page == CLOSE_UP;
    const portrait_view_t *view = zoom ? &close_view : &full_view;
    const uint16_t *source = (const uint16_t *)view->artwork;
    int w = frame.header.w, h = frame.header.h;
    float phase = (elapsed % 4000) * (6.2831853f / 4000);
    const uint32_t age = lv_tick_elaps(greeted_at);
    if (greeting && age >= 550) greeting = false;
    const bool blink = greeting ? age < 220 : elapsed % 4150 >= 3850 && elapsed % 4150 < 4000;
    int bob = zoom ? 0 : (int)lroundf(1.5f * sinf(phase));
    if (greeting) bob += (int)lroundf(3.0f * sinf(age * (3.14159265f / 550)));
    // Rows above the swaying hair are the same as last frame unless Tia moved or blinked, or
    // the logo drew there last time: skip rebuilding and re-sending them.
    const float pinned = zoom ? .12f : .40f;
    int keep = 0;
    if (art_drawn && bob == drawn_bob && blink == drawn_blink) {
        keep = (int)(h * pinned);
        if (keep > drawn_top) keep = drawn_top;
    }
    art_drawn = true; drawn_bob = bob; drawn_blink = blink; drawn_top = h;
    for (int y = keep; y < h; ++y) {
        int sy = y - bob;
        if (sy < 0) sy = 0;
        if (sy >= h) sy = h - 1;
        const uint16_t *src = source + sy * w;
        uint16_t *dst = pixels + y * w;
        memcpy(dst, src, w * sizeof(*src));
        if (blink && sy >= view->eye_y && sy < view->eye_y + view->eye_height) {
            const uint16_t *row = view->closed_eyes + (sy - view->eye_y) * view->eye_width;
            memcpy(dst + view->eye_x, row, view->eye_width * sizeof(*dst));
        }
        // Pin the lettering and face. Displace the flowing side locks, sleeves and ribbons.
        float weight = fmaxf(0.f, ((float)y/h - pinned) * 1.65f);
        int drift = (int)lroundf(4 * weight * sinf(phase + 3.f * y / h));
        if (!drift) continue;
        int wing = w * (zoom ? 30 : 32) / 100;
        // dx = drift * (wing - edge) / wing, stepped in 16.16 fixed point (no per-pixel divide).
        const int32_t step = drift * 65536 / wing;
        int32_t shift = drift * 65536;
        for (int edge = 0; edge < wing; ++edge, shift -= step) {
            int dx = shift / 65536;
            int sample = edge - dx;
            if (sample < 0) sample = 0;
            dst[edge] = src[sample];
            dst[w-1-edge] = src[w-1-sample];
        }
    }
    if (page == HOME) {
        // Tia holds up the TiDB mark; she nods each time it is fully shown.
        drawn_top = home_draw(pixels, source, w, bob, elapsed, logo_art, hands_mask);
        if (drawn_top < keep) keep = drawn_top;
        const uint32_t loop = elapsed / HOME_PERIOD_MS + 1;
        if (elapsed % HOME_PERIOD_MS >= HOME_PRESENT_MS && presented_loop != loop) {
            presented_loop = loop;
            greeted_at = lv_tick_get();
            greeting = true;
        }
    }
    lv_area_t dirty;
    lv_obj_get_coords(art, &dirty);
    dirty.y1 += keep;
    lv_obj_invalidate_area(art, &dirty);
}

static void portrait(bool zoom)
{
    int w = zoom ? close_view.edge : full_view.edge, h = w;
    frame = (lv_img_dsc_t){.header = {.cf = LV_IMG_CF_TRUE_COLOR, .w = w, .h = h},
                           .data_size = w*h*2, .data = (const uint8_t *)pixels};
    lv_img_cache_invalidate_src(&frame);
    art_drawn = false;
    art = lv_img_create(content);
    lv_img_set_src(art, &frame);
    lv_obj_align(art, LV_ALIGN_TOP_MID, 0, zoom ? 0 : PORTRAIT_Y);
    bind(art, zoom ? GREET : START);   /* Home: tapping Tia starts too. */
    move_art(0);
}

static void face_icon(void)
{
    lv_obj_t *icon = small_face = lv_img_create(content);
    lv_img_set_src(icon, &face);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 14);
    lv_img_set_zoom(icon, 164);
}

static void slide_in(void *object, int32_t offset) { lv_obj_set_y(object, offset); }

static void show(page_t next)
{
    // Keep the physical screen and its shell bindings. Replace just the previous scene.
    if (content) lv_obj_del_async(content);
    page = next;
    greeting = false;
    ending_hold = false;
    fading = false;
    waiting = false;
    responding = false;
    entered = lv_tick_get();
    art = NULL; small_face = NULL; mouth_open = false; tap_count = 0;
    content = lv_obj_create(screen);
    // Stay beneath the shell's gesture catchers (top swipe-down opens the control center).
    lv_obj_move_background(content);
    lv_obj_remove_style_all(content);
    lv_obj_set_size(content, 360, 360);
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(content, lv_color_hex(background), 0);
    lv_obj_set_style_bg_opa(content, LV_OPA_COVER, 0);
    if (page == HOME || page == CLOSE_UP) {
        presented_loop = 0;
        portrait(page == CLOSE_UP);
        if (page == HOME) bind(content, START);   /* No button: tap anywhere to start. */
    } else if (page == PICK) {
        label("Pick a story", 54, &lv_font_montserrat_24, pale);
        for (size_t i = 0; i < story_count; ++i) tile(stories[i], (int)i);
    } else {
        count_agent();
        face_icon();
        heading = label("", 76, &lv_font_montserrat_24, pale);
        stage = stage_create(content);
        bind(stage, INTERACT);
        bind(content, INTERACT);
        caption = label("", 229, &lv_font_montserrat_18, white);
        lv_obj_set_width(caption, 275);
        lv_label_set_long_mode(caption, LV_LABEL_LONG_WRAP);
        note = label("", 260, &lv_font_montserrat_14, 0x85e6c9);
        lv_obj_add_flag(note, LV_OBJ_FLAG_HIDDEN);
        hint = label("", 310, &lv_font_montserrat_18, 0x85e6c9);
        lv_obj_add_flag(hint, LV_OBJ_FLAG_HIDDEN);
        present_segment(0);
    }
    lv_anim_t a;
    lv_anim_init(&a); lv_anim_set_var(&a, content); lv_anim_set_exec_cb(&a, slide_in);
    lv_anim_set_values(&a, 8, 0); lv_anim_set_time(&a, 180);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out); lv_anim_start(&a);
    ESP_LOGI("tia", "scene %s", page_names[page]);
}

static void animate(lv_timer_t *timer)
{
    (void)timer;
    if (lv_scr_act() != screen || sdgoods_app_shell_menu_is_open()) return;
    const uint32_t elapsed = lv_tick_elaps(entered);
    if (art) move_art(elapsed);
    if (page != INTRO) return;
    if (ending_hold) {
        uint32_t held = lv_tick_elaps(hold_started);
        if (held >= HOLD_MS + FADE_MS + 60) show(HOME);
        else if (held >= HOLD_MS && !fading) {
            fading = true;
            lv_obj_fade_out(content, FADE_MS, 0);
        }
        return;
    }
    sugarat_audio_status_t audio = {0};
    bool playing = audio_ready && sugarat_audio_get_status(&audio)
                   && audio.state == SUGARAT_AUDIO_STATE_PLAYING;
    const story_cue_t *item = &story->cues[segment];
    uint32_t cue_ms = playing ? audio.progress_ms : lv_tick_elaps(segment_started);
    uint32_t progress = cue_ms * 1000u / (item->samples / 16u);
    stage_animate(story, item->beat, progress > 1000 ? 1000 : progress);
    if (waiting) {
        // Breathe the hint so it reads as "touch me" without a button outline.
        float pulse = 0.5f + 0.5f * sinf(lv_tick_elaps(segment_started) * (6.2831853f / 1400));
        lv_obj_set_style_text_opa(hint, (lv_opa_t)(150 + 105 * pulse), 0);
    }
    bool open = false;
    if (playing) {
        const int16_t *pcm = speech_pcm + item->start;
        size_t i = audio.progress_ms * 16u;
        uint32_t level = 0;
        for (size_t j = i; j < i + 160 && j < item->samples; j += 4)
            level += abs(pcm[j]);
        open = level > 40u * 580u;
    }
    if (open != mouth_open) {
        mouth_open = open;
        lv_img_set_src(small_face, open ? &talking : &face);
    }
    if (!playing && lv_tick_elaps(segment_started) >= item->samples / 16u + 225u) {
        if (waiting) {
            // Prompt spoken: give the visitor a moment, then Tia taps for them.
            if (!prompt_heard) { prompt_heard = true; prompt_done_at = lv_tick_get(); }
            else if (lv_tick_elaps(prompt_done_at) >= AUTO_TAP_MS) answer(true);
            return;
        }
        responding = false;
        if (segment + 1 < STORY_CUES) present_segment(segment + 1);
        else {
            ending_hold = true;
            hold_started = lv_tick_get();
            lv_label_set_text(hint, LV_SYMBOL_REFRESH "  Tap to replay");
            lv_obj_set_style_text_color(hint, lv_color_hex(0x7f93b0), 0);
            lv_obj_set_style_text_opa(hint, LV_OPA_COVER, 0);
            lv_obj_clear_flag(hint, LV_OBJ_FLAG_HIDDEN);
            ESP_LOGI("tia", "recap complete, holding for replay");
        }
    }
}

static void handle_side_key(void *unused)
{
    (void)unused;
    if (sdgoods_cc_power_short()) return;
    if (page == HOME) show(CLOSE_UP);
    else if (page == PICK || (page == INTRO && ending_hold)) show(HOME);
    else tap((void *)(uintptr_t)RESET);
}

static bool side_key(void)
{
    // Physical and USB test key events both update the scene on the LVGL thread.
    sdgoods_lvgl_post(handle_side_key, NULL);
    return true;
}

void app_main(void)
{
    gpio_config_t power = {.pin_bit_mask = 1ULL << BOARD_BAT_CONTROL_GPIO, .mode = GPIO_MODE_OUTPUT};
    ESP_ERROR_CHECK(gpio_config(&power));
    gpio_set_level(BOARD_BAT_CONTROL_GPIO, BOARD_BAT_CONTROL_LATCH_LEVEL);
    sdgoods_lcd_init_panel(); sdgoods_lcd_apply_vendor_madctl(); sdgoods_key_init();
    sdg_i18n_init(); sdgoods_lvgl_init();
    ESP_ERROR_CHECK(sdgoods_touch_init());
    load_media();
    pixels = heap_caps_malloc(close_view.edge * close_view.edge * sizeof(*pixels), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    ESP_ERROR_CHECK(pixels ? ESP_OK : ESP_ERR_NO_MEM);
    screen = lv_obj_create(NULL);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(background), 0);
    lv_scr_load(screen);
    show(HOME);
    lv_refr_now(NULL);
    sdgoods_lcd_set_backlight(60);
    audio_ready = sugarat_audio_init(NULL) == ESP_OK;
    sdgoods_app_shell_init();
    sdgoods_set_power_short_handler(side_key);
    lv_timer_create(animate, 50, NULL);
    esp_ota_mark_app_valid_cancel_rollback();
    ESP_LOGI("tia", "offline ready, narration %s", audio_ready ? "ready" : "unavailable");
    sdgoods_lvgl_loop();
}
