/*
 * Friday Night Funkin' — PlayStation 2 native runtime bootstrap.
 *
 * This is an ELF bring-up screen, not yet the playable game.
 * Keep this entry point small while the platform backends are developed.
 */
#include <sifrpc.h>
#include <debug.h>
#include <kernel.h>

#include "rhythm.h"

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    sceSifInitRpc(0);
    init_scr();

    scr_clear();
    scr_setXY(0, 0);
    scr_printf("FRIDAY NIGHT FUNKIN' - PS2 EDITION\n");
    scr_printf("---------------------------------\n");
    scr_printf("Native PS2 runtime bootstrap\n\n");
    scr_printf("Target: PlayStation 2 / PCSX2\n");
    scr_printf("Video backend: pending GS integration\n");
    scr_printf("Audio backend: pending SPU2 integration\n");
    scr_printf("Input backend: pending DualShock 2 integration\n\n");

    {
        FnfRhythmState state;
        fnf_rhythm_init(&state);
        scr_printf("Rhythm core: initialized\n");
        scr_printf("Chart notes: %d\n", state.note_count);
    }

    scr_printf("\nBOOT TEST SCREEN - NOT A FINISHED GAME\n");
    scr_printf("Next: GS video, pad input, SPU2 audio.\n");

    for (;;) {
        /* Keep the diagnostic screen alive without busy game logic. */
        SleepThread();
    }

    return 0;
}
