/* Story 1, AI agents: a thousand agents, one database each; scale out, then scale to zero. */
#include <stdio.h>
#include "stage.h"
#include "speech_agents.h"

enum { HOOK_AGENTS = 4, NODES = 4, COLS = 12, ROWS = 5, CELLS = COLS * ROWS,
       START_AGENTS = 12, BURST_AGENTS = 1000 };
static lv_obj_t *meter_fill, *meter_text, *counter, *node_note;
static lv_obj_t *agents[HOOK_AGENTS], *flow[3], *nodes[NODES], *cells[CELLS];

static int node_y(int i) { return 4 + (i / 2) * 50; }

static void build(story_scene_t scene)
{
    if (scene == SCENE_HOOK) {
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
        return;
    }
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
}

static void show_count(int agents_now, const char *suffix)
{
    char text[40];
    if (agents_now >= 1000) snprintf(text, sizeof(text), "%d,%03d %s", agents_now / 1000, agents_now % 1000, *suffix ? suffix : "agents");
    else snprintf(text, sizeof(text), "%d agents%s", agents_now, suffix);
    legend_text(counter, text, 72);
}

static void fill_cells(int lit, uint32_t color)
{
    for (int i = 0; i < CELLS; ++i)
        lv_obj_set_style_bg_color(cells[i], lv_color_hex(i < lit ? color : PILL), 0);
}

static void animate(story_beat_t beat, uint32_t t)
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
        dots(flow, 3, 100, 76, shown);  /* 27 px apart, as in 2.x */
        int load = ramp(t, 150, 760);
        lv_obj_set_width(meter_fill, 28 + 61 * load / 1000);
        bool hot = load > 700;
        lv_obj_set_style_bg_color(meter_fill, lv_color_hex(hot ? WARN : BLUE), 0);
        legend_text(meter_text, hot ? "97%" : "Load", 141);
        lv_obj_set_style_text_color(meter_text, lv_color_hex(hot ? WARN : TEXT), 0);
        break;
    }
    case BEAT_RESPONSE1: {
        int grow = ramp(t, 0, 550);
        show_count(START_AGENTS + (BURST_AGENTS - START_AGENTS) * grow / 1000, "");
        fill_cells(START_AGENTS + (CELLS - START_AGENTS) * grow / 1000, MINT);
        appear(nodes[2], node_y(2), ramp(t, 180, 330));
        appear(nodes[3], node_y(3), ramp(t, 360, 510));
        break;
    }
    case BEAT_PROMPT2:
        show_count(BURST_AGENTS, "");
        fill_cells(CELLS, MINT);
        for (int i = 0; i < NODES; ++i) appear(nodes[i], node_y(i), 1000);
        break;
    case BEAT_RESPONSE2: {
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
        legend_text(node_note, zero ? "0 nodes" : "TiDB nodes", 230);
        lv_obj_set_style_text_color(node_note, lv_color_hex(zero ? MINT : TEXT), 0);
        break;
    }
    default:
        break;
    }
}

const story_t story_agents = {
    .id = "agents", .label = "AI agents", .icon = &agent_icon,
    .hook_title = "Agents multiplying?",
    .tap_title = {"Scale out", "Scale to zero"},
    .done = {"Launched", "Resting"},
    .proof_figure = "1,000,000+", .proof_text = "database instances at Manus",
    SPEECH_AGENTS, .build = build, .animate = animate,
};
