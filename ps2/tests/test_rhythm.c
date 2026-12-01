#include "../src/rhythm.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    FnfRhythmState state;

    fnf_rhythm_init(&state);
    assert(state.note_count == 0);
    assert(state.health == 500);
    assert(fnf_rhythm_add_note(&state, 1000000, 0));
    assert(fnf_rhythm_add_note(&state, 2000000, 1));
    assert(!fnf_rhythm_add_note(&state, 3000000, 4));

    /* Judgement uses the audio/game clock, not rendered frame count. */
    assert(fnf_rhythm_judge(&state, 0, 1020000) == 3);
    assert(state.score == 350);
    assert(state.combo == 1);
    assert(state.perfects == 1);
    assert(state.health == 510);

    /* A second press cannot score the same note twice. */
    assert(fnf_rhythm_judge(&state, 0, 1020000) == 0);

    /* A note outside the good window but inside the bad window is a hit. */
    assert(fnf_rhythm_judge(&state, 1, 2110000) == 1);
    assert(state.score == 400);
    assert(state.health == 512);

    assert(fnf_rhythm_add_note(&state, 3000000, 2));
    fnf_rhythm_update(&state, 3135001, 0);
    assert(state.misses == 1);
    assert(state.combo == 0);
    assert(state.health == 412);

    /* Hold note completes only when the player keeps the lane held to its tail. */
    assert(fnf_rhythm_add_note_ex(&state, 4000000, 2, 500000));
    assert(fnf_rhythm_judge(&state, 2, 4010000) == 4);
    fnf_rhythm_update(&state, 4200000, (1u << 2));
    assert(state.holds_completed == 0);
    fnf_rhythm_update(&state, 4500001, (1u << 2));
    assert(state.holds_completed == 1);
    assert(state.score == 700);
    assert(state.health == 420);

    /* Releasing a hold early breaks combo and counts a miss. */
    assert(fnf_rhythm_add_note_ex(&state, 5000000, 3, 500000));
    assert(fnf_rhythm_judge(&state, 3, 5010000) == 4);
    fnf_rhythm_update(&state, 5100000, 0);
    assert(state.misses == 2);
    assert(state.combo == 0);
    assert(state.health == 320);

    /* Opponent notes auto-complete on their chart time without player misses. */
    assert(fnf_rhythm_add_note_ex(&state, 6000000, 1, 500000));
    fnf_rhythm_autoplay(&state, 6200000);
    assert(state.holds_completed == 1);
    fnf_rhythm_autoplay(&state, 6500000);
    assert(state.judged_count == 6);
    assert(state.misses == 2);

    /* Hurt Notes are red, damage on hit, and reward a successful dodge. */
    assert(fnf_rhythm_add_note_kind(&state, 7000000, 0, 0, FNF_PS2_NOTE_HURT));
    fnf_rhythm_update(&state, 7135001, 0);
    assert(state.hurt_dodges == 1);
    assert(state.misses == 2);
    assert(state.score == 800);
    assert(state.health == 330);

    assert(fnf_rhythm_add_note_kind(&state, 8000000, 1, 0, FNF_PS2_NOTE_HURT));
    assert(fnf_rhythm_judge(&state, 1, 8000000) == 5);
    assert(state.hurt_hits == 1);
    assert(state.misses == 3);
    assert(state.health == 180);

    /* Alt Animation notes keep normal judgement and score behavior. */
    assert(fnf_rhythm_add_note_kind(&state, 9000000, 2, 0, FNF_PS2_NOTE_ALT_ANIMATION));
    assert(fnf_rhythm_judge(&state, 2, 9000000) == 3);
    assert(state.score == 1150);
    assert(state.hurt_hits == 1);

    /* No Animation notes retain normal judgement without requiring a sing animation. */
    assert(fnf_rhythm_add_note_kind(&state, 10000000, 3, 0, FNF_PS2_NOTE_NO_ANIMATION));
    assert(fnf_rhythm_judge(&state, 3, 10000000) == 3);
    assert(state.score == 1500);

    /* GF Sing notes use normal judgement while the game routes their animation to GF. */
    assert(fnf_rhythm_add_note_kind(&state, 11000000, 0, 0, FNF_PS2_NOTE_GF_SING));
    assert(fnf_rhythm_judge(&state, 0, 11000000) == 3);
    assert(state.score == 1850);

    puts("PS2 rhythm core tests: PASS");
    return 0;
}
