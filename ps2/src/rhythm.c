#include "rhythm.h"

#include <stddef.h>

void fnf_rhythm_init(FnfRhythmState *state)
{
    uint16_t i;

    if (state == NULL) return;

    state->note_count = 0;
    state->judged_count = 0;
    state->score = 0;
    state->combo = 0;
    state->misses = 0;
    state->goods = 0;
    state->perfects = 0;

    for (i = 0; i < FNF_PS2_MAX_NOTES; ++i) {
        state->notes[i].time_us = 0;
        state->notes[i].lane = 0;
        state->notes[i].judged = 0;
    }
}

int fnf_rhythm_add_note(FnfRhythmState *state, uint64_t time_us, uint8_t lane)
{
    FnfPs2Note *note;

    if (state == NULL || lane >= FNF_PS2_LANES ||
        state->note_count >= FNF_PS2_MAX_NOTES) {
        return 0;
    }

    note = &state->notes[state->note_count++];
    note->time_us = time_us;
    note->lane = lane;
    note->judged = 0;
    return 1;
}

int fnf_rhythm_judge(FnfRhythmState *state, uint8_t lane, uint64_t now_us)
{
    uint16_t i;
    int best_index = -1;
    uint64_t best_delta = FNF_PS2_BAD_WINDOW_US + 1;

    if (state == NULL || lane >= FNF_PS2_LANES) return 0;

    for (i = 0; i < state->note_count; ++i) {
        FnfPs2Note *note = &state->notes[i];
        uint64_t delta;

        if (note->judged || note->lane != lane) continue;
        delta = (now_us >= note->time_us)
            ? now_us - note->time_us
            : note->time_us - now_us;

        if (delta <= FNF_PS2_BAD_WINDOW_US && delta < best_delta) {
            best_delta = delta;
            best_index = (int)i;
        }
    }

    if (best_index < 0) return 0;

    state->notes[best_index].judged = 1;
    ++state->judged_count;
    ++state->combo;

    if (best_delta <= FNF_PS2_PERFECT_WINDOW_US) {
        state->score += 350;
        ++state->perfects;
        return 3;
    }

    if (best_delta <= FNF_PS2_GOOD_WINDOW_US) {
        state->score += 200;
        ++state->goods;
        return 2;
    }

    state->score += 50;
    return 1;
}

void fnf_rhythm_update(FnfRhythmState *state, uint64_t now_us)
{
    uint16_t i;

    if (state == NULL) return;

    for (i = 0; i < state->note_count; ++i) {
        FnfPs2Note *note = &state->notes[i];

        if (!note->judged &&
            now_us > note->time_us + FNF_PS2_BAD_WINDOW_US) {
            note->judged = 1;
            ++state->judged_count;
            ++state->misses;
            state->combo = 0;
        }
    }
}
