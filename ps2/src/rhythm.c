#include "rhythm.h"

#include <stddef.h>

static void fnf_rhythm_change_health(FnfRhythmState *state, int change)
{
    int health = (int)state->health + change;
    if (health < 0) health = 0;
    if (health > 1000) health = 1000;
    state->health = (uint16_t)health;
}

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
    state->holds_completed = 0;
    state->hurt_hits = 0;
    state->hurt_dodges = 0;
    state->health = 500;

    for (i = 0; i < FNF_PS2_MAX_NOTES; ++i) {
        state->notes[i].time_us = 0;
        state->notes[i].sustain_end_us = 0;
        state->notes[i].sustain_us = 0;
        state->notes[i].lane = 0;
        state->notes[i].kind = FNF_PS2_NOTE_NORMAL;
        state->notes[i].judged = 0;
        state->notes[i].animation_played = 0;
        state->notes[i].holding = 0;
    }
}

int fnf_rhythm_add_note_kind(FnfRhythmState *state, uint64_t time_us, uint8_t lane, uint32_t sustain_us, uint8_t kind)
{
    FnfPs2Note *note;

    if (state == NULL || lane >= FNF_PS2_LANES || kind > FNF_PS2_NOTE_ALT_ANIMATION ||
        state->note_count >= FNF_PS2_MAX_NOTES) {
        return 0;
    }

    note = &state->notes[state->note_count++];
    note->time_us = time_us;
    note->sustain_us = sustain_us;
    note->sustain_end_us = time_us + (uint64_t)sustain_us;
    note->lane = lane;
    note->kind = kind;
    note->judged = 0;
    note->animation_played = 0;
    note->holding = 0;
    return 1;
}

int fnf_rhythm_add_note_ex(FnfRhythmState *state, uint64_t time_us, uint8_t lane, uint32_t sustain_us)
{
    return fnf_rhythm_add_note_kind(state, time_us, lane, sustain_us, FNF_PS2_NOTE_NORMAL);
}

int fnf_rhythm_add_note(FnfRhythmState *state, uint64_t time_us, uint8_t lane)
{
    return fnf_rhythm_add_note_ex(state, time_us, lane, 0);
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

        if (note->judged || note->holding || note->lane != lane) continue;
        delta = (now_us >= note->time_us)
            ? now_us - note->time_us
            : note->time_us - now_us;

        if (delta <= FNF_PS2_BAD_WINDOW_US && delta < best_delta) {
            best_delta = delta;
            best_index = (int)i;
        }
    }

    if (best_index < 0) return 0;

    if (state->notes[best_index].kind == FNF_PS2_NOTE_HURT) {
        state->notes[best_index].judged = 1;
        ++state->judged_count;
        ++state->misses;
        ++state->hurt_hits;
        state->combo = 0;
        fnf_rhythm_change_health(state, -150);
        return 5;
    }

    if (state->notes[best_index].sustain_us > 0) {
        state->notes[best_index].holding = 1;
        return 4; /* Hold started; judgement completes when the tail is reached. */
    }

    state->notes[best_index].judged = 1;
    ++state->judged_count;
    ++state->combo;

    if (best_delta <= FNF_PS2_PERFECT_WINDOW_US) {
        state->score += 350;
        fnf_rhythm_change_health(state, 10);
        ++state->perfects;
        return 3;
    }

    if (best_delta <= FNF_PS2_GOOD_WINDOW_US) {
        state->score += 200;
        fnf_rhythm_change_health(state, 6);
        ++state->goods;
        return 2;
    }

    state->score += 50;
    fnf_rhythm_change_health(state, 2);
    return 1;
}

void fnf_rhythm_update(FnfRhythmState *state, uint64_t now_us, uint8_t held_lanes)
{
    uint16_t i;

    if (state == NULL) return;

    for (i = 0; i < state->note_count; ++i) {
        FnfPs2Note *note = &state->notes[i];

        if (note->judged) continue;

        if (note->holding) {
            if (now_us >= note->sustain_end_us) {
                note->judged = 1;
                note->holding = 0;
                ++state->judged_count;
                ++state->combo;
                ++state->holds_completed;
                ++state->perfects;
                state->score += 300;
                fnf_rhythm_change_health(state, 8);
            } else if ((held_lanes & (1u << note->lane)) == 0) {
                note->judged = 1;
                note->holding = 0;
                ++state->judged_count;
                ++state->misses;
                fnf_rhythm_change_health(state, -100);
                state->combo = 0;
            }
            continue;
        }

        if (now_us > note->time_us + FNF_PS2_BAD_WINDOW_US) {
            note->judged = 1;
            ++state->judged_count;
            if (note->kind == FNF_PS2_NOTE_HURT) {
                ++state->hurt_dodges;
                state->score += 100;
                fnf_rhythm_change_health(state, 10);
            } else {
                ++state->misses;
                fnf_rhythm_change_health(state, -100);
                state->combo = 0;
            }
        }
    }
}

void fnf_rhythm_autoplay(FnfRhythmState *state, uint64_t now_us)
{
    uint16_t i;

    if (state == NULL) return;

    for (i = 0; i < state->note_count; ++i) {
        FnfPs2Note *note = &state->notes[i];
        uint64_t finish_time;

        if (note->judged) continue;
        finish_time = note->sustain_us > 0
            ? note->sustain_end_us
            : note->time_us + FNF_PS2_PERFECT_WINDOW_US;

        if (now_us >= finish_time) {
            note->judged = 1;
            ++state->judged_count;
            if (note->kind == FNF_PS2_NOTE_HURT) {
                ++state->hurt_dodges;
                state->score += 100;
                fnf_rhythm_change_health(state, 10);
            }
        }
    }
}
