/*
 * Friday Night Funkin' — PlayStation 2 native runtime.
 * Direct mode:
 *   argv[1]=chart, argv[2]=mixed PCM, argv[3]=player character package,
 *   argv[4]=opponent character package, argv[5]=stage package, argv[6]=GF package.
 * Menu mode reads catalogs and song packages from mass:/FNF.
 */
#include <loadfile.h>
#include <sifrpc.h>
#include <stdio.h>

#include "audio.h"
#include "character.h"
#include "controller.h"
#include "game.h"
#include "filesystem.h"
#include "menu.h"
#include "video.h"

static FnfCharacter player_character;
static FnfCharacter opponent_character;
static FnfCharacter girlfriend_character;
static FnfStage game_stage;
static FnfMenuState game_menu;
static FnfMenuLaunch menu_launch;

static void play_idle_or_first(FnfCharacter *character)
{
    if (character == 0 || !character->loaded) return;
    if (!fnf_character_play(character, "idle", 0) &&
        character->animation_count > 0) {
        (void)fnf_character_play(character, character->animations[0].name, 0);
    }
}

/* Boot progress boxes: 1 video, 2 filesystem, 3 pad, 4 audio, 5 menu/assets. state: 1 ok, 0 failed, -1 not reached yet. */
static void show_boot_state(int filesystem, int pad, int audio, int menu)
{
    const int states[4] = {filesystem, pad, audio, menu};
    uint8_t done = 0x01;
    uint8_t failed = 0;
    int i;
    for (i = 0; i < 4; ++i) {
        if (states[i] > 0) done |= (uint8_t)(0x02u << i);
        else if (states[i] == 0) failed |= (uint8_t)(0x02u << i);
    }
    fnf_video_draw_boot_progress(done, failed);
}

static void load_default_menu_assets(GSGLOBAL *gs)
{
    char path[128];
    if (gs == 0) return;

    /* Optional converted assets; gameplay remains usable if a package is absent. */
    if (!game_stage.loaded &&
        snprintf(path, sizeof(path), "%s/stages/mainStage", game_menu.asset_root) < (int)sizeof(path)) {
        (void)fnf_stage_load(gs, path, &game_stage);
    }
    if (!player_character.loaded &&
        snprintf(path, sizeof(path), "%s/characters/bf", game_menu.asset_root) < (int)sizeof(path) &&
        fnf_character_load(gs, path, &player_character)) {
        play_idle_or_first(&player_character);
    }
    if (!opponent_character.loaded &&
        snprintf(path, sizeof(path), "%s/characters/dad", game_menu.asset_root) < (int)sizeof(path) &&
        fnf_character_load(gs, path, &opponent_character)) {
        play_idle_or_first(&opponent_character);
    }
    if (!girlfriend_character.loaded &&
        snprintf(path, sizeof(path), "%s/characters/gf", game_menu.asset_root) < (int)sizeof(path) &&
        fnf_character_load(gs, path, &girlfriend_character)) {
        play_idle_or_first(&girlfriend_character);
    }
}

int main(int argc, char *argv[])
{
    int filesystem_ready;
    int pad_ready;
    int audio_ready;
    int game_ready = 0;
    int game_paused = 0;
    int menu_ready = 0;
    int applied_volume = -1;
    GSGLOBAL *gs;

    sceSifInitRpc(0);
    SifLoadFileInit();

    /*
     * Video first: if any IOP module below stalls under OPL, the screen shows
     * the boot panel instead of staying completely black.
     */
    if (!fnf_video_init()) {
        for (;;) { }
    }
    gs = fnf_video_get_global();
    show_boot_state(-1, -1, -1, -1);

    filesystem_ready = fnf_filesystem_init(argc > 0 ? argv[0] : 0);
    show_boot_state(filesystem_ready, -1, -1, -1);
    pad_ready = fnf_pad_init();
    show_boot_state(filesystem_ready, pad_ready, -1, -1);
    audio_ready = fnf_audio_init();
    show_boot_state(filesystem_ready, pad_ready, audio_ready, -1);

    if (argc >= 3 && filesystem_ready && audio_ready) {
        if (argc >= 6 && fnf_stage_load(gs, argv[5], &game_stage)) {
            /* Stage textures are loaded before character atlases to respect VRAM limits. */
        }
        if (argc >= 4 && fnf_character_load(gs, argv[3], &player_character)) {
            play_idle_or_first(&player_character);
        }
        if (argc >= 5 && fnf_character_load(gs, argv[4], &opponent_character)) {
            play_idle_or_first(&opponent_character);
        }
        if (argc >= 7 && fnf_character_load(gs, argv[6], &girlfriend_character)) {
            play_idle_or_first(&girlfriend_character);
        }
        game_ready = fnf_game_start(argv[1], argv[2]);
    } else {
        fnf_menu_set_booted_from_disc(fnf_filesystem_booted_from_disc());
        fnf_menu_init_from_root(&game_menu);
        menu_ready = 1;
        show_boot_state(filesystem_ready, pad_ready, audio_ready, 1);
    }

    for (;;) {
        uint16_t pressed = pad_ready ? fnf_pad_poll() : 0;
        uint8_t lane_mask = 0;

        if (pressed & FNF_PAD_LEFT)  lane_mask |= (1u << 0);
        if (pressed & FNF_PAD_DOWN)  lane_mask |= (1u << 1);
        if (pressed & FNF_PAD_UP)    lane_mask |= (1u << 2);
        if (pressed & FNF_PAD_RIGHT) lane_mask |= (1u << 3);

        if (game_ready && fnf_game_is_complete()) {
            const FnfRhythmState *result = fnf_game_rhythm_state();
            fnf_audio_stop();
            game_ready = 0;
            game_paused = 0;
            if (menu_ready && result != 0) {
                fnf_menu_set_results(
                    &game_menu,
                    result->score,
                    result->misses,
                    result->combo,
                    result->perfects + result->goods,
                    result->health
                );
            }
        }

        if (game_ready && (pressed & FNF_PAD_START)) {
            if (game_paused) {
                if (fnf_audio_resume()) game_paused = 0;
            } else if (fnf_audio_pause()) {
                game_paused = 1;
            }
        }

        if (game_ready && game_paused && (pressed & FNF_PAD_CIRCLE)) {
            fnf_audio_stop();
            game_ready = 0;
            game_paused = 0;
            if (menu_ready) fnf_menu_cancel_game(&game_menu);
            pressed = 0;
            lane_mask = 0;
        }

        if (game_ready && !game_paused) {
            uint64_t now_us = fnf_audio_get_time_us();
            uint8_t held_mask = pad_ready ? fnf_pad_get_held_lanes() : 0;
            float camera_offset_x;
            float camera_offset_y;

            fnf_game_update(now_us, lane_mask, held_mask, &player_character, &opponent_character, &girlfriend_character);
            fnf_character_update(&player_character, now_us);
            fnf_character_update(&opponent_character, now_us);
            fnf_character_update(&girlfriend_character, now_us);
            fnf_game_camera_offset(&camera_offset_x, &camera_offset_y);
            fnf_video_draw_game(
                fnf_game_rhythm_state(),
                fnf_game_opponent_state(),
                &player_character,
                &opponent_character,
                &girlfriend_character,
                &game_stage,
                fnf_game_camera_focus(),
                fnf_game_camera_zoom(now_us),
                camera_offset_x,
                camera_offset_y,
                now_us,
                lane_mask
            );
        } else if (game_ready && game_paused) {
            fnf_video_draw_pause();
        } else if (menu_ready) {
            if (fnf_menu_update(&game_menu, pressed, &menu_launch)) {
                load_default_menu_assets(gs);
                play_idle_or_first(&player_character);
                play_idle_or_first(&opponent_character);
                play_idle_or_first(&girlfriend_character);
                if (audio_ready) {
                    game_ready = fnf_game_start(menu_launch.chart_path, menu_launch.audio_path);
                    game_paused = 0;
                }
            }
            if (audio_ready && applied_volume != game_menu.volume) {
                if (fnf_audio_set_volume(game_menu.volume)) applied_volume = game_menu.volume;
            }
            fnf_video_draw_menu(&game_menu);
        } else {
            fnf_video_draw_boot_screen(lane_mask);
        }
    }

    return 0;
}
