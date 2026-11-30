#pragma once
/* The 288x113 diagram stage between the heading and the caption, plus drawing helpers
 * the per-story visuals (story_*.c) share. */
#include "story.h"

enum { STAGE_W = 288, STAGE_H = 113 };
enum { BLUE = 0x9dd6ff, MINT = 0x85e6c9, TEXT = 0xd5e4f2, PATH = 0x45627d, WARN = 0xffb27a,
       NAVY = 0x101c30, PILL = 0x1d2c44, WHITE = 0xffffff, DIM = 0x7f93b0 };

lv_obj_t *stage_create(lv_obj_t *parent);
/* Builds `scene` of `story` (once per scene) and returns its heading. */
const char *stage_set_scene(const story_t *story, story_scene_t scene);
void stage_animate(const story_t *story, story_beat_t beat, uint32_t t);

/* Helpers for story visuals; all draw on the current stage. */
lv_obj_t *shape(int x, int y, int w, int h, uint32_t color, int radius);
lv_obj_t *picture(const lv_img_dsc_t *asset, int x, int y);
lv_obj_t *legend(const char *text, int center_x, int y, uint32_t color, const lv_font_t *font);
/* Change a legend's text, re-centred on center_x and kept inside the stage. */
void legend_text(lv_obj_t *label, const char *text, int center_x);
void appear(lv_obj_t *obj, int y, int amount);       /* Fade + rise in, amount 0..1000. */
void fade(lv_obj_t *obj, int amount);                /* Any object, amount 0..1000 visible. */
int ramp(uint32_t t, int start, int end);            /* 0..1000 between start and end. */
void dots(lv_obj_t *const *dot, int n, int x0, int span, int active);  /* Moving request dots. */

/* Diagram icons (assets/diagrams.py). */
extern const lv_img_dsc_t app_icon, database_icon, cpu_icon, storage_icon, ledger_icon, chart_icon,
                          agent_icon, db_small_icon, folder_icon, file_icon;
