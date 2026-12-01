/*
 * Runtime loader and animation player for character.fnfchar packages.
 * Character atlases are uploaded once and retained in GS VRAM.
 */
#include "character.h"

#include <stdio.h>
#include <string.h>

#if defined(__GNUC__)
#define FNF_PACKED __attribute__((packed))
#else
#define FNF_PACKED
#endif

#define FNF_CHARACTER_FPS 24u
#define FNF_CHARACTER_PATH_BYTES 256

typedef struct FNF_PACKED {
    char magic[8];
    uint16_t version;
    uint16_t atlas_count;
    uint16_t animation_count;
    uint16_t flags;
    int16_t offset_x;
    int16_t offset_y;
    int16_t camera_x;
    int16_t camera_y;
    uint16_t name_length;
    uint16_t texture_scale_permille; /* 0 = atlases are stored at full size */
} FnfCharacterWireHeader;

typedef struct FNF_PACKED {
    uint8_t name_length;
    uint8_t looped;
    uint16_t frame_count;
    int16_t offset_x;
    int16_t offset_y;
    uint16_t prefix_length;
} FnfCharacterWireAnimation;

typedef struct FNF_PACKED {
    uint16_t atlas;
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    uint16_t duration_ticks;
} FnfCharacterWireFrame;

static const char character_magic[8] = {'F', 'N', 'F', 'P', 'S', '2', 'H', '\0'};

int fnf_character_load(GSGLOBAL *gs_global, const char *directory, FnfCharacter *character)
{
    char path[FNF_CHARACTER_PATH_BYTES];
    FnfCharacterWireHeader header;
    FILE *file;
    uint16_t i;

    if (gs_global == NULL || directory == NULL || character == NULL) return 0;
    memset(character, 0, sizeof(*character));

    if (snprintf(path, sizeof(path), "%s/character.fnfchar", directory) >= (int)sizeof(path)) {
        return 0;
    }

    file = fopen(path, "rb");
    if (file == NULL) return 0;

    if (fread(&header, sizeof(header), 1, file) != 1 ||
        memcmp(header.magic, character_magic, sizeof(character_magic)) != 0 ||
        header.version != 1 ||
        header.atlas_count == 0 || header.atlas_count > FNF_CHARACTER_MAX_ATLASES ||
        header.animation_count > FNF_CHARACTER_MAX_ANIMATIONS ||
        header.name_length >= sizeof(character->name)) {
        fclose(file);
        return 0;
    }

    character->atlas_count = header.atlas_count;
    character->animation_count = header.animation_count;
    character->flip_x = (uint8_t)(header.flags & 1u);
    character->offset_x = header.offset_x;
    character->offset_y = header.offset_y;
    character->camera_x = header.camera_x;
    character->camera_y = header.camera_y;
    character->texture_draw_multiplier = header.texture_scale_permille != 0
        ? 1000.0f / (float)header.texture_scale_permille
        : 1.0f;

    if (fread(character->name, 1, header.name_length, file) != header.name_length) {
        fclose(file);
        return 0;
    }
    character->name[header.name_length] = '\0';

    for (i = 0; i < character->atlas_count; ++i) {
        uint8_t length;
        char atlas_name[64];

        if (fread(&length, 1, 1, file) != 1 || length == 0 || length >= sizeof(atlas_name)) {
            fclose(file);
            return 0;
        }
        if (fread(atlas_name, 1, length, file) != length) {
            fclose(file);
            return 0;
        }
        atlas_name[length] = '\0';

        if (snprintf(path, sizeof(path), "%s/%s", directory, atlas_name) >= (int)sizeof(path)) {
            fclose(file);
            return 0;
        }
        if (!fnf_texture_load(gs_global, path, &character->atlases[i])) {
            fclose(file);
            return 0;
        }
    }

    for (i = 0; i < character->animation_count; ++i) {
        FnfCharacterWireAnimation wire;
        FnfCharacterAnimation *animation = &character->animations[i];
        uint16_t frame_index;

        if (fread(&wire, sizeof(wire), 1, file) != 1 ||
            wire.name_length == 0 || wire.name_length >= sizeof(animation->name) ||
            wire.prefix_length >= sizeof(animation->prefix) ||
            wire.frame_count > FNF_CHARACTER_MAX_FRAMES) {
            fclose(file);
            return 0;
        }

        if (fread(animation->name, 1, wire.name_length, file) != wire.name_length ||
            fread(animation->prefix, 1, wire.prefix_length, file) != wire.prefix_length) {
            fclose(file);
            return 0;
        }
        animation->name[wire.name_length] = '\0';
        animation->prefix[wire.prefix_length] = '\0';
        animation->looped = wire.looped;
        animation->offset_x = wire.offset_x;
        animation->offset_y = wire.offset_y;
        animation->frame_count = wire.frame_count;
        animation->total_ticks = 0;

        for (frame_index = 0; frame_index < animation->frame_count; ++frame_index) {
            FnfCharacterWireFrame frame;
            if (fread(&frame, sizeof(frame), 1, file) != 1 ||
                frame.atlas >= character->atlas_count ||
                frame.width == 0 || frame.height == 0 ||
                frame.x + frame.width > character->atlases[frame.atlas].gs.Width ||
                frame.y + frame.height > character->atlases[frame.atlas].gs.Height) {
                fclose(file);
                return 0;
            }

            animation->frames[frame_index].atlas = frame.atlas;
            animation->frames[frame_index].x = frame.x;
            animation->frames[frame_index].y = frame.y;
            animation->frames[frame_index].width = frame.width;
            animation->frames[frame_index].height = frame.height;
            animation->frames[frame_index].duration_ticks =
                frame.duration_ticks == 0 ? 1 : frame.duration_ticks;
            animation->total_ticks += animation->frames[frame_index].duration_ticks;
        }
    }

    fclose(file);
    character->current_animation = 0;
    character->current_frame = 0;
    character->animation_start_us = 0;
    character->loaded = 1;
    return 1;
}

int fnf_character_play(FnfCharacter *character, const char *animation_name, uint64_t now_us)
{
    uint16_t i;

    if (character == NULL || !character->loaded || animation_name == NULL) return 0;

    for (i = 0; i < character->animation_count; ++i) {
        if (strcmp(character->animations[i].name, animation_name) == 0 &&
            character->animations[i].frame_count > 0) {
            character->current_animation = i;
            character->current_frame = 0;
            character->animation_start_us = now_us;
            return 1;
        }
    }

    return 0;
}

void fnf_character_update(FnfCharacter *character, uint64_t now_us)
{
    FnfCharacterAnimation *animation;
    uint64_t elapsed_us;
    uint32_t ticks;
    uint32_t cursor = 0;
    uint16_t i;

    if (character == NULL || !character->loaded ||
        character->current_animation >= character->animation_count) return;

    animation = &character->animations[character->current_animation];
    if (animation->frame_count == 0 || animation->total_ticks == 0) return;

    elapsed_us = now_us >= character->animation_start_us
        ? now_us - character->animation_start_us
        : 0;
    ticks = (uint32_t)((elapsed_us * FNF_CHARACTER_FPS) / 1000000ull);

    if (animation->looped) {
        ticks %= animation->total_ticks;
    } else if (ticks >= animation->total_ticks) {
        for (i = 0; i < character->animation_count; ++i) {
            if (strcmp(character->animations[i].name, "idle") == 0 &&
                character->animations[i].looped &&
                character->animations[i].frame_count > 0) {
                character->current_animation = i;
                character->current_frame = 0;
                character->animation_start_us = now_us;
                return;
            }
        }
        ticks = animation->total_ticks - 1;
    }

    for (i = 0; i < animation->frame_count; ++i) {
        cursor += animation->frames[i].duration_ticks;
        if (ticks < cursor) {
            character->current_frame = i;
            return;
        }
    }

    character->current_frame = (uint16_t)(animation->frame_count - 1);
}

void fnf_character_draw(
    GSGLOBAL *gs_global,
    const FnfCharacter *character,
    float x,
    float y,
    float scale,
    int z,
    u64 color
)
{
    const FnfCharacterAnimation *animation;
    const FnfCharacterFrame *frame;
    float draw_x;
    float draw_y;

    if (gs_global == NULL || character == NULL || !character->loaded ||
        character->current_animation >= character->animation_count) return;

    animation = &character->animations[character->current_animation];
    if (animation->frame_count == 0 || character->current_frame >= animation->frame_count) return;

    frame = &animation->frames[character->current_frame];
    if (frame->atlas >= character->atlas_count) return;

    draw_x = x - ((float)character->offset_x + (float)animation->offset_x) * scale;
    draw_y = y - ((float)character->offset_y + (float)animation->offset_y) * scale;

    fnf_texture_draw_region(
        gs_global,
        &character->atlases[frame->atlas],
        frame->x,
        frame->y,
        frame->width,
        frame->height,
        draw_x,
        draw_y,
        (float)frame->width * scale * character->texture_draw_multiplier,
        (float)frame->height * scale * character->texture_draw_multiplier,
        z,
        color,
        character->flip_x
    );
}
