#include "common/matrix_float.h"
#include "common/types.h"
#include "game/camera_f63_view.h"
#include "game/combat_draw_commands.h"
#include "game/scenario_loader_165fc0.h"

extern u16 gCardMatrixCount;
extern s16 D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C;
extern struct MatrixBuffers {
    u8 pad0[8];
    u8 (*matrices)[64];
} *g_active_frame_buffers;
extern CamF63 *D_8018F58C;
extern u8 *D_8021EF00;
extern u8 D_8021F058[], D_8021F0C0[], D_8021F198[];
extern const double D_80220E18, D_80220E20, D_80220E28, D_80220E30;

void guMtxCatF(float left[4][4], float right[4][4], float result[4][4]);
void guTranslateF(float matrix[4][4], float x, float y, float z);
void guMtxF2L(float matrix[4][4], void *fixed);
float sinf(float radians);
float func_00020bf0(float radians);
void func_000225d0(void *matrix, float left, float right, float bottom, float top,
                   float near_plane, float far_plane, float scale);
float func_0002d3e0(float y, float x);
void func_000f6b10(void *camera, float *point, float *screen_x, float *screen_y);

void func_0016DCE4(void)
{
    CombatDrawCommand *packet;
    float rotation[4][4], view_matrix[4][4], translation[4][4];
    float screen_x;
    float screen_y;
    float half_width;
    float half_height;
    float offset_y;
    float radians;
    float ring_x;
    float offset_x;
    float width;
    float height;
    float angle;
    s32 viewport_width;
    s32 index;
    s32 viewport_height;
    u8 direction;

    func_000f6b10(D_8018F58C, *(float **)(D_8021EF00 + 0x60), &screen_x, &screen_y);
    viewport_width = D_800E7A3A - D_800E7A36;
    half_width = (float) (viewport_width / 2);
    width = (float) viewport_width;
    viewport_height = D_800E7A3C - D_800E7A38;
    half_height = (float) (viewport_height / 2);
    height = (float) viewport_height;
    offset_x = (float) ((s32) ((((s32) (D_800E7A3A + D_800E7A36) / 2) - 0xA0) * 0x140) / viewport_width) - (160.0f - screen_x);
    offset_y = (float) ((s32) ((0x78 - ((s32) (D_800E7A3C + D_800E7A38) / 2)) * 0xF0) / (s32) viewport_height) + (120.0f - screen_y);
    func_000225d0(g_active_frame_buffers->matrices[gCardMatrixCount],
                  (((-half_width * 320.0f) / width) * 320.0f) / width,
                  (((half_width * 320.0f) / width) * 320.0f) / width,
                  (((-half_height * 240.0f) / height) * 240.0f) / height,
                  (((half_height * 240.0f) / height) * 240.0f) / height, -100.0f, 100.0f, 1.0f);

    packet = g_display_list_cursor++;
    packet->first = 0xDA380007;
    packet->second = (u32)g_active_frame_buffers->matrices[gCardMatrixCount++] - 0x80000000;
    packet = g_display_list_cursor;
    packet->first = 0xDE000000;
    packet->second = (u32)D_8021F058;
    g_display_list_cursor++;

    index = 0;
    angle = 270.0f;
    func_00028900(view_matrix, (float) 
                  ((D_80220E20 - ((double) func_0002d3e0(D_8018F58C->eye[2] - D_8018F58C->at[2],
                                                       D_8018F58C->eye[1] - D_8018F58C->at[1]) * D_80220E18)) + D_80220E28), 1.0f, 0.0f, 0.0f);
    guTranslateF(translation, offset_x, offset_y, 0.0f);
    guMtxCatF(view_matrix, translation, view_matrix);

    do {
        if (((index + 4) % 8) != D_8021EF00[0x5C]) {
            radians = (float) ((double) angle * D_80220E30);
            ring_x = sinf(radians) * (float) D_8021EF00[0x65];
            guTranslateF(translation, ring_x, 0.0f, func_00020bf0(radians) * (float) D_8021EF00[0x65]);
            guMtxCatF(translation, view_matrix, translation);
            func_00028900(rotation, angle - 180.0f, 0.0f, 1.0f, 0.0f);
            guMtxCatF(rotation, translation, translation);
            guMtxF2L(translation, g_active_frame_buffers->matrices[gCardMatrixCount]);
            COMBAT_DRAW_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrices[gCardMatrixCount++] - 0x80000000);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8021F0C0);
        }
        index += 1;
        angle += 45.0f;
    } while (index < 8);

    COMBAT_DRAW_PAIR(0xDB020000, 0x18);
    COMBAT_DRAW_PAIR(0xDC08060A, (u32)(D_8021F198 + 8));
    COMBAT_DRAW_PAIR(0xDC08090A, (u32)D_8021F198);
    direction = D_8021EF00[0x5C];
    switch (direction) {
    case 2:
        func_0016E548(view_matrix, 0.0f, func_00020bf0(3.132f) * D_8021EF00[0x65], 0.0f);
        break;
    case 1:
        func_0016E548(view_matrix, sinf(2.349f) * D_8021EF00[0x65], func_00020bf0(2.349f) * D_8021EF00[0x65], 315.0f);
        break;
    case 0:
        func_0016E548(view_matrix, sinf(1.566f) * D_8021EF00[0x65], 0.0f, 270.0f);
        break;
    case 7:
        func_0016E548(view_matrix, sinf(0.783f) * D_8021EF00[0x65], func_00020bf0(0.783f) * D_8021EF00[0x65], 225.0f);
        break;
    case 6:
        func_0016E548(view_matrix, 0.0f, func_00020bf0(0.0f) * D_8021EF00[0x65], 180.0f);
        break;
    case 5:
        func_0016E548(view_matrix, sinf(5.481f) * D_8021EF00[0x65], func_00020bf0(5.481f) * D_8021EF00[0x65], 135.0f);
        break;
    case 4:
        func_0016E548(view_matrix, sinf(4.698f) * D_8021EF00[0x65], 0.0f, 90.0f);
        break;
    case 3:
        func_0016E548(view_matrix, sinf(3.915f) * D_8021EF00[0x65], func_00020bf0(3.915f) * D_8021EF00[0x65], 45.0f);
        break;
    }
}
