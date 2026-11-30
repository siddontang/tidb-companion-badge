/* Story 2, scale out MySQL: double the traffic, TiDB adds nodes online; unplug one, replicas take over. */
#include "stage.h"
#include "speech_mysql.h"

enum { NODES = 6, UNPLUGGED = 4 };
static lv_obj_t *meter_fill, *meter_text, *db_note, *traffic, *node_note, *cross;
static lv_obj_t *flow[3], *nodes[NODES];

static int node_x(int i) { return 156 + (i % 3) * 44; }
static int node_y(int i) { return 4 + (i / 3) * 46; }

static void build(story_scene_t scene)
{
    if (scene == SCENE_HOOK) {
        // One app, one MySQL server running hot.
        picture(&app_icon, 6, 4);
        shape(100, 50, 82, 3, PATH, 1);
        for (int i = 0; i < 3; ++i) flow[i] = shape(100, 46, 10, 10, BLUE, 5);
        picture(&storage_icon, 214, 4);
        db_note = legend("MySQL", 236, 50, TEXT, &lv_font_montserrat_14);
        shape(190, 84, 92, 12, PILL, 6);
        meter_fill = shape(190, 84, 28, 12, BLUE, 6);
        meter_text = legend("Load", 141, 79, TEXT, &lv_font_montserrat_18);
        return;
    }
    // Left: the unchanged app and its traffic. Right: TiDB nodes, three more slots to fill.
    picture(&app_icon, 17, 2);
    legend("Your MySQL app", 56, 72, TEXT, &lv_font_montserrat_14);
    shape(6, 96, 100, 10, PILL, 5);
    traffic = shape(6, 96, 40, 10, BLUE, 5);
    shape(112, 40, 40, 3, PATH, 1);
    for (int i = 0; i < 3; ++i) flow[i] = shape(112, 36, 10, 10, BLUE, 5);
    for (int i = 0; i < NODES; ++i) {
        nodes[i] = picture(&cpu_icon, node_x(i), node_y(i));
        if (i >= 3) appear(nodes[i], node_y(i), 0);
    }
    cross = legend(LV_SYMBOL_CLOSE, node_x(UNPLUGGED) + 21, node_y(UNPLUGGED) + 10, WARN, &lv_font_montserrat_18);
    lv_obj_add_flag(cross, LV_OBJ_FLAG_HIDDEN);
    node_note = legend("3 TiDB nodes", 222, 96, TEXT, &lv_font_montserrat_14);
}

static void note(const char *text, uint32_t color)
{
    legend_text(node_note, text, 222);
    lv_obj_set_style_text_color(node_note, lv_color_hex(color), 0);
}

static void animate(story_beat_t beat, uint32_t t)
{
    switch (beat) {
    case BEAT_HOOK: {
        dots(flow, 3, 100, 76, 3);
        int load = ramp(t, 100, 650);
        lv_obj_set_width(meter_fill, 28 + 61 * load / 1000);
        bool hot = load > 700;
        lv_obj_set_style_bg_color(meter_fill, lv_color_hex(hot ? WARN : BLUE), 0);
        legend_text(meter_text, hot ? "97%" : "Load", 141);
        lv_obj_set_style_text_color(meter_text, lv_color_hex(hot ? WARN : TEXT), 0);
        // "Sharding again?": the familiar, painful answer.
        bool shard = t >= 780;
        legend_text(db_note, shard ? "Shard?" : "MySQL", 236);
        lv_obj_set_style_text_color(db_note, lv_color_hex(shard ? WARN : TEXT), 0);
        break;
    }
    case BEAT_PROMPT1:
        dots(flow, 3, 112, 40, 1);
        break;
    case BEAT_RESPONSE1: {
        // Traffic doubles; three nodes join while requests keep flowing.
        int more = ramp(t, 0, 300);
        lv_obj_set_width(traffic, 40 + 40 * more / 1000);
        dots(flow, 3, 112, 40, more ? 3 : 1);
        for (int i = 3; i < NODES; ++i) appear(nodes[i], node_y(i), ramp(t, 200 + (i - 3) * 150, 320 + (i - 3) * 150));
        if (t >= 700) note("6 nodes, online", MINT);
        break;
    }
    case BEAT_PROMPT2:
        lv_obj_set_width(traffic, 80);
        dots(flow, 3, 112, 40, 3);
        for (int i = 0; i < NODES; ++i) appear(nodes[i], node_y(i), 1000);
        note("6 nodes, online", MINT);
        break;
    case BEAT_RESPONSE2: {
        // One node goes dark; the others take its replicas and the app never stops.
        dots(flow, 3, 112, 40, 3);
        int gone = ramp(t, 0, 200);
        lv_obj_set_style_img_opa(nodes[UNPLUGGED], (lv_opa_t)(255 - 190 * gone / 1000), 0);
        if (gone) lv_obj_clear_flag(cross, LV_OBJ_FLAG_HIDDEN);
        bool pulse = t > 250 && t < 650 && (lv_tick_get() / 180) % 2;
        for (int i = 0; i < NODES; ++i)
            if (i != UNPLUGGED) lv_obj_set_style_img_opa(nodes[i], pulse ? LV_OPA_70 : LV_OPA_COVER, 0);
        if (t < 250) note("Node lost", WARN);
        else if (t < 650) note("Rebalancing...", TEXT);
        else note(LV_SYMBOL_OK " App still online", MINT);
        break;
    }
    default:
        break;
    }
}

const story_t story_mysql = {
    .id = "mysql", .label = "Scale MySQL", .icon = &storage_icon,
    .hook_title = "MySQL maxed out?",
    .tap_title = {"Scale out", "Self-healing"},
    .done = {"Doubled", "Unplugged"},
    .proof_figure = "234 databases", .proof_text = "moved off Aurora by Plaid",
    SPEECH_MYSQL, .build = build, .animate = animate,
};
