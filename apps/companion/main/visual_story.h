#pragma once
#include <stdint.h>
#include "lvgl.h"

typedef enum { SCENE_HOOK, SCENE_SCALE, SCENE_PROOF, SCENE_CLOSE } story_scene_t;
typedef enum {
    BEAT_HOOK, BEAT_LAUNCH_PROMPT, BEAT_BURST, BEAT_REST_PROMPT, BEAT_REST, BEAT_PROOF, BEAT_CLOSE
} story_beat_t;

lv_obj_t *story_create(lv_obj_t *parent);
const char *story_set_scene(story_scene_t scene);
void story_animate(story_beat_t beat, uint32_t progress);
/* The visitor answered the prompt `beat`. Returns the scene's new heading. */
const char *story_tap(story_beat_t beat);
