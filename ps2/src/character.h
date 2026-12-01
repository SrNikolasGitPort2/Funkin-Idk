#ifndef FNF_PS2_CHARACTER_H
#define FNF_PS2_CHARACTER_H

#include "texture.h"

#include <stdint.h>

#define FNF_CHARACTER_MAX_ATLASES 8
#define FNF_CHARACTER_MAX_ANIMATIONS 32
#define FNF_CHARACTER_MAX_FRAMES 128

typedef struct {
    uint16_t atlas;
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    uint16_t duration_ticks;
} FnfCharacterFrame;

typedef struct {
    char name[64];
    char prefix[128];
    uint8_t looped;
    int16_t offset_x;
    int16_t offset_y;
    uint16_t frame_count;
    uint32_t total_ticks;
    FnfCharacterFrame frames[FNF_CHARACTER_MAX_FRAMES];
} FnfCharacterAnimation;

typedef struct {
    char name[64];
    uint8_t flip_x;
    int16_t offset_x;
    int16_t offset_y;
    int16_t camera_x;
    int16_t camera_y;
    /* Atlases are stored downscaled to fit GS VRAM; frames are drawn this many times larger. */
    float texture_draw_multiplier;
    uint16_t atlas_count;
    uint16_t animation_count;
    uint16_t current_animation;
    uint16_t current_frame;
    uint64_t animation_start_us;
    FnfTexture atlases[FNF_CHARACTER_MAX_ATLASES];
    FnfCharacterAnimation animations[FNF_CHARACTER_MAX_ANIMATIONS];
    int loaded;
} FnfCharacter;

int fnf_character_load(GSGLOBAL *gs_global, const char *directory, FnfCharacter *character);
int fnf_character_play(FnfCharacter *character, const char *animation_name, uint64_t now_us);
void fnf_character_update(FnfCharacter *character, uint64_t now_us);
void fnf_character_draw(
    GSGLOBAL *gs_global,
    const FnfCharacter *character,
    float x,
    float y,
    float scale,
    int z,
    u64 color
);

#endif
