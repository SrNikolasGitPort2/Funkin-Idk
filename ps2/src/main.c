/*
 * Friday Night Funkin' — PlayStation 2 native runtime bootstrap.
 *
 * This is an ELF bring-up screen, not yet the playable game.
 * Keep this entry point small while the platform backends are developed.
 */
#include <sifrpc.h>
#include <debug.h>
#include <kernel.h>

#include "controller.h"
#include "rhythm.h"

int main(int argc, char *argv[])
{
    int pad_ready;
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
    scr_printf("Video backend: debug console (GS renderer pending)\n");
    scr_printf("Audio backend: pending SPU2 integration\n");

    pad_ready = fnf_pad_init();
    scr_printf("DualShock 2: %s\n", pad_ready ? "initialized" : "not detected");

    {
        FnfRhythmState state;
        fnf_rhythm_init(&state);
        scr_printf("Rhythm core: initialized\n");
        scr_printf("Chart notes: %d\n", state.note_count);
    }

    scr_printf("\nBOOT TEST - NOT A FINISHED GAME\n");
    scr_printf("Press D-pad / CROSS / CIRCLE / START.\n");
    scr_printf("Controller events will appear below.\n\n");

    for (;;) {
        uint16_t pressed = fnf_pad_poll();

        if (pressed & FNF_PAD_LEFT)     scr_printf("D-pad LEFT\n");
        if (pressed & FNF_PAD_DOWN)     scr_printf("D-pad DOWN\n");
        if (pressed & FNF_PAD_UP)       scr_printf("D-pad UP\n");
        if (pressed & FNF_PAD_RIGHT)    scr_printf("D-pad RIGHT\n");
        if (pressed & FNF_PAD_CROSS)    scr_printf("CROSS\n");
        if (pressed & FNF_PAD_CIRCLE)   scr_printf("CIRCLE\n");
        if (pressed & FNF_PAD_START)    scr_printf("START\n");
        if (pressed & FNF_PAD_SELECT)   scr_printf("SELECT\n");

        DelayThread(10000);
    }

    return 0;
}
