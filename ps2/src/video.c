/*
 * First Graphics Synthesizer backend using gsKit.
 * This draws a low-cost four-lane test scene; it is not the final FNF renderer.
 */
#include "video.h"

#include <gsKit.h>
#include <dmaKit.h>
#include <string.h>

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

static void fnf_video_draw_boot_scene(uint8_t active_lane_mask, uint8_t done_mask, uint8_t failed_mask)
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

    /* Boot progress: one box per start-up step (green = done, red = failed, dark = pending). */
    {
        static const u64 step_pending = GS_SETREG_RGBAQ(50, 54, 76, 0x80, 0);
        static const u64 step_done = GS_SETREG_RGBAQ(60, 200, 90, 0x80, 0);
        static const u64 step_failed = GS_SETREG_RGBAQ(220, 60, 60, 0x80, 0);
        int step;
        for (step = 0; step < 5; ++step) {
            float x1 = left + (lane_width + gap) * (float)step;
            u64 color = (failed_mask & (1u << step)) ? step_failed
                      : (done_mask & (1u << step)) ? step_done : step_pending;
            gsKit_prim_sprite(gs_global, x1, 6.0f, x1 + lane_width, 20.0f, 4, color);
        }
    }
}

static void fnf_video_present(void)
{
    gsKit_sync_flip(gs_global);
    gsKit_queue_exec(gs_global);
    gsKit_queue_reset(gs_global->Per_Queue);
}

void fnf_video_draw_boot_screen(uint8_t active_lane_mask)
{
    if (gs_global == 0) return;
    fnf_video_draw_boot_scene(active_lane_mask, 0, 0);
    fnf_video_present();
}

void fnf_video_draw_boot_progress(uint8_t done_mask, uint8_t failed_mask)
{
    if (gs_global == 0) return;
    /*
     * The frame is presented one flip late, so draw twice: the progress boxes
     * become visible immediately, even if the next start-up step freezes.
     */
    fnf_video_draw_boot_scene(0, done_mask, failed_mask);
    fnf_video_present();
    fnf_video_draw_boot_scene(0, done_mask, failed_mask);
    fnf_video_present();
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

static const uint8_t fnf_letter_glyphs[26][5] = {
    {2, 5, 7, 5, 5}, {6, 5, 6, 5, 6}, {3, 4, 4, 4, 3},
    {6, 5, 5, 5, 6}, {7, 4, 6, 4, 7}, {7, 4, 6, 4, 4},
    {3, 4, 5, 5, 3}, {5, 5, 7, 5, 5}, {7, 2, 2, 2, 7},
    {1, 1, 1, 5, 2}, {5, 5, 6, 5, 5}, {4, 4, 4, 4, 7},
    {5, 7, 7, 5, 5}, {5, 7, 7, 7, 5}, {2, 5, 5, 5, 2},
    {6, 5, 6, 4, 4}, {2, 5, 5, 7, 3}, {6, 5, 6, 5, 5},
    {3, 4, 2, 1, 6}, {7, 2, 2, 2, 2}, {5, 5, 5, 5, 7},
    {5, 5, 5, 5, 2}, {5, 5, 7, 7, 5}, {5, 5, 2, 5, 5},
    {5, 5, 2, 2, 2}, {7, 1, 2, 4, 7}
};

static void fnf_video_draw_letter(GSGLOBAL *gs, uint8_t letter, float x, float y, float scale, u64 color)
{
    int row;
    int column;
    if (letter < 'A' || letter > 'Z') return;

    for (row = 0; row < 5; ++row) {
        for (column = 0; column < 3; ++column) {
            if (fnf_letter_glyphs[letter - 'A'][row] & (1u << (2 - column))) {
                float px = x + (float)column * scale;
                float py = y + (float)row * scale;
                gsKit_prim_sprite(gs, px, py, px + scale, py + scale, 5, color);
            }
        }
    }
}

static void fnf_video_draw_text(GSGLOBAL *gs, const char *value, float x, float y, float scale, u64 color)
{
    const unsigned char *cursor = (const unsigned char *)value;
    if (gs == 0 || value == 0) return;

    while (*cursor != '\0') {
        uint8_t character = *cursor++;
        if (character >= 'a' && character <= 'z') character = (uint8_t)(character - 'a' + 'A');

        if (character >= '0' && character <= '9') {
            fnf_video_draw_digit(gs, (uint8_t)(character - '0'), x, y, scale, color);
        } else if (character >= 'A' && character <= 'Z') {
            fnf_video_draw_letter(gs, character, x, y, scale, color);
        } else if (character == '-') {
            gsKit_prim_sprite(gs, x, y + scale * 2.0f, x + scale * 3.0f,
                              y + scale * 3.0f, 5, color);
        } else if (character == ':') {
            gsKit_prim_sprite(gs, x + scale, y + scale, x + scale * 2.0f,
                              y + scale * 2.0f, 5, color);
            gsKit_prim_sprite(gs, x + scale, y + scale * 4.0f, x + scale * 2.0f,
                              y + scale * 5.0f, 5, color);
        } else if (character == '.') {
            gsKit_prim_sprite(gs, x + scale, y + scale * 4.0f, x + scale * 2.0f,
                              y + scale * 5.0f, 5, color);
        } else if (character == '/') {
            static const uint8_t slash[5] = {1, 1, 2, 4, 4};
            int row;
            for (row = 0; row < 5; ++row) {
                if (slash[row] & 4) gsKit_prim_sprite(gs, x, y + row * scale, x + scale, y + (row + 1) * scale, 5, color);
                if (slash[row] & 2) gsKit_prim_sprite(gs, x + scale, y + row * scale, x + scale * 2.0f, y + (row + 1) * scale, 5, color);
                if (slash[row] & 1) gsKit_prim_sprite(gs, x + scale * 2.0f, y + row * scale, x + scale * 3.0f, y + (row + 1) * scale, 5, color);
            }
        }
        x += scale * 4.0f;
    }
}

static void fnf_video_draw_centered_text(GSGLOBAL *gs, const char *value, float y, float scale, u64 color)
{
    float width;
    if (value == 0) return;
    width = (float)strlen(value) * scale * 4.0f;
    fnf_video_draw_text(gs, value, (640.0f - width) * 0.5f, y, scale, color);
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
    static const u64 hurt_note = GS_SETREG_RGBAQ(255, 70, 90, 0x80, 0);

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
        u64 current_note_color;
        u64 current_hold_color;

        if (note->judged || note->lane >= FNF_PS2_LANES) continue;
        delta_us = (int64_t)note->time_us - (int64_t)now_us;
        if (delta_us > 1250000 || delta_us < -FNF_PS2_BAD_WINDOW_US) continue;

        y = 360.0f - ((float)delta_us * 0.00024f);
        x = group_left + (lane_width + gap) * (float)note->lane;
        current_note_color = note->kind == FNF_PS2_NOTE_HURT ? hurt_note : note_color;
        current_hold_color = note->kind == FNF_PS2_NOTE_HURT ? hurt_note : hold_color;

        if (note->sustain_us > 0) {
            float hold_height = (float)note->sustain_us * 0.00024f;
            if (hold_height > 320.0f) hold_height = 320.0f;
            gsKit_prim_sprite(gs_global, x + 14.0f, y - hold_height,
                              x + lane_width - 14.0f, y + 2.0f, 3,
                              note->holding ? active_color : current_hold_color);
        }

        gsKit_prim_sprite(gs_global, x + 7.0f, y - 8.0f,
                          x + lane_width - 7.0f, y + 8.0f, 4, current_note_color);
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
    const FnfCharacter *girlfriend_character,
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
    if (girlfriend_character != 0 && girlfriend_character->loaded) {
        if (stage != 0 && stage->loaded) {
            fnf_character_draw(
                gs_global, girlfriend_character,
                fnf_video_zoom_x((stage->gf_x - camera_x) * 0.5f, stage->camera_zoom * camera_zoom),
                fnf_video_zoom_y((stage->gf_y - camera_y) * 0.5f + 44.0f, stage->camera_zoom * camera_zoom),
                0.5f * stage->camera_zoom * camera_zoom, 1,
                GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0)
            );
        } else {
            fnf_character_draw(gs_global, girlfriend_character, 286.0f, 250.0f, 0.25f, 1,
                               GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0));
        }
    }
    if (player_character != 0 && player_character->loaded) {
        if (stage != 0 && stage->loaded) {
            fnf_character_draw(
                gs_global, player_character,
                fnf_video_zoom_x((stage->bf_x - camera_x) * 0.5f, stage->camera_zoom * camera_zoom),
                fnf_video_zoom_y((stage->bf_y - camera_y) * 0.5f + 44.0f, stage->camera_zoom * camera_zoom),
                0.5f * stage->camera_zoom * camera_zoom, 1,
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
void fnf_video_draw_menu(const FnfMenuState *menu)
{
    static const u64 black = GS_SETREG_RGBAQ(4, 4, 8, 0x80, 0);
    static const u64 white = GS_SETREG_RGBAQ(245, 245, 255, 0x80, 0);
    static const u64 muted = GS_SETREG_RGBAQ(130, 140, 160, 0x80, 0);
    static const u64 selected = GS_SETREG_RGBAQ(90, 205, 255, 0x80, 0);
    static const u64 warning = GS_SETREG_RGBAQ(255, 130, 100, 0x80, 0);
    if (gs_global == 0 || menu == 0) return;

    gsKit_clear(gs_global, black);
    fnf_video_draw_centered_text(gs_global, "FRIDAY NIGHT FUNKIN", 54.0f, 3.0f, white);
    fnf_video_draw_centered_text(gs_global, "PLAYSTATION 2", 82.0f, 2.0f, selected);

    if (menu->screen == FNF_MENU_MAIN) {
        fnf_video_draw_centered_text(gs_global, "FREEPLAY", 176.0f, 3.0f,
                                     menu->main_selection == 0 ? selected : white);
        fnf_video_draw_centered_text(gs_global, "STORY MODE", 224.0f, 3.0f,
                                     menu->main_selection == 1 ? selected : white);
        fnf_video_draw_centered_text(gs_global, "OPTIONS", 272.0f, 3.0f,
                                     menu->main_selection == 2 ? selected : white);
    } else if (menu->screen == FNF_MENU_FREEPLAY) {
        fnf_video_draw_centered_text(gs_global, "FREEPLAY", 142.0f, 3.0f, selected);
        if (menu->song_count == 0) {
            fnf_video_draw_centered_text(gs_global, "NO SONGS FOUND", 224.0f, 2.0f, warning);
            fnf_video_draw_centered_text(gs_global, "BUILD SONG CATALOG", 254.0f, 2.0f, muted);
        } else {
            const FnfMenuSong *song = &menu->songs[menu->song_selection];
            fnf_video_draw_centered_text(gs_global, song->name, 214.0f, 3.0f, white);
            fnf_video_draw_centered_text(gs_global, "DIFFICULTY", 274.0f, 2.0f, muted);
            if (song->difficulty_count > 0) {
                fnf_video_draw_centered_text(gs_global,
                    song->difficulties[menu->difficulty_selection],
                    304.0f, 2.0f, selected);
            }
            fnf_video_draw_centered_text(gs_global, "SONG", 344.0f, 2.0f, muted);
            fnf_video_draw_number(gs_global, menu->song_selection + 1, 294.0f, 344.0f, 2, 2.0f, white);
            fnf_video_draw_text(gs_global, "/", 318.0f, 344.0f, 2.0f, muted);
            fnf_video_draw_number(gs_global, menu->song_count, 330.0f, 344.0f, 2, 2.0f, white);
            if (song->best_scores[menu->difficulty_selection] > 0) {
                fnf_video_draw_centered_text(gs_global, "BEST", 362.0f, 1.5f, muted);
                fnf_video_draw_number(gs_global, song->best_scores[menu->difficulty_selection],
                                      299.0f, 380.0f, 7, 1.5f, selected);
            }
        }
    } else if (menu->screen == FNF_MENU_STORY) {
        fnf_video_draw_centered_text(gs_global, "STORY MODE", 142.0f, 3.0f, selected);
        if (menu->week_count == 0) {
            fnf_video_draw_centered_text(gs_global, "NO WEEKS FOUND", 224.0f, 2.0f, warning);
            fnf_video_draw_centered_text(gs_global, "BUILD WEEK CATALOG", 254.0f, 2.0f, muted);
        } else {
            const FnfMenuWeek *week = &menu->weeks[menu->week_selection];
            fnf_video_draw_centered_text(gs_global, week->name, 218.0f, 3.0f, white);
            fnf_video_draw_centered_text(gs_global, "SONGS", 278.0f, 2.0f, muted);
            fnf_video_draw_number(gs_global, week->song_count, 326.0f, 278.0f, 2, 2.0f, white);
        }
    } else if (menu->screen == FNF_MENU_RESULTS) {
        fnf_video_draw_centered_text(gs_global, "RESULTS", 132.0f, 3.0f, selected);
        fnf_video_draw_centered_text(gs_global, "SCORE", 182.0f, 2.0f, muted);
        fnf_video_draw_number(gs_global, menu->result_score, 292.0f, 202.0f, 7, 2.0f, white);
        fnf_video_draw_text(gs_global, "MISSES", 120.0f, 254.0f, 2.0f, muted);
        fnf_video_draw_number(gs_global, menu->result_misses, 196.0f, 254.0f, 4, 2.0f, white);
        fnf_video_draw_text(gs_global, "COMBO", 300.0f, 254.0f, 2.0f, muted);
        fnf_video_draw_number(gs_global, menu->result_combo, 380.0f, 254.0f, 4, 2.0f, white);
        fnf_video_draw_centered_text(gs_global, "ACCURACY", 300.0f, 2.0f, muted);
        fnf_video_draw_number(gs_global, menu->result_accuracy, 302.0f, 328.0f, 3, 2.0f, selected);
        fnf_video_draw_text(gs_global, "HEALTH", 440.0f, 328.0f, 2.0f, muted);
        fnf_video_draw_number(gs_global, menu->result_health, 520.0f, 328.0f, 3, 2.0f, white);
        if (menu->result_new_best) {
            fnf_video_draw_centered_text(gs_global, "NEW BEST", 370.0f, 2.0f, selected);
        }
    } else {
        fnf_video_draw_centered_text(gs_global, "OPTIONS", 150.0f, 3.0f, selected);
        fnf_video_draw_centered_text(gs_global, "VOLUME", 220.0f, 2.0f, muted);
        fnf_video_draw_number(gs_global, menu->volume, 302.0f, 254.0f, 3, 3.0f, selected);
        fnf_video_draw_centered_text(gs_global, "LEFT RIGHT CHANGE", 316.0f, 1.5f, white);
        fnf_video_draw_centered_text(gs_global, "X SAVE", 346.0f, 1.5f, muted);
    }

    fnf_video_draw_text(gs_global, "UP DOWN MOVE", 34.0f, 412.0f, 1.5f, muted);
    fnf_video_draw_text(gs_global, "X SELECT", 260.0f, 412.0f, 1.5f, white);
    fnf_video_draw_text(gs_global, "O BACK", 510.0f, 412.0f, 1.5f, muted);
    gsKit_sync_flip(gs_global);
    gsKit_queue_exec(gs_global);
    gsKit_queue_reset(gs_global->Per_Queue);
}


void fnf_video_draw_pause(void)
{
    static const u64 black = GS_SETREG_RGBAQ(4, 4, 8, 0x80, 0);
    static const u64 white = GS_SETREG_RGBAQ(245, 245, 255, 0x80, 0);
    static const u64 selected = GS_SETREG_RGBAQ(90, 205, 255, 0x80, 0);
    if (gs_global == 0) return;

    gsKit_clear(gs_global, black);
    fnf_video_draw_centered_text(gs_global, "PAUSED", 150.0f, 4.0f, selected);
    fnf_video_draw_centered_text(gs_global, "START RESUME", 238.0f, 2.0f, white);
    fnf_video_draw_centered_text(gs_global, "O QUIT SONG", 278.0f, 2.0f, white);
    gsKit_sync_flip(gs_global);
    gsKit_queue_exec(gs_global);
    gsKit_queue_reset(gs_global->Per_Queue);
}
