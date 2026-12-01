#ifndef FNF_PS2_RHYTHM_H
#define FNF_PS2_RHYTHM_H

#include <stdint.h>

#define FNF_PS2_MAX_NOTES 8192
#define FNF_PS2_LANES 4

#define FNF_PS2_NOTE_NORMAL 0
#define FNF_PS2_NOTE_HURT 1
#define FNF_PS2_NOTE_ALT_ANIMATION 2
#define FNF_PS2_NOTE_NO_ANIMATION 3
#define FNF_PS2_NOTE_GF_SING 4

#define FNF_PS2_PERFECT_WINDOW_US 45000
#define FNF_PS2_GOOD_WINDOW_US 90000
#define FNF_PS2_BAD_WINDOW_US 135000

typedef struct {
    uint64_t time_us;
    uint64_t sustain_end_us;
    uint32_t sustain_us;
    uint8_t lane;
    uint8_t kind;
    uint8_t judged;
    uint8_t animation_played;
    uint8_t holding;
} FnfPs2Note;

typedef struct {
    FnfPs2Note notes[FNF_PS2_MAX_NOTES];
    uint16_t note_count;
    uint16_t judged_count;
    uint32_t score;
    uint32_t combo;
    uint32_t misses;
    uint32_t goods;
    uint32_t perfects;
    uint32_t holds_completed;
    uint32_t hurt_hits;
    uint32_t hurt_dodges;
    uint16_t health;
} FnfRhythmState;

void fnf_rhythm_init(FnfRhythmState *state);
int fnf_rhythm_add_note(FnfRhythmState *state, uint64_t time_us, uint8_t lane);
int fnf_rhythm_add_note_ex(FnfRhythmState *state, uint64_t time_us, uint8_t lane, uint32_t sustain_us);
int fnf_rhythm_add_note_kind(FnfRhythmState *state, uint64_t time_us, uint8_t lane, uint32_t sustain_us, uint8_t kind);
int fnf_rhythm_judge(FnfRhythmState *state, uint8_t lane, uint64_t now_us);
void fnf_rhythm_update(FnfRhythmState *state, uint64_t now_us, uint8_t held_lanes);
void fnf_rhythm_autoplay(FnfRhythmState *state, uint64_t now_us);

#endif
