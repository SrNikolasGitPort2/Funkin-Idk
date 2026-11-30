/*
 * Friday Night Funkin' — PlayStation 2 native runtime.
 * argv[1]=chart, argv[2]=mixed PCM, argv[3]=player character package,
 * argv[4]=opponent character package, argv[5]=stage package.
 */
#include <sifrpc.h>

#include "audio.h"
#include "character.h"
#include "controller.h"
#include "game.h"
#include "filesystem.h"
#include "video.h"

static FnfCharacter player_character;
static FnfCharacter opponent_character;
static FnfStage game_stage;

static void play_idle_or_first(FnfCharacter *character)
{
    if (character == 0 || !character->loaded) return;
    if (!fnf_character_play(character, "idle", 0) &&
        character->animation_count > 0) {
        (void)fnf_character_play(character, character->animations[0].name, 0);
    }
}

int main(int argc, char *argv[])
{
    int filesystem_ready;
    int pad_ready;
    int audio_ready;
    int game_ready = 0;
    GSGLOBAL *gs;

    sceSifInitRpc(0);

    filesystem_ready = fnf_filesystem_init();
    pad_ready = fnf_pad_init();
    audio_ready = fnf_audio_init();
    if (!fnf_video_init()) {
        for (;;) { }
    }
    gs = fnf_video_get_global();

    if (filesystem_ready && argc >= 6 && fnf_stage_load(gs, argv[5], &game_stage)) {
        /* Stage textures are loaded before character atlases to respect VRAM limits. */
    }

    if (argc >= 3 && filesystem_ready && audio_ready) {
        if (argc >= 4 && fnf_character_load(gs, argv[3], &player_character)) {
            play_idle_or_first(&player_character);
        }
        if (argc >= 5 && fnf_character_load(gs, argv[4], &opponent_character)) {
            play_idle_or_first(&opponent_character);
        }
        game_ready = fnf_game_start(argv[1], argv[2]);
    }

    for (;;) {
        uint16_t pressed = pad_ready ? fnf_pad_poll() : 0;
        uint8_t lane_mask = 0;

        if (pressed & FNF_PAD_LEFT)  lane_mask |= (1u << 0);
        if (pressed & FNF_PAD_DOWN)  lane_mask |= (1u << 1);
        if (pressed & FNF_PAD_UP)    lane_mask |= (1u << 2);
        if (pressed & FNF_PAD_RIGHT) lane_mask |= (1u << 3);

        if (game_ready) {
            uint64_t now_us = fnf_audio_get_time_us();
            uint8_t held_mask = pad_ready ? fnf_pad_get_held_lanes() : 0;
            float camera_offset_x;
            float camera_offset_y;
            fnf_game_update(now_us, lane_mask, held_mask, &player_character, &opponent_character);
            fnf_game_camera_offset(&camera_offset_x, &camera_offset_y);
            fnf_character_update(&player_character, now_us);
            fnf_character_update(&opponent_character, now_us);
            fnf_video_draw_game(
                fnf_game_rhythm_state(),
                fnf_game_opponent_state(),
                &player_character,
                &opponent_character,
                &game_stage,
                fnf_game_camera_focus(),
                fnf_game_camera_zoom(now_us),
                camera_offset_x,
                camera_offset_y,
                now_us,
                lane_mask
            );
        } else {
            fnf_video_draw_boot_screen(lane_mask);
        }
    }

    return 0;
}
