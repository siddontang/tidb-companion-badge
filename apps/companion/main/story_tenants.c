/* Story 3, SaaS multi-tenancy: hundreds of per-customer clusters become schemas in one TiDB
 * cluster; a new customer is just a new schema. */
#include <stdio.h>
#include "stage.h"
#include "speech_tenants.h"

enum { COLS = 12, ROWS = 5, CELLS = COLS * ROWS, NEW_CELL = CELLS - 1 };
static lv_obj_t *cells[CELLS], *counter, *meter_fill, *meter_text, *store, *store_note, *ready;
static lv_obj_t *flow[3];

static int cell_x(int i) { return 2 + (i % COLS) * 12; }
static int cell_y(int i) { return 28 + (i / COLS) * 12; }

static void build(story_scene_t scene)
{
    counter = legend("12 clusters", 72, 0, TEXT, &lv_font_montserrat_18);
    for (int i = 0; i < CELLS; ++i) cells[i] = shape(cell_x(i), cell_y(i), 9, 9, PILL, 2);
    if (scene == SCENE_HOOK) {
        // One cluster per customer: the fleet (and the on-call load) keeps growing.
        legend("1 per customer", 72, 92, TEXT, &lv_font_montserrat_14);
        legend("Ops load", 236, 30, TEXT, &lv_font_montserrat_14);
        shape(190, 54, 92, 12, PILL, 6);
        meter_fill = shape(190, 54, 20, 12, BLUE, 6);
        meter_text = legend("", 236, 74, WARN, &lv_font_montserrat_18);
        return;
    }
    legend("tenants", 72, 92, TEXT, &lv_font_montserrat_14);
    shape(152, 40, 40, 3, PATH, 1);
    for (int i = 0; i < 3; ++i) flow[i] = shape(152, 36, 10, 10, BLUE, 5);
    store = picture(&database_icon, 200, 0);
    appear(store, 0, 0);
    store_note = legend("1 TiDB cluster", 238, 72, TEXT, &lv_font_montserrat_14);
    fade(store_note, 0);
    ready = legend(LV_SYMBOL_OK " Ready", 238, 92, MINT, &lv_font_montserrat_14);
    lv_obj_add_flag(ready, LV_OBJ_FLAG_HIDDEN);
}

static void fill(int lit, uint32_t color)
{
    for (int i = 0; i < CELLS; ++i)
        lv_obj_set_style_bg_color(cells[i], lv_color_hex(i < lit ? color : PILL), 0);
}

static void count(const char *text) { legend_text(counter, text, 72); }

static void animate(story_beat_t beat, uint32_t t)
{
    switch (beat) {
    case BEAT_HOOK: {
        int grow = ramp(t, 50, 700);
        fill(12 + (NEW_CELL - 12) * grow / 1000, BLUE);
        char text[24];
        snprintf(text, sizeof(text), "%d clusters", 12 + 738 * grow / 1000);
        count(text);
        lv_obj_set_width(meter_fill, 20 + 72 * grow / 1000);
        bool hot = grow > 800;
        lv_obj_set_style_bg_color(meter_fill, lv_color_hex(hot ? WARN : BLUE), 0);
        legend_text(meter_text, hot ? "97%" : "", 236);
        break;
    }
    case BEAT_PROMPT1:
        fill(NEW_CELL, BLUE);
        count("750 clusters");
        dots(flow, 3, 152, 40, 0);
        break;
    case BEAT_RESPONSE1: {
        // Clusters become schemas: the cells turn mint as they move into one TiDB cluster.
        appear(store, 0, ramp(t, 0, 200));
        int moved = ramp(t, 150, 750);
        fill(NEW_CELL, BLUE);
        for (int i = 0; i < NEW_CELL * moved / 1000; ++i)
            lv_obj_set_style_bg_color(cells[i], lv_color_hex(MINT), 0);
        dots(flow, 3, 152, 40, moved < 1000 ? 3 : 0);
        count(moved < 1000 ? "750 clusters" : "750 schemas");
        fade(store_note, ramp(t, 600, 800));
        break;
    }
    case BEAT_PROMPT2:
        appear(store, 0, 1000);
        fill(NEW_CELL, MINT);
        count("750 schemas");
        fade(store_note, 1000);
        dots(flow, 3, 152, 40, 0);
        break;
    case BEAT_RESPONSE2: {
        // One more customer: a single new schema lights up, nothing else to provision.
        bool on = t >= 150;
        bool blink = t < 500 && (lv_tick_get() / 160) % 2;
        lv_obj_set_style_bg_color(cells[NEW_CELL], lv_color_hex(on ? (blink ? WHITE : MINT) : PILL), 0);
        count(on ? "751 schemas" : "750 schemas");
        if (t >= 500) lv_obj_clear_flag(ready, LV_OBJ_FLAG_HIDDEN);
        break;
    }
    default:
        break;
    }
}

const story_t story_tenants = {
    .id = "tenants", .label = "SaaS tenants", .icon = &database_icon,
    .hook_title = "Cluster sprawl?",
    .tap_title = {"Consolidated", "New customer"},
    .done = {"Moved", "Added"},
    .proof_figure = "750+  " LV_SYMBOL_RIGHT "  16", .proof_text = "Atlassian: Postgres to TiDB",
    SPEECH_TENANTS, .build = build, .animate = animate,
};
