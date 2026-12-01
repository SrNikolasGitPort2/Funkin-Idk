/*
 * Runtime loader for host-converted FNF-PS2 texture assets.
 * Texture VRAM allocations are kept for the lifetime of the scene because
 * gsKit uses a monotonic VRAM allocator in this runtime.
 */
#include "texture.h"

#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include <stdlib.h>

#if defined(__GNUC__)
#define FNF_PACKED __attribute__((packed))
#else
#define FNF_PACKED
#endif

typedef struct FNF_PACKED {
    char magic[8];
    uint16_t version;
    uint16_t width;
    uint16_t height;
    uint16_t content_width;
    uint16_t content_height;
    uint16_t offset_x;
    uint16_t offset_y;
    uint16_t format;
    uint32_t data_size;
} FnfTextureHeader;

static const char texture_magic[8] = {'F', 'N', 'F', 'P', 'S', '2', 'T', '\0'};

static int is_power_of_two(uint16_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

int fnf_texture_load(GSGLOBAL *gs_global, const char *path, FnfTexture *texture)
{
    FILE *file;
    FnfTextureHeader header;
    void *pixels;
    uint32_t expected_size;
    uint32_t vram_size;

    if (gs_global == NULL || path == NULL || texture == NULL) return 0;
    memset(texture, 0, sizeof(*texture));

    file = fopen(path, "rb");
    if (file == NULL) return 0;

    if (fread(&header, sizeof(header), 1, file) != 1) {
        fclose(file);
        return 0;
    }

    if (memcmp(header.magic, texture_magic, sizeof(texture_magic)) != 0 ||
        header.version != 1 || header.format != 1 ||
        !is_power_of_two(header.width) || !is_power_of_two(header.height) ||
        header.width > 512 || header.height > 512 ||
        header.content_width == 0 || header.content_height == 0 ||
        header.offset_x + header.content_width > header.width ||
        header.offset_y + header.content_height > header.height) {
        fclose(file);
        return 0;
    }

    expected_size = (uint32_t)header.width * (uint32_t)header.height * 2u;
    if (header.data_size != expected_size) {
        fclose(file);
        return 0;
    }

    pixels = memalign(128, header.data_size);
    if (pixels == NULL) {
        fclose(file);
        return 0;
    }

    if (fread(pixels, 1, header.data_size, file) != header.data_size) {
        free(pixels);
        fclose(file);
        return 0;
    }
    fclose(file);

    texture->gs.Width = header.width;
    texture->gs.Height = header.height;
    texture->gs.PSM = GS_PSM_CT16;
    texture->gs.Mem = pixels;
    texture->gs.Filter = GS_FILTER_LINEAR;
    texture->gs.Clut = NULL;
    texture->gs.VramClut = 0;
    texture->gs.ClutPSM = GS_PSM_CT32;

    vram_size = gsKit_texture_size(texture->gs.Width, texture->gs.Height, texture->gs.PSM);
    texture->gs.Vram = gsKit_vram_alloc(gs_global, vram_size, GSKIT_ALLOC_USERBUFFER);
    if (texture->gs.Vram == GSKIT_ALLOC_ERROR) {
        free(pixels);
        memset(texture, 0, sizeof(*texture));
        return 0;
    }

    gsKit_texture_upload(gs_global, &texture->gs);
    free(pixels);
    texture->gs.Mem = NULL;

    texture->content_width = header.content_width;
    texture->content_height = header.content_height;
    texture->offset_x = header.offset_x;
    texture->offset_y = header.offset_y;
    texture->loaded = 1;
    return 1;
}

void fnf_texture_draw_region(
    GSGLOBAL *gs_global,
    const FnfTexture *texture,
    uint16_t source_x,
    uint16_t source_y,
    uint16_t source_width,
    uint16_t source_height,
    float x,
    float y,
    float width,
    float height,
    int z,
    u64 color,
    int flip_x
)
{
    float u1;
    float u2;

    if (gs_global == NULL || texture == NULL || !texture->loaded) return;
    if (source_width == 0 || source_height == 0) return;

    u1 = (float)(flip_x ? source_x + source_width : source_x);
    u2 = (float)(flip_x ? source_x : source_x + source_width);

    gsKit_prim_sprite_texture(
        gs_global,
        (GSTEXTURE *)&texture->gs,
        x,
        y,
        u1,
        (float)source_y,
        x + width,
        y + height,
        u2,
        (float)(source_y + source_height),
        z,
        color
    );
}

void fnf_texture_draw(
    GSGLOBAL *gs_global,
    const FnfTexture *texture,
    float x,
    float y,
    float width,
    float height,
    int z,
    u64 color
)
{
    if (texture == NULL) return;
    fnf_texture_draw_region(
        gs_global,
        texture,
        texture->offset_x,
        texture->offset_y,
        texture->content_width,
        texture->content_height,
        x,
        y,
        width,
        height,
        z,
        color,
        0
    );
}
