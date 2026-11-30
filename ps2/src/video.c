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

static const uint8_t fnf_digit_glyphs[10][5] = {
    {7, 5, 5, 5, 7},
    {2, 6, 2, 2, 7},
    {7, 1, 7, 4, 7},
    {7, 1, 7, 1, 7},
    {5, 5, 7, 1, 1},
    {7, 4, 7, 1, 7},
    {7, 4, 7, 5, 7},
    {7, 1, 1, 1, 1},
    {7, 5, 7, 5, 7},
    {7, 5, 7, 1, 7}
};

static void fnf_video_draw_digit(GSGLOBAL *gs, uint8_t digit, float x, float y, float scale, u64 color)
{
    int row;
    int column;

    for (row = 0; row < 5; ++row) {
        for (column = 0; column < 3; ++column) {
            if (fnf_digit_glyphs[digit % 10][row] & (1u << (2 - column))) {
                float px = x + (float)column * scale;
                float py = y + (float)row * scale;
                gsKit_prim_sprite(gs, px, py, px + scale, py + scale, 5, color);
            }
        }
    }
}

static void fnf_video_draw_number(GSGLOBAL *gs, uint32_t value, float x, float y, int digits, float scale, u64 color)
{
    uint8_t values[10];
    int i;

    if (digits > 10) digits = 10;
    for (i = 0; i < digits; ++i) {
        values[i] = (uint8_t)(value % 10u);
        value /= 10u;
    }

    for (i = digits - 1; i >= 0; --i) {
        fnf_video_draw_digit(gs, values[i], x, y, scale, color);
        x += scale * 4.0f;
    }
}

static void fnf_video_draw_strumline(
    const FnfRhythmState *state,
    uint64_t now_us,
    float group_left,
    float lane_width,
    float gap,
    u64 note_color,
    u64 hold_color,
    u64 active_color,
    uint8_t active_lane_mask,
    int is_player
)
{
    int lane;
    uint16_t i;
    static const u64 receptor = GS_SETREG_RGBAQ(230, 230, 245, 0x80, 0);
    static const u64 lane_a = GS_SETREG_RGBAQ(36, 40, 58, 0x80, 0);
    static const u64 lane_b = GS_SETREG_RGBAQ(27, 30, 46, 0x80, 0);

    for (lane = 0; lane < FNF_PS2_LANES; ++lane) {
        float x1 = group_left + (lane_width + gap) * (float)lane;
        u64 receptor_color = (is_player && (active_lane_mask & (1u << lane)))
            ? active_color
            : receptor;

        gsKit_prim_sprite(gs_global, x1, 56.0f, x1 + lane_width, 430.0f, 2,
                          (lane & 1) ? lane_b : lane_a);
        gsKit_prim_sprite(gs_global, x1 + 4.0f, 82.0f,
                          x1 + lane_width - 4.0f, 90.0f, 3, receptor_color);
        gsKit_prim_sprite(gs_global, x1 + 7.0f, 360.0f,
                          x1 + lane_width - 7.0f, 366.0f, 3, receptor_color);
    }

    if (state == 0) return;

    for (i = 0; i < state->note_count; ++i) {
        const FnfPs2Note *note = &state->notes[i];
        int64_t delta_us;
        float y;
        float x;

        if (note->judged || note->lane >= FNF_PS2_LANES) continue;
        delta_us = (int64_t)note->time_us - (int64_t)now_us;
        if (delta_us > 1250000 || delta_us < -FNF_PS2_BAD_WINDOW_US) continue;

        y = 360.0f - ((float)delta_us * 0.00024f);
        x = group_left + (lane_width + gap) * (float)note->lane;

        if (note->sustain_us > 0) {
            float hold_height = (float)note->sustain_us * 0.00024f;
            if (hold_height > 320.0f) hold_height = 320.0f;
            gsKit_prim_sprite(gs_global, x + 14.0f, y - hold_height,
                              x + lane_width - 14.0f, y + 2.0f, 3,
                              note->holding ? active_color : hold_color);
        }

        gsKit_prim_sprite(gs_global, x + 7.0f, y - 8.0f,
                          x + lane_width - 7.0f, y + 8.0f, 4, note_color);
    }
}

GSGLOBAL *fnf_video_get_global(void)
{
    return gs_global;
}

static float fnf_video_zoom_x(float x, float zoom)
{
    return 320.0f + (x - 320.0f) * zoom;
}

static float fnf_video_zoom_y(float y, float zoom)
{
    return 224.0f + (y - 224.0f) * zoom;
}

void fnf_video_draw_game(
    const FnfRhythmState *player,
    const FnfRhythmState *opponent,
    const FnfCharacter *player_character,
    const FnfCharacter *opponent_character,
    const FnfStage *stage,
    uint8_t camera_focus,
    float camera_zoom,
    float camera_offset_x,
    float camera_offset_y,
    uint64_t now_us,
    uint8_t active_lane_mask
)
{
    static const u64 black = GS_SETREG_RGBAQ(4, 4, 8, 0x80, 0);
    static const u64 player_note = GS_SETREG_RGBAQ(90, 205, 255, 0x80, 0);
    static const u64 opponent_note = GS_SETREG_RGBAQ(255, 150, 100, 0x80, 0);
    static const u64 hold_color = GS_SETREG_RGBAQ(55, 130, 190, 0x80, 0);
    static const u64 active_color = GS_SETREG_RGBAQ(70, 190, 255, 0x80, 0);
    static const u64 score_color = GS_SETREG_RGBAQ(245, 245, 255, 0x80, 0);
    static const u64 combo_color = GS_SETREG_RGBAQ(90, 205, 255, 0x80, 0);
    static const u64 miss_color = GS_SETREG_RGBAQ(255, 110, 110, 0x80, 0);
    static const u64 health_back = GS_SETREG_RGBAQ(60, 60, 70, 0x80, 0);
    static const u64 health_good = GS_SETREG_RGBAQ(90, 220, 120, 0x80, 0);
    static const u64 health_low = GS_SETREG_RGBAQ(230, 70, 70, 0x80, 0);
    const float lane_width = 42.0f;
    const float gap = 4.0f;
    const float opponent_left = 124.0f;
    const float player_left = 324.0f;
    float camera_x = 0.0f;
    float camera_y = 0.0f;

    if (gs_global == 0) return;

    gsKit_clear(gs_global, black);

    if (stage != 0 && stage->loaded) {
        fnf_stage_get_camera(stage, camera_focus, camera_offset_x, camera_offset_y, &camera_x, &camera_y);
        fnf_stage_draw(gs_global, stage, camera_x, camera_y, camera_zoom);
    }

    /* Character sprites are placed in stage world coordinates when available. */
    if (opponent_character != 0 && opponent_character->loaded) {
        if (stage != 0 && stage->loaded) {
            fnf_character_draw(
                gs_global, opponent_character,
                fnf_video_zoom_x((stage->dad_x - camera_x) * 0.5f, stage->camera_zoom * camera_zoom),
                fnf_video_zoom_y((stage->dad_y - camera_y) * 0.5f + 44.0f, stage->camera_zoom * camera_zoom),
                0.5f * stage->camera_zoom * camera_zoom, 1,
                GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0)
            );
        } else {
            fnf_character_draw(gs_global, opponent_character, 2.0f, 250.0f, 0.30f, 1,
                               GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0));
        }
    }
    if (player_character != 0 && player_character->loaded) {
        if (stage != 0 && stage->loaded) {
            fnf_character_draw(
                gs_global, player_character,
                (stage->bf_x - camera_x) * 0.5f,
                (stage->bf_y - camera_y) * 0.5f + 44.0f,
                0.5f * stage->camera_zoom, 1,
                GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0)
            );
        } else {
            fnf_character_draw(gs_global, player_character, 536.0f, 250.0f, 0.30f, 1,
                               GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0));
        }
    }

    if (player != 0) {
        u64 health_color = player->health < 250 ? health_low : health_good;
        float health_width = 180.0f * ((float)player->health / 1000.0f);
        fnf_video_draw_number(gs_global, player->score % 1000000u, 112.0f, 34.0f, 6, 2.0f, score_color);
        fnf_video_draw_number(gs_global, player->combo % 10000u, 420.0f, 34.0f, 4, 2.0f, combo_color);
        fnf_video_draw_number(gs_global, player->misses % 100u, 492.0f, 34.0f, 2, 2.0f, miss_color);
        gsKit_prim_sprite(gs_global, 222.0f, 36.0f, 402.0f, 42.0f, 5, health_back);
        if (health_width > 0.0f) {
            gsKit_prim_sprite(gs_global, 222.0f, 36.0f, 222.0f + health_width, 42.0f, 6, health_color);
        }
    }

    fnf_video_draw_strumline(
        opponent, now_us, opponent_left, lane_width, gap,
        opponent_note, hold_color, active_color, 0, 0
    );
    fnf_video_draw_strumline(
        player, now_us, player_left, lane_width, gap,
        player_note, hold_color, active_color, active_lane_mask, 1
    );

    gsKit_sync_flip(gs_global);
    gsKit_queue_exec(gs_global);
    gsKit_queue_reset(gs_global->Per_Queue);
}
