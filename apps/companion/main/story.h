#pragma once
/* A value story: seven narrated cues over four scenes, with two visitor taps.
 * Text lives in assets/stories.py; speech_<id>.h is generated from it by assets/speech.py. */
#include <stddef.h>
#include <stdint.h>
#include "lvgl.h"

typedef enum { SCENE_HOOK, SCENE_ACT, SCENE_PROOF, SCENE_CLOSE } story_scene_t;
typedef enum {
    BEAT_HOOK, BEAT_PROMPT1, BEAT_RESPONSE1, BEAT_PROMPT2, BEAT_RESPONSE2, BEAT_PROOF, BEAT_CLOSE
} story_beat_t;
enum { STORY_CUES = 7 };

typedef struct {
    story_scene_t scene;
    story_beat_t beat;
    const char *caption;
    uint32_t start, samples;   /* In 16 kHz samples within the story's narration. */
} story_cue_t;

typedef struct {
    const char *id;            /* Matches assets/stories.py. */
    const char *label;         /* Story picker tile, may contain '\n'. */
    const lv_img_dsc_t *icon;  /* Story picker tile. */
    const char *hook_title;    /* Heading for the opening scene. */
    const char *tap_title[2];  /* Heading after each visitor tap. */
    const char *done[2];       /* Hint after each visitor tap. */
    const char *proof_figure, *proof_text;
    const story_cue_t *cues;
    const uint8_t *adpcm, *adpcm_end;  /* IMA ADPCM, 16 kHz mono (see speech.py). */
    uint32_t samples;
    void (*build)(story_scene_t scene);    /* HOOK and ACT scenes; PROOF/CLOSE are shared. */
    void (*animate)(story_beat_t beat, uint32_t t);
} story_t;

extern const story_t *const stories[];
extern const size_t story_count;
