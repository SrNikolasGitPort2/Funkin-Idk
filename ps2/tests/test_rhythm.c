#include "../src/rhythm.h"

#include <assert.h>
#include <stdio.h>

int main(void)
{
    FnfRhythmState state;

    fnf_rhythm_init(&state);
    assert(state.note_count == 0);
    assert(fnf_rhythm_add_note(&state, 1000000, 0));
    assert(fnf_rhythm_add_note(&state, 2000000, 1));
    assert(!fnf_rhythm_add_note(&state, 3000000, 4));

    /* Judgement uses the audio/game clock, not rendered frame count. */
    assert(fnf_rhythm_judge(&state, 0, 1020000) == 3);
    assert(state.score == 350);
    assert(state.combo == 1);
    assert(state.perfects == 1);

    /* A second press cannot score the same note twice. */
    assert(fnf_rhythm_judge(&state, 0, 1020000) == 0);

    /* A note outside the good window but inside the bad window is a hit. */
    assert(fnf_rhythm_judge(&state, 1, 2110000) == 1);
    assert(state.score == 400);

    assert(fnf_rhythm_add_note(&state, 3000000, 2));
    fnf_rhythm_update(&state, 3135001);
    assert(state.misses == 1);
    assert(state.combo == 0);

    puts("PS2 rhythm core tests: PASS");
    return 0;
}
