/*
 * Friday Night Funkin' — PlayStation 2 native runtime bootstrap.
 * This is a hardware bring-up scene, not yet the playable game.
 */
#include <sifrpc.h>
#include <kernel.h>

#include "controller.h"
#include "rhythm.h"
#include "video.h"

int main(int argc, char *argv[])
{
    int pad_ready;
    (void)argc;
    (void)argv;

    sceSifInitRpc(0);

    pad_ready = fnf_pad_init();
    if (!fnf_video_init()) {
        for (;;) DelayThread(100000);
    }

    {
        FnfRhythmState state;
        fnf_rhythm_init(&state);
    }

    for (;;) {
        uint16_t pressed = pad_ready ? fnf_pad_poll() : 0;
        uint8_t lane_mask = 0;

        if (pressed & FNF_PAD_LEFT)  lane_mask |= (1u << 0);
        if (pressed & FNF_PAD_DOWN)  lane_mask |= (1u << 1);
        if (pressed & FNF_PAD_UP)    lane_mask |= (1u << 2);
        if (pressed & FNF_PAD_RIGHT) lane_mask |= (1u << 3);

        fnf_video_draw_boot_screen(lane_mask);
    }

    return 0;
}
