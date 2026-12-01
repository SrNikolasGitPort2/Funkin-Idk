#ifndef FNF_PS2_VIDEO_H
#define FNF_PS2_VIDEO_H

#include <stdint.h>
#include "rhythm.h"
#include "character.h"
#include "stage.h"
#include "menu.h"

int fnf_video_init(void);
void fnf_video_draw_boot_screen(uint8_t active_lane_mask);
void fnf_video_draw_startup_status(const char *status);
void fnf_video_draw_menu(const FnfMenuState *menu);
void fnf_video_draw_pause(void);
GSGLOBAL *fnf_video_get_global(void);
void fnf_video_draw_game(const FnfRhythmState *player, const FnfRhythmState *opponent, const FnfCharacter *player_character, const FnfCharacter *opponent_character, const FnfCharacter *girlfriend_character, const FnfStage *stage, uint8_t camera_focus, float camera_zoom, float camera_offset_x, float camera_offset_y, uint64_t now_us, uint8_t active_lane_mask);

#endif
