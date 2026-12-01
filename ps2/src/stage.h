#ifndef FNF_PS2_STAGE_H
#define FNF_PS2_STAGE_H

#include "texture.h"

#include <stdint.h>

#define FNF_STAGE_MAX_ATLASES 8
#define FNF_STAGE_MAX_PROPS 32

typedef struct {
    char name[64];
    uint8_t atlas;
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    float position_x;
    float position_y;
    float scale_x;
    float scale_y;
    float scroll_x;
    float scroll_y;
    int16_t z_index;
    uint16_t dance_every;
    uint8_t is_pixel;
} FnfStageProp;

typedef struct {
    char name[64];
    float camera_zoom;
    float bf_x;
    float bf_y;
    float gf_x;
    float gf_y;
    float dad_x;
    float dad_y;
    uint16_t atlas_count;
    uint16_t prop_count;
    FnfTexture atlases[FNF_STAGE_MAX_ATLASES];
    FnfStageProp props[FNF_STAGE_MAX_PROPS];
    int loaded;
} FnfStage;

int fnf_stage_load(GSGLOBAL *gs_global, const char *directory, FnfStage *stage);
void fnf_stage_get_camera(const FnfStage *stage, uint8_t focus, float offset_x, float offset_y, float *camera_x, float *camera_y);
void fnf_stage_draw(GSGLOBAL *gs_global, const FnfStage *stage, float camera_x, float camera_y, float event_zoom);

#endif
