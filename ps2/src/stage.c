/*
 * Runtime loader and static prop renderer for stage.fnfstage packages.
 * Stage positions use the original 1280x720 FNF coordinate space and are
 * adapted to the PS2 640x448 output with a 0.5 scale and vertical letterbox.
 */
#include "stage.h"

#include <stdio.h>
#include <string.h>

#if defined(__GNUC__)
#define FNF_PACKED __attribute__((packed))
#else
#define FNF_PACKED
#endif

#define FNF_STAGE_PATH_BYTES 256
#define FNF_STAGE_WORLD_SCALE 0.5f
#define FNF_STAGE_VERTICAL_OFFSET 44.0f

typedef struct FNF_PACKED {
    char magic[8];
    uint16_t version;
    uint16_t atlas_count;
    uint16_t prop_count;
    uint16_t name_length;
    float camera_zoom;
} FnfStageWireHeader;

typedef struct FNF_PACKED {
    float bf_x;
    float bf_y;
    float gf_x;
    float gf_y;
    float dad_x;
    float dad_y;
} FnfStageWirePositions;

typedef struct FNF_PACKED {
    uint8_t name_length;
    uint8_t atlas;
    uint16_t x;
    uint16_t y;
    uint16_t width;
    uint16_t height;
    uint16_t reserved;
    float position_x;
    float position_y;
    float scale_x;
    float scale_y;
    float scroll_x;
    float scroll_y;
    int16_t z_index;
    uint16_t dance_every;
    uint8_t is_pixel;
} FnfStageWireProp;

static const char stage_magic[8] = {'F', 'N', 'F', 'P', 'S', '2', 'S', '\0'};

int fnf_stage_load(GSGLOBAL *gs_global, const char *directory, FnfStage *stage)
{
    char path[FNF_STAGE_PATH_BYTES];
    FnfStageWireHeader header;
    FnfStageWirePositions positions;
    FILE *file;
    uint16_t i;

    if (gs_global == NULL || directory == NULL || stage == NULL) return 0;
    memset(stage, 0, sizeof(*stage));

    if (snprintf(path, sizeof(path), "%s/stage.fnfstage", directory) >= (int)sizeof(path)) {
        return 0;
    }
    file = fopen(path, "rb");
    if (file == NULL) return 0;

    if (fread(&header, sizeof(header), 1, file) != 1 ||
        memcmp(header.magic, stage_magic, sizeof(stage_magic)) != 0 ||
        header.version != 1 ||
        header.atlas_count > FNF_STAGE_MAX_ATLASES ||
        header.prop_count > FNF_STAGE_MAX_PROPS ||
        header.name_length >= sizeof(stage->name)) {
        fclose(file);
        return 0;
    }

    stage->atlas_count = header.atlas_count;
    stage->prop_count = header.prop_count;
    stage->camera_zoom = header.camera_zoom;
    if (stage->camera_zoom <= 0.0f) stage->camera_zoom = 1.0f;

    if (fread(stage->name, 1, header.name_length, file) != header.name_length ||
        fread(&positions, sizeof(positions), 1, file) != 1) {
        fclose(file);
        return 0;
    }
    stage->name[header.name_length] = '\0';
    stage->bf_x = positions.bf_x;
    stage->bf_y = positions.bf_y;
    stage->gf_x = positions.gf_x;
    stage->gf_y = positions.gf_y;
    stage->dad_x = positions.dad_x;
    stage->dad_y = positions.dad_y;

    for (i = 0; i < stage->atlas_count; ++i) {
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
        if (!fnf_texture_load(gs_global, path, &stage->atlases[i])) {
            fclose(file);
            return 0;
        }
    }

    for (i = 0; i < stage->prop_count; ++i) {
        FnfStageWireProp wire;
        FnfStageProp *prop = &stage->props[i];

        if (fread(&wire, sizeof(wire), 1, file) != 1 ||
            wire.name_length >= sizeof(prop->name) ||
            (wire.atlas != 255 && wire.atlas >= stage->atlas_count)) {
            fclose(file);
            return 0;
        }
        if (fread(prop->name, 1, wire.name_length, file) != wire.name_length) {
            fclose(file);
            return 0;
        }
        prop->name[wire.name_length] = '\0';
        prop->atlas = wire.atlas;
        prop->x = wire.x;
        prop->y = wire.y;
        prop->width = wire.width;
        prop->height = wire.height;
        prop->position_x = wire.position_x;
        prop->position_y = wire.position_y;
        prop->scale_x = wire.scale_x;
        prop->scale_y = wire.scale_y;
        prop->scroll_x = wire.scroll_x;
        prop->scroll_y = wire.scroll_y;
        prop->z_index = wire.z_index;
        prop->dance_every = wire.dance_every;
        prop->is_pixel = wire.is_pixel;

        if (prop->atlas != 255 &&
            (prop->width == 0 || prop->height == 0 ||
             prop->x + prop->width > stage->atlases[prop->atlas].gs.Width ||
             prop->y + prop->height > stage->atlases[prop->atlas].gs.Height)) {
            fclose(file);
            return 0;
        }
    }

    fclose(file);
    stage->loaded = 1;
    return 1;
}

void fnf_stage_get_camera(
    const FnfStage *stage,
    uint8_t focus,
    float offset_x,
    float offset_y,
    float *camera_x,
    float *camera_y
)
{
    if (camera_x == NULL || camera_y == NULL) return;
    if (stage == NULL || !stage->loaded) {
        *camera_x = 0.0f;
        *camera_y = 0.0f;
        return;
    }

    if (focus == 1) {
        *camera_x = stage->bf_x - 640.0f + offset_x;
        *camera_y = stage->bf_y - 360.0f + offset_y;
    } else if (focus == 2) {
        *camera_x = stage->gf_x - 640.0f + offset_x;
        *camera_y = stage->gf_y - 360.0f + offset_y;
    } else {
        *camera_x = stage->dad_x - 640.0f + offset_x;
        *camera_y = stage->dad_y - 360.0f + offset_y;
    }
}

void fnf_stage_draw(GSGLOBAL *gs_global, const FnfStage *stage, float camera_x, float camera_y, float event_zoom)
{
    uint16_t i;

    if (gs_global == NULL || stage == NULL || !stage->loaded) return;

    for (i = 0; i < stage->prop_count; ++i) {
        const FnfStageProp *prop = &stage->props[i];
        float x;
        float y;
        float width;
        float height;
        float zoom;

        if (prop->atlas == 255 || prop->atlas >= stage->atlas_count) continue;

        zoom = stage->camera_zoom * event_zoom;
        x = (prop->position_x - camera_x * prop->scroll_x) * FNF_STAGE_WORLD_SCALE;
        y = (prop->position_y - camera_y * prop->scroll_y) * FNF_STAGE_WORLD_SCALE
            + FNF_STAGE_VERTICAL_OFFSET;
        x = 320.0f + (x - 320.0f) * zoom;
        y = 224.0f + (y - 224.0f) * zoom;
        width = (float)prop->width * prop->scale_x * FNF_STAGE_WORLD_SCALE * zoom;
        height = (float)prop->height * prop->scale_y * FNF_STAGE_WORLD_SCALE * zoom;

        fnf_texture_draw_region(
            gs_global,
            &stage->atlases[prop->atlas],
            prop->x,
            prop->y,
            prop->width,
            prop->height,
            x,
            y,
            width,
            height,
            prop->z_index,
            GS_SETREG_RGBAQ(255, 255, 255, 0x80, 0),
            0
        );
    }
}
