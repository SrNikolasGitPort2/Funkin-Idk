#ifndef FNF_PS2_GAME_H
#define FNF_PS2_GAME_H

#include <stdint.h>

#include "character.h"
#include "rhythm.h"

int fnf_game_start(const char *chart_path, const char *audio_path);
void fnf_game_update(
    uint64_t audio_time_us,
    uint8_t pressed_lanes,
    uint8_t held_lanes,
    FnfCharacter *player_character,
    FnfCharacter *opponent_character,
    FnfCharacter *girlfriend_character
);
const FnfRhythmState *fnf_game_rhythm_state(void);
const FnfRhythmState *fnf_game_opponent_state(void);
uint8_t fnf_game_camera_focus(void);
float fnf_game_camera_zoom(uint64_t now_us);
void fnf_game_camera_offset(float *x, float *y);
int fnf_game_is_ready(void);
int fnf_game_is_complete(void);

#endif
