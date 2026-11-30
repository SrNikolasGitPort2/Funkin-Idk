#ifndef FNF_PS2_TEXTURE_H
#define FNF_PS2_TEXTURE_H

#include <gsKit.h>

#include <stdint.h>

typedef struct {
    GSTEXTURE gs;
    uint16_t content_width;
    uint16_t content_height;
    uint16_t offset_x;
    uint16_t offset_y;
    int loaded;
} FnfTexture;

/* Loads a host-converted .fnftex RGBA5551 texture into GS VRAM. */
int fnf_texture_load(GSGLOBAL *gs_global, const char *path, FnfTexture *texture);

/* Draws a source rectangle, optionally mirrored horizontally. */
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
);

/* Draws the content rectangle, excluding power-of-two padding. */
void fnf_texture_draw(
    GSGLOBAL *gs_global,
    const FnfTexture *texture,
    float x,
    float y,
    float width,
    float height,
    int z,
    u64 color
);

#endif
