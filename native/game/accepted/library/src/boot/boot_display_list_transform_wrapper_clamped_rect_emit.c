#include "game/boot_display_frame_buffers.h"
#include "game/ovl03_map_draw.h"
#include "game/rdp_setup_displaylist.h"
#include "common/reflect_light.h"

extern Gfx *gTitleCardDisplayListCursor;
extern u16 gCardMatrixCount;
void boot_display_list_transform_record_emit(Camera *cam);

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
