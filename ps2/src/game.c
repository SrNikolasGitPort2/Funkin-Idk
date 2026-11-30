/*
 * Four-lane chart gameplay for the player and opponent strumlines.
 * This is still a gameplay prototype; scripted events and character logic
 * are not implemented yet.
 */
#include "game.h"

#include "audio.h"
#include "chart.h"

static FnfChart game_chart;
static FnfRhythmState game_rhythm;
static FnfRhythmState opponent_rhythm;
static int game_ready;

int fnf_game_start(const char *chart_path, const char *audio_path)
{
    uint32_t i;

    game_ready = 0;
    if (!fnf_chart_load_file(chart_path, &game_chart)) return 0;

    fnf_rhythm_init(&game_rhythm);
    fnf_rhythm_init(&opponent_rhythm);

    for (i = 0; i < game_chart.note_count; ++i) {
        const FnfChartNote *note = &game_chart.notes[i];
        uint16_t strumline = (uint16_t)(note->data / FNF_PS2_LANES);
        uint8_t lane = (uint8_t)(note->data % FNF_PS2_LANES);

        if (strumline == 0) {
            if (!fnf_rhythm_add_note_ex(&game_rhythm, note->time_us, lane, note->sustain_us)) {
                return 0;
            }
        } else if (strumline == 1) {
            if (!fnf_rhythm_add_note_ex(&opponent_rhythm, note->time_us, lane, note->sustain_us)) {
                return 0;
            }
        }
        /* Additional strumlines are preserved in the source chart but not
         * currently simulated by this two-side baseline.
         */
    }

    if (game_rhythm.note_count == 0) return 0;
    if (!fnf_audio_play_async(audio_path)) return 0;

    game_ready = 1;
    return 1;
}

void fnf_game_update(uint64_t audio_time_us, uint8_t pressed_lanes, uint8_t held_lanes)
{
    uint8_t lane;

    if (!game_ready) return;

    fnf_rhythm_update(&game_rhythm, audio_time_us, held_lanes);
    fnf_rhythm_autoplay(&opponent_rhythm, audio_time_us);

    for (lane = 0; lane < FNF_PS2_LANES; ++lane) {
        if (pressed_lanes & (1u << lane)) {
            (void)fnf_rhythm_judge(&game_rhythm, lane, audio_time_us);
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
