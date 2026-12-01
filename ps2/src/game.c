/*
 * Four-lane chart gameplay for player/opponent strumlines and common FNF events.
 */
#include "game.h"

#include "audio.h"
#include "chart.h"

#include <stdio.h>
#include <string.h>

static FnfChart game_chart;
static FnfRhythmState game_rhythm;
static FnfRhythmState opponent_rhythm;
static uint32_t next_event_index;
static uint8_t camera_focus;
static float camera_offset_x;
static float camera_offset_y;
static float zoom_start;
static float zoom_target;
static uint64_t zoom_start_us;
static uint64_t zoom_end_us;
static uint64_t last_dance_beat;
static int game_ready;

static const char *fnf_game_lane_names[FNF_PS2_LANES] = {
    "LEFT", "DOWN", "UP", "RIGHT"
};

static void fnf_game_play_sing(FnfCharacter *character, uint8_t lane, uint8_t alternate, uint64_t now_us)
{
    char animation[32];
    if (character == 0 || lane >= FNF_PS2_LANES) return;

    if (alternate) {
        snprintf(animation, sizeof(animation), "sing%s-alt", fnf_game_lane_names[lane]);
        if (fnf_character_play(character, animation, now_us)) return;
    }

    snprintf(animation, sizeof(animation), "sing%s", fnf_game_lane_names[lane]);
    (void)fnf_character_play(character, animation, now_us);
}

static uint8_t fnf_game_candidate_kind(
    const FnfRhythmState *state,
    uint8_t lane,
    uint64_t now_us
)
{
    uint16_t i;
    int best_index = -1;
    uint64_t best_delta = FNF_PS2_BAD_WINDOW_US + 1;

    if (state == 0 || lane >= FNF_PS2_LANES) return FNF_PS2_NOTE_NORMAL;
    for (i = 0; i < state->note_count; ++i) {
        const FnfPs2Note *note = &state->notes[i];
        uint64_t delta;
        if (note->judged || note->holding || note->lane != lane) continue;
        delta = now_us >= note->time_us ? now_us - note->time_us : note->time_us - now_us;
        if (delta <= FNF_PS2_BAD_WINDOW_US && delta < best_delta) {
            best_delta = delta;
            best_index = (int)i;
        }
    }
    return best_index >= 0 ? state->notes[best_index].kind : FNF_PS2_NOTE_NORMAL;
}

static void fnf_game_update_opponent_animations(
    FnfRhythmState *state,
    FnfCharacter *character,
    FnfCharacter *girlfriend_character,
    uint64_t now_us
)
{
    uint16_t i;
    if (state == 0) return;

    for (i = 0; i < state->note_count; ++i) {
        FnfPs2Note *note = &state->notes[i];
        if (note->judged || note->animation_played || note->time_us > now_us) continue;
        note->animation_played = 1;
        if (note->kind == FNF_PS2_NOTE_GF_SING) {
            fnf_game_play_sing(girlfriend_character, note->lane, 0, now_us);
        } else if (note->kind != FNF_PS2_NOTE_HURT && note->kind != FNF_PS2_NOTE_NO_ANIMATION) {
            fnf_game_play_sing(
                character,
                note->lane,
                note->kind == FNF_PS2_NOTE_ALT_ANIMATION,
                now_us
            );
        }
    }
}

static float fnf_game_bpm_at(uint64_t time_us)
{
    float bpm = 100.0f;
    uint32_t i;

    for (i = 0; i < game_chart.tempo_count; ++i) {
        if (game_chart.tempos[i].time_us > time_us) break;
        bpm = game_chart.tempos[i].bpm;
    }
    return bpm;
}

float fnf_game_camera_zoom(uint64_t now_us)
{
    float amount;

    if (zoom_end_us <= zoom_start_us || now_us >= zoom_end_us) return zoom_target;
    if (now_us <= zoom_start_us) return zoom_start;

    amount = (float)(now_us - zoom_start_us) / (float)(zoom_end_us - zoom_start_us);
    if (amount < 0.0f) amount = 0.0f;
    if (amount > 1.0f) amount = 1.0f;
    return zoom_start + (zoom_target - zoom_start) * amount;
}

uint8_t fnf_game_camera_focus(void)
{
    return camera_focus;
}

void fnf_game_camera_offset(float *x, float *y)
{
    if (x != 0) *x = camera_offset_x;
    if (y != 0) *y = camera_offset_y;
}

static void fnf_game_update_idle_dance(FnfCharacter *character, uint64_t beat_index, uint64_t now_us)
{
    const char *current_name;

    if (character == 0 || !character->loaded ||
        character->current_animation >= character->animation_count) return;

    current_name = character->animations[character->current_animation].name;
    if (strcmp(current_name, "idle") != 0 &&
        strcmp(current_name, "danceLeft") != 0 &&
        strcmp(current_name, "danceRight") != 0) return;

    /* Modern FNF characters alternate their idle dance every two beats. */
    if (((beat_index / 2u) & 1u) == 0u) {
        (void)fnf_character_play(character, "danceLeft", now_us);
    } else {
        (void)fnf_character_play(character, "danceRight", now_us);
    }
}

static void fnf_game_process_events(
    uint64_t now_us,
    FnfCharacter *player_character,
    FnfCharacter *opponent_character,
    FnfCharacter *girlfriend_character
)
{
    while (next_event_index < game_chart.event_count &&
           game_chart.events[next_event_index].time_us <= now_us) {
        const FnfChartEvent *event = &game_chart.events[next_event_index++];

        switch (event->type) {
            case 1: /* FocusCamera */
                if (event->target <= 2) camera_focus = event->target;
                camera_offset_x = event->value1;
                camera_offset_y = event->value2;
                break;

            case 2: { /* ZoomCamera, duration measured in beats. */
                float current_zoom = fnf_game_camera_zoom(now_us);
                float duration_beats = event->value2;
                float bpm = fnf_game_bpm_at(now_us);
                uint64_t duration_us = 0;

                if (duration_beats > 0.0f && bpm > 0.0f) {
                    duration_us = (uint64_t)(duration_beats * 60000000.0f / bpm);
                }

                zoom_start = current_zoom;
                zoom_target = event->value1 > 0.0f ? event->value1 : current_zoom;
                zoom_start_us = now_us;
                zoom_end_us = now_us + duration_us;
                if (duration_us == 0) zoom_start = zoom_target;
                break;
            }

            case 3: /* PlayAnimation */
                if (event->target == 0 && opponent_character != 0) {
                    (void)fnf_character_play(opponent_character, event->name, now_us);
                } else if (event->target == 1 && player_character != 0) {
                    (void)fnf_character_play(player_character, event->name, now_us);
                } else if (event->target == 2 && girlfriend_character != 0) {
                    (void)fnf_character_play(girlfriend_character, event->name, now_us);
                }
                break;

            case 4: /* Hey! */
                if (event->target == 0 && opponent_character != 0) {
                    (void)fnf_character_play(opponent_character, "hey", now_us);
                } else if (event->target == 1 && player_character != 0) {
                    (void)fnf_character_play(player_character, "hey", now_us);
                } else if (event->target == 2 && girlfriend_character != 0) {
                    (void)fnf_character_play(girlfriend_character, "hey", now_us);
                }
                break;

            case 5: /* Camera Follow Pos: update follow offsets without changing focus. */
                camera_offset_x = event->value1;
                camera_offset_y = event->value2;
                break;

            default:
                /* Unknown events remain in the chart but are safely ignored. */
                break;
        }
    }
}

int fnf_game_start(const char *chart_path, const char *audio_path)
{
    uint32_t i;

    game_ready = 0;
    if (!fnf_chart_load_file(chart_path, &game_chart)) return 0;

    fnf_rhythm_init(&game_rhythm);
    fnf_rhythm_init(&opponent_rhythm);
    next_event_index = 0;
    last_dance_beat = UINT64_MAX;
    camera_focus = 0;
    camera_offset_x = 0.0f;
    camera_offset_y = 0.0f;
    zoom_start = 1.0f;
    zoom_target = 1.0f;
    zoom_start_us = 0;
    zoom_end_us = 0;

    for (i = 0; i < game_chart.note_count; ++i) {
        const FnfChartNote *note = &game_chart.notes[i];
        uint16_t strumline = (uint16_t)(note->data / FNF_PS2_LANES);
        uint8_t lane = (uint8_t)(note->data % FNF_PS2_LANES);
        uint8_t note_kind = FNF_PS2_NOTE_NORMAL;

        if (note->kind_id > 0 && note->kind_id <= game_chart.kind_count) {
            const char *kind_name = game_chart.kinds[note->kind_id - 1];
            if (strcmp(kind_name, "Hurt Note") == 0) {
                note_kind = FNF_PS2_NOTE_HURT;
            } else if (strcmp(kind_name, "Alt Animation") == 0) {
                note_kind = FNF_PS2_NOTE_ALT_ANIMATION;
            } else if (strcmp(kind_name, "No Animation") == 0) {
                note_kind = FNF_PS2_NOTE_NO_ANIMATION;
            } else if (strcmp(kind_name, "GF Sing") == 0) {
                note_kind = FNF_PS2_NOTE_GF_SING;
            }
        }

        if (strumline == 0) {
            if (!fnf_rhythm_add_note_kind(&game_rhythm, note->time_us, lane, note->sustain_us, note_kind)) {
                return 0;
            }
        } else if (strumline == 1) {
            if (!fnf_rhythm_add_note_kind(&opponent_rhythm, note->time_us, lane, note->sustain_us, note_kind)) {
                return 0;
            }
        }
    }

    if (game_rhythm.note_count == 0) return 0;
    if (!fnf_audio_play_async(audio_path)) return 0;

    game_ready = 1;
    return 1;
}

void fnf_game_update(
    uint64_t audio_time_us,
    uint8_t pressed_lanes,
    uint8_t held_lanes,
    FnfCharacter *player_character,
    FnfCharacter *opponent_character,
    FnfCharacter *girlfriend_character
)
{
    uint8_t lane;

    if (!game_ready) return;

    fnf_game_process_events(audio_time_us, player_character, opponent_character, girlfriend_character);
    fnf_rhythm_update(&game_rhythm, audio_time_us, held_lanes);
    fnf_game_update_opponent_animations(&opponent_rhythm, opponent_character, girlfriend_character, audio_time_us);
    fnf_rhythm_autoplay(&opponent_rhythm, audio_time_us);

    {
        float bpm = fnf_game_bpm_at(audio_time_us);
        uint64_t beat_index = bpm > 0.0f
            ? (uint64_t)(((double)audio_time_us * (double)bpm) / 60000000.0)
            : 0;
        if ((beat_index & 1u) == 0u && beat_index != last_dance_beat) {
            last_dance_beat = beat_index;
            fnf_game_update_idle_dance(player_character, beat_index, audio_time_us);
            fnf_game_update_idle_dance(opponent_character, beat_index, audio_time_us);
            fnf_game_update_idle_dance(girlfriend_character, beat_index, audio_time_us);
        }
    }

    for (lane = 0; lane < FNF_PS2_LANES; ++lane) {
        if (pressed_lanes & (1u << lane)) {
            uint8_t note_kind = fnf_game_candidate_kind(&game_rhythm, lane, audio_time_us);
            int judgement = fnf_rhythm_judge(&game_rhythm, lane, audio_time_us);
            if (judgement > 0 && judgement != 5 && note_kind == FNF_PS2_NOTE_GF_SING) {
                fnf_game_play_sing(girlfriend_character, lane, 0, audio_time_us);
            } else if (judgement > 0 && judgement != 5 && note_kind != FNF_PS2_NOTE_NO_ANIMATION) {
                fnf_game_play_sing(
                    player_character,
                    lane,
                    note_kind == FNF_PS2_NOTE_ALT_ANIMATION,
                    audio_time_us
                );
            } else if (judgement == 5 && player_character != 0) {
                (void)fnf_character_play(player_character, "hurt", audio_time_us);
            }
        }
    }
}

const FnfRhythmState *fnf_game_rhythm_state(void)
{
    return game_ready ? &game_rhythm : 0;
}

const FnfRhythmState *fnf_game_opponent_state(void)
{
    return game_ready ? &opponent_rhythm : 0;
}

int fnf_game_is_ready(void)
{
    return game_ready;
}

int fnf_game_is_complete(void)
{
    return game_ready && game_rhythm.judged_count >= game_rhythm.note_count;
}
