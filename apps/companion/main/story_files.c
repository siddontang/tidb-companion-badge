/* Story 4, agent workspace (TiDB Cloud Filesystem): the agent's files and git history outlive
 * its sandbox; a fresh sandbox resumes from them. */
#include "stage.h"
#include "speech_files.h"

enum { FILES = 3 };
static lv_obj_t *box, *agent, *files[FILES], *lost, *saved, *resumed;
static lv_obj_t *flow[3];

static lv_obj_t *sandbox(int x, int y, int w, int h)
{
    lv_obj_t *frame = shape(x, y, w, h, NAVY, 8);
    lv_obj_set_style_bg_opa(frame, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(frame, lv_color_hex(DIM), 0);
    lv_obj_set_style_border_width(frame, 2, 0);
    return frame;
}

static int file_x(int i) { return 58 + i * 16; }

static void set_sandbox(int amount)
{
    fade(box, amount);
    lv_obj_set_style_img_opa(agent, (lv_opa_t)(255 * amount / 1000), 0);
}

static void build(story_scene_t scene)
{
    if (scene == SCENE_HOOK) {
        // A sandbox with an agent at work... then it is gone, files and all.
        box = sandbox(24, 4, 130, 84);
        legend("Sandbox", 89, 92, DIM, &lv_font_montserrat_14);
        agent = picture(&agent_icon, 32, 24);
        for (int i = 0; i < FILES; ++i) files[i] = picture(&file_icon, 82 + i * 20, 30);
        lost = legend("?", 230, 22, WARN, &lv_font_montserrat_24);
        lv_obj_add_flag(lost, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    box = sandbox(6, 4, 104, 84);
    legend("Sandbox", 58, 92, DIM, &lv_font_montserrat_14);
    agent = picture(&agent_icon, 14, 24);
    for (int i = 0; i < FILES; ++i) {
        files[i] = picture(&file_icon, file_x(i), 30);
        appear(files[i], 30, 0);
    }
    resumed = legend(LV_SYMBOL_OK " Resumed", 58, 66, MINT, &lv_font_montserrat_14);
    lv_obj_add_flag(resumed, LV_OBJ_FLAG_HIDDEN);
    shape(118, 40, 62, 3, PATH, 1);
    for (int i = 0; i < 3; ++i) flow[i] = shape(118, 36, 10, 10, BLUE, 5);
    picture(&folder_icon, 200, 2);
    legend("TiDB Cloud\nFilesystem", 222, 44, TEXT, &lv_font_montserrat_14);
    saved = legend("Files + git", 149, 14, MINT, &lv_font_montserrat_14);
    fade(saved, 0);
    legend("Public Preview", 222, 84, DIM, &lv_font_montserrat_14);
}

/* Dots run right (save) or back left (restore). */
static void stream(bool back, int active)
{
    dots(flow, 3, 118, 62, active);
    if (back) for (int i = 0; i < 3; ++i) lv_obj_set_x(flow[i], 118 + 62 - 10 - (lv_obj_get_x(flow[i]) - 118));
}

static void animate(story_beat_t beat, uint32_t t)
{
    switch (beat) {
    case BEAT_HOOK: {
        for (int i = 0; i < FILES; ++i) appear(files[i], 30, ramp(t, 100 + i * 120, 220 + i * 120));
        int vanish = ramp(t, 600, 800);
        set_sandbox(1000 - vanish);
        for (int i = 0; i < FILES; ++i) if (vanish) lv_obj_set_style_img_opa(files[i], (lv_opa_t)(255 * (1000 - vanish) / 1000), 0);
        if (vanish >= 1000) lv_obj_clear_flag(lost, LV_OBJ_FLAG_HIDDEN);
        break;
    }
    case BEAT_PROMPT1:
        stream(false, 0);
        break;
    case BEAT_RESPONSE1: {
        // The agent writes files; each one is kept outside the sandbox.
        for (int i = 0; i < FILES; ++i) appear(files[i], 30, ramp(t, i * 150, 120 + i * 150));
        stream(false, t < 750 ? 3 : 0);
        fade(saved, ramp(t, 450, 650));
        break;
    }
    case BEAT_PROMPT2:
        for (int i = 0; i < FILES; ++i) appear(files[i], 30, 1000);
        fade(saved, 1000);
        stream(false, 0);
        break;
    case BEAT_RESPONSE2: {
        // Kill: the sandbox and its local copy go. A new sandbox pulls the workspace back.
        int kill = ramp(t, 0, 200), revive = ramp(t, 380, 560);
        set_sandbox(kill < 1000 ? 1000 - kill : revive);
        for (int i = 0; i < FILES; ++i)
            appear(files[i], 30, kill < 1000 ? 1000 - kill : ramp(t, 560 + i * 90, 640 + i * 90));
        stream(true, t >= 400 && t < 850 ? 3 : 0);
        if (t >= 850) lv_obj_clear_flag(resumed, LV_OBJ_FLAG_HIDDEN);
        break;
    }
    default:
        break;
    }
}

const story_t story_files = {
    .id = "files", .label = "Agent files", .icon = &folder_icon,
    .hook_title = "Sandboxes vanish?",
    .tap_title = {"Saved outside", "Resumed"},
    .done = {"Coding", "Sandbox killed"},
    .proof_figure = "1,000,000+", .proof_text = "agent filesystems at Kimi",
    SPEECH_FILES, .build = build, .animate = animate,
};
