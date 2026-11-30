/*
 * First Graphics Synthesizer backend using gsKit.
 * This draws a low-cost four-lane test scene; it is not the final FNF renderer.
 */
#include "video.h"

#include <gsKit.h>
#include <dmaKit.h>

static GSGLOBAL *gs_global;

int fnf_video_init(void)
{
    gs_global = gsKit_init_global();
    if (gs_global == 0) return 0;

    /* Favor bandwidth and VRAM use over desktop-quality effects. */
    gs_global->PSM = GS_PSM_CT16;
    gs_global->ZBuffering = GS_SETTING_OFF;
    gs_global->DoubleBuffering = GS_SETTING_ON;

    dmaKit_init(
        D_CTRL_RELE_OFF,
        D_CTRL_MFD_OFF,
        D_CTRL_STS_UNSPEC,
        D_CTRL_STD_OFF,
        D_CTRL_RCYC_8,
        1 << DMA_CHANNEL_GIF
    );
    dmaKit_chan_init(DMA_CHANNEL_GIF);

    gsKit_init_screen(gs_global);
    gsKit_mode_switch(gs_global, GS_PERSISTENT);
    return 1;
}

void fnf_video_draw_boot_screen(uint8_t active_lane_mask)
{
    static const u64 black = GS_SETREG_RGBAQ(4, 4, 8, 0x80, 0);
    static const u64 panel = GS_SETREG_RGBAQ(24, 24, 36, 0x80, 0);
    static const u64 lane_a = GS_SETREG_RGBAQ(36, 40, 58, 0x80, 0);
    static const u64 lane_b = GS_SETREG_RGBAQ(27, 30, 46, 0x80, 0);
    static const u64 receptor = GS_SETREG_RGBAQ(230, 230, 245, 0x80, 0);
    static const u64 accent = GS_SETREG_RGBAQ(70, 190, 255, 0x80, 0);
    int i;
    float left = 160.0f;
    float top = 56.0f;
    float lane_width = 72.0f;
    float gap = 8.0f;
    float bottom = 430.0f;

    if (gs_global == 0) return;

    gsKit_clear(gs_global, black);
    gsKit_prim_sprite(gs_global, 112.0f, 28.0f, 528.0f, 440.0f, 1, panel);

    for (i = 0; i < 4; ++i) {
        float x1 = left + (lane_width + gap) * (float)i;
        u64 lane_color = (i & 1) ? lane_b : lane_a;
        u64 receptor_color = (active_lane_mask & (1u << i)) ? accent : receptor;

        gsKit_prim_sprite(gs_global, x1, top, x1 + lane_width, bottom, 2, lane_color);
        gsKit_prim_sprite(gs_global, x1 + 7.0f, 82.0f,
                          x1 + lane_width - 7.0f, 90.0f, 3, accent);
        gsKit_prim_sprite(gs_global, x1 + 10.0f, 360.0f,
                          x1 + lane_width - 10.0f, 366.0f, 3, receptor_color);
    }

    gsKit_sync_flip(gs_global);
    gsKit_queue_exec(gs_global);
    gsKit_queue_reset(gs_global->Per_Queue);
}
