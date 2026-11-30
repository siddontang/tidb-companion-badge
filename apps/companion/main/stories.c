#include "story.h"

extern const story_t story_agents, story_mysql, story_tenants, story_files;
/* Picker order (2x2, reading order). */
const story_t *const stories[] = {&story_agents, &story_mysql, &story_tenants, &story_files};
const size_t story_count = sizeof(stories) / sizeof(stories[0]);
