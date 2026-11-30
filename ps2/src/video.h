#ifndef FNF_PS2_VIDEO_H
#define FNF_PS2_VIDEO_H

#include <stdint.h>
#include "rhythm.h"

int fnf_video_init(void);
void fnf_video_draw_boot_screen(uint8_t active_lane_mask);
void fnf_video_draw_game(const FnfRhythmState *player, const FnfRhythmState *opponent, uint64_t now_us, uint8_t active_lane_mask);

#endif
