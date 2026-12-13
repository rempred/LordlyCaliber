#include "common/reflect_light.h"
#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/dispatch_view.h"
#include "game/ovl03_map_draw.h"
#include "game/rdp_setup_displaylist.h"

typedef struct {
    u32 words[0x58 / sizeof(u32)];
} BootRecord58;

typedef float f32;

extern Gfx *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;
extern u16 D_800E7A0E;
extern u16 D_800C4C24;
extern u16 D_800C4C48;
extern u32 g_resource_state_word;
extern void *D_800E8210;

s32 func_0000378C(void);

void boot_state_record_copy_58_leaf(BootRecord58 *destination, const BootRecord58 *source)
{
    *destination = *source;
}

#define TITLE_PAIR(a, b) { \
    Gfx *command = gTitleCardDisplayListCursor++; \
    command->w0 = (a); \
    command->w1 = (b); \
}
#define RECT_X(x) COMBAT_DRAW_FIELD(x, 14, 10)
#define RECT_Y(y) COMBAT_DRAW_FIELD(y, 2, 10)

void boot_display_list_transform_record_emit(Camera *camera)
{
    u16 normalization;
    D_800E7A0E = gCardMatrixCount;
    func_000228d0(g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix, &normalization,
                  camera->fovy, camera->aspect, camera->near, camera->far, camera->scale);
    TITLE_PAIR(0xDB0E0000, normalization);
    TITLE_PAIR(0xDA380007, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
    if (camera->light1[0] == 0.0f && camera->light1[1] == 0.0f && camera->light1[2] == 0.0f) {
        D_800C4C24 = gCardMatrixCount;
        func_000210c0(g_active_frame_buffers->matrix_slots[D_800C4C24].matrix,
                      camera->eye[0], camera->eye[1], camera->eye[2],
                      camera->at[0], camera->at[1], camera->at[2],
                      camera->up[0], camera->up[1], camera->up[2]);
    } else {
        D_800C4C24 = gCardMatrixCount;
        func_00021dd4(g_active_frame_buffers->matrix_slots[D_800C4C24].matrix, g_active_frame_buffers->lookat[D_800C4C48],
                       &g_active_frame_buffers->hilite[D_800C4C48], camera->eye[0], camera->eye[1], camera->eye[2], camera->at[0],
                       camera->at[1], camera->at[2], camera->up[0], camera->up[1], camera->up[2], camera->light1[0],
                       camera->light1[1], camera->light1[2], camera->light2[0], camera->light2[1], camera->light2[2],
                       camera->texWidth, camera->texHeight);
        TITLE_PAIR(0xDC08000A, (u32)g_active_frame_buffers->lookat[D_800C4C48]);
        TITLE_PAIR(0xDC08030A, (u32)g_active_frame_buffers->lookat[D_800C4C48++] + 0x10);
    }
    TITLE_PAIR(0xDA380005, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
}

void boot_display_list_transform_wrapper_clamped_rect_emit(Camera *camera)
{
    boot_display_list_transform_record_emit(camera);
}

static void func_00008A74(s16 left, s16 top, s16 right, s16 bottom)
{
    u16 index;
    BootFrameBuffers *frame;
    Gfx *packet;
    u32 edge;
    Gfx *cursor;
    Gfx *scissor;

    if (left < 0) left = 0;
    else if (left >= 320) left = 319;
    if (top < 0) top = 0;
    else if (top >= 240) top = 239;
    if (right < 0) right = 0;
    else if (right >= 320) right = 319;
    if (bottom < 0) bottom = 0;
    else if (bottom >= 240) bottom = 239;
    index = gCardMatrixCount;
    frame = g_active_frame_buffers;
    frame->matrix_slots[gCardMatrixCount].viewport.scale[0] = (right - left + 1) * 2;
    frame->matrix_slots[gCardMatrixCount].viewport.scale[1] = (bottom - top + 1) * 2;
    frame->matrix_slots[gCardMatrixCount].viewport.scale[2] = 511;
    frame->matrix_slots[gCardMatrixCount].viewport.scale[3] = 0;
    frame->matrix_slots[gCardMatrixCount].viewport.translation[0] = (left + right) * 2;
    frame->matrix_slots[gCardMatrixCount].viewport.translation[1] = (top + bottom) * 2;
    frame->matrix_slots[gCardMatrixCount].viewport.translation[2] = 511;
    gCardMatrixCount = index + 1;
    frame->matrix_slots[index].viewport.translation[3] = 0;
    cursor = gTitleCardDisplayListCursor;
    gTitleCardDisplayListCursor = cursor + 1;
    cursor[0].w0 = 0xE7000000;
    cursor[0].w1 = 0;
    gTitleCardDisplayListCursor = cursor + 2;
    cursor[1].w0 = 0xDC080008;
    cursor[1].w1 = (u32)&frame->matrix_slots[index];
    cursor[2].w0 = 0xE7000000;
    gTitleCardDisplayListCursor = cursor + 3;
    cursor[2].w1 = 0;
    scissor = cursor + 3;
    gTitleCardDisplayListCursor = cursor + 4;
    if (left >= 0) edge = 0xED000000 | (((u32)(s32)((float)left * 4.0f) & 0xFFF) << 12);
    else edge = 0xED000000;
    scissor->w0 = edge;
    if (top >= 0) scissor->w0 = edge | ((s32)((float)top * 4.0f) & 0xfff);
    edge = right + 1 == 320 ? 0x4FC000 : (((s32)((float)(right + 1) * 4.0f) & 0xFFF) << 12);
    scissor->w1 = edge | (bottom + 1 == 240 ? 0x3BC : ((s32)((float)(bottom + 1) * 4.0f) & 0xFFF));
    packet = gTitleCardDisplayListCursor++;
    packet->w0 = 0xE7000000;
    packet->w1 = 0;
}

void boot_display_list_flagged_rect_packet_emit(s16 x0, s16 y0, s16 x1, s16 y1) {
    if (func_0000378C()) {
        if (x0 < 0) {
            x0 = 0;
        } else if (x0 >= 320) {
            x0 = 319;
        }
        if (y0 < 0) {
            y0 = 0;
        } else if (y0 >= 320) {
            y0 = 319;
        }
        if (x1 < 0) {
            x1 = 0;
        } else if (x1 >= 320) {
            x1 = 319;
        }
        if (y1 < 0) {
            y1 = 0;
        } else if (y1 >= 240) {
            y1 = 239;
        }
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE200001C, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE3000A01, 0x300000);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xFE000000, g_resource_state_word - 0x80000000);
        TITLE_PAIR(0xFF10013F, g_resource_state_word - 0x80000000);
        TITLE_PAIR(0xF7000000, 0xFFFCFFFC);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xF6000000 | RECT_X(x1) | RECT_Y(y1), RECT_X(x0) | RECT_Y(y0));
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xFF10013F, (u32)D_800E8210 - 0x80000000);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE3000A01, 0);
        TITLE_PAIR(0xE7000000, 0);
    }
}

void boot_display_list_color_rect_packet_emit(u16 color, s16 x0, s16 y0, s16 x1, s16 y1) {
    if (x0 < 0) {
        x0 = 0;
    } else if (x0 >= 320) {
        x0 = 319;
    }
    if (y0 < 0) {
        y0 = 0;
    } else if (y0 >= 320) {
        y0 = 319;
    }
    if (x1 < 0) {
        x1 = 0;
    } else if (x1 >= 320) {
        x1 = 319;
    }
    if (y1 < 0) {
        y1 = 0;
    } else if (y1 >= 240) {
        y1 = 239;
    }
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xE200001C, 0);
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xE3000A01, 0x300000);
    TITLE_PAIR(0xE7000000, 0);
    if (func_0000378C()) {
        TITLE_PAIR(0xFE000000, g_resource_state_word - 0x80000000);
        TITLE_PAIR(0xFF10013F, g_resource_state_word - 0x80000000);
        TITLE_PAIR(0xF7000000, 0xFFFCFFFC);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xF6000000 | RECT_X(x1) | RECT_Y(y1), RECT_X(x0) | RECT_Y(y0));
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
        TITLE_PAIR(0xE7000000, 0);
    }
    TITLE_PAIR(0xFF10013F, (u32)D_800E8210 - 0x80000000);
    TITLE_PAIR(0xF7000000, ((u32)color << 16) | color);
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xF6000000 | RECT_X(x1) | RECT_Y(y1), RECT_X(x0) | RECT_Y(y0));
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xE7000000, 0);
    TITLE_PAIR(0xE3000A01, 0);
    TITLE_PAIR(0xE7000000, 0);
}
