/*
 * Run the eight-way facing selector above the chosen map unit.
 * Draw the direction markers and apply the confirmed heading to
 * MapUnit.target_angle or return to the command menu on cancel.
 */
#include "common/bcopy.h"
#include "game/stage_map_camera_pointer.h"
#include "common/matrix_float.h"
#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_euler_matrix.h"
#include "game/camera_f63_view.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/map_unit.h"
#include "game/ovl04_window_records.h"
#include "game/ovl14_slot_callbacks.h"
#include "game/runtime_unit_source.h"
#include "game/scenario_loader_165fc0.h"
#include "game/unit_cleanup.h"
#include "game/unit_record_lookup.h"

typedef struct {
    u8 pad[0x5C];
    u8 choice, pad5D[3];
    void *value;
    u8 tick, field65, field66, field67, field68, field69;
} Selection;

typedef struct {
    s32 state;
    s32 field04;
    s32 field08;
} MapState;

/* Keep the field access so KMC schedules the selection load after the flag store. */
typedef struct { u8 selection; } SelectionByte;

extern u8 D_800E7AB8;
extern void *g_scenario_resource_containers;
extern s16 D_800E7AD2;
extern s16 D_800E7A36;
extern s16 D_800E7A38;
extern s16 D_800E7A3A;
extern s16 D_800E7A3C;
extern u8 D_800E7A32[];
extern u8 D_800E7A33;
extern s32 D_800E7A54;
extern s16 D_800E91D0;
extern u16 *D_800C4BDC;
extern u16 *D_800C4BAC;
extern u16 *D_800E8108;
extern u16 *D_800C4C0C;
extern u8 D_8018F480;
extern const CombatDrawCommand D_80186BD0[];
extern const CombatDrawCommand D_80186D90[];
extern u16 gCardMatrixCount;
static const double D_80220E18;
static const double sQuarterTurnDegrees;
static const double D_80220E28;
static const double D_80220E30;
extern u16 D_800C4BE4;
extern u8 D_801F365D;
extern s8 D_801F365C;
extern s32 D_801F3658;
extern s32 D_801F1074;
extern MapState D_801F0DE0;
extern u8 D_80214A60;
extern u8 D_80214A63;
extern s8 D_801F0E14;
extern s8 D_801F0E15;
extern u8 D_801F0FDF;
extern u8 D_801F0FE0;
extern u8 D_801F0FE1;
extern const CombatDrawCommand D_801869C8[];

u8 *D_8021EEF4 = (u8 *)&D_800E91D0;
u8 D_8021EEF8 = 0;
u8 D_8021EEF9 = 0;
u8 D_8021EEFA = 0;
u8 D_8021EEFB = 0;
static u8 sSelectionPadding[4] = { 0 };
static Selection *D_8021EF00 = (Selection *)&D_800E91D0;
static u8 D_8021EF04 = 0;
static u8 D_8021EF05 = 0;
static u8 D_8021EF06 = 0;

static CombatDrawVertex sMarkerVertices[5] = {
    { 0, 0, -6, 0, 1024, 1024, { 96, 96, 84, 255 } },
    { -4, 4, 6, 0, 1024, 1024, { 144, 144, 132, 255 } },
    { -4, -4, 6, 0, 1024, 1024, { 32, 32, 24, 255 } },
    { 4, -4, 6, 0, 1024, 1024, { 16, 16, 10, 255 } },
    { 4, 4, 6, 0, 1024, 1024, { 208, 208, 192, 255 } },
};

static CombatDrawVertex sDirectionVertices[16] = {
    { 0, 0, -9, 0, 1024, 1024, { 0, 120, 216, 255 } },
    { -5, 5, 6, 0, 1024, 1024, { 0, 120, 216, 255 } },
    { 5, 5, 6, 0, 1024, 1024, { 0, 120, 216, 255 } },
    { 0, 0, -9, 0, 1024, 1024, { 120, 0, 216, 255 } },
    { 5, 5, 6, 0, 1024, 1024, { 120, 0, 216, 255 } },
    { 5, -5, 6, 0, 1024, 1024, { 120, 0, 216, 255 } },
    { 0, 0, -9, 0, 1024, 1024, { 0, 136, 216, 255 } },
    { 5, -5, 6, 0, 1024, 1024, { 0, 136, 216, 255 } },
    { -5, -5, 6, 0, 1024, 1024, { 0, 136, 216, 255 } },
    { 0, 0, -9, 0, 1024, 1024, { 136, 0, 216, 255 } },
    { -5, -5, 6, 0, 1024, 1024, { 136, 0, 216, 255 } },
    { -5, 5, 6, 0, 1024, 1024, { 136, 0, 216, 255 } },
    { -5, 5, 6, 0, 1024, 1024, { 0, 0, 127, 255 } },
    { -5, -5, 6, 0, 1024, 1024, { 0, 0, 127, 255 } },
    { 5, -5, 6, 0, 1024, 1024, { 0, 0, 127, 255 } },
    { 5, 5, 6, 0, 1024, 1024, { 0, 0, 127, 255 } },
};

static CombatDrawCommand D_8021F058[13] = {
    { 0xE7000000, 0x00000000 },
    { 0xDE000000, (u32)D_801869C8 },
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00200405 },
    { 0xE200001C, 0x00552078 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_8021F0C0[9] = {
    { 0x0100500A, (u32)sMarkerVertices },
    { 0x05000208, 0x00000000 },
    { 0x05000806, 0x00000000 },
    { 0x05000604, 0x00000000 },
    { 0x05000402, 0x00000000 },
    { 0x05020406, 0x00000000 },
    { 0x05020608, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static CombatDrawCommand D_8021F108[18] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD9FFFFFF, 0x00220405 },
    { 0xE200001C, 0x00552048 },
    { 0xFCFFFFFF, 0xFFFE793C },
    { 0x01010020, (u32)sDirectionVertices },
    { 0x05000204, 0x00000000 },
    { 0x0506080A, 0x00000000 },
    { 0x050C0E10, 0x00000000 },
    { 0x05121416, 0x00000000 },
    { 0x05181A1C, 0x00000000 },
    { 0x05181C1E, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};

static struct {
    u8 ambient[4], ambientCopy[4];
    u8 diffuse[4], diffuseCopy[4];
    s8 direction[4];
    u8 padding[4];
} D_8021F198 = {
    { 16, 16, 0, 0 }, { 16, 16, 0, 0 },
    { 255, 255, 0, 0 }, { 255, 255, 0, 0 },
    { 0, 0, 40, 0 }, { 0 }
};

static float D_80220F10[3];

int func_0000735C(u16 flags, void *callback, s16 x, s16 y, s16 x2, s16 y2, u16 z);
void func_0015DF10(u32 value);
void boot_display_list_flagged_rect_packet_emit(short x0, short y0, short x1, short y1);
void func_0004ef18(void);
void guMtxCatF(float first[4][4], float second[4][4], float result[4][4]);
void guTranslateF(float matrix[4][4], float x, float y, float z);
void guMtxF2L(float matrix[4][4], void *fixed);
float sinf(float radians);
void func_000225d0(void *matrix, float left, float right, float bottom, float top,
                   float near_plane, float far_plane, float scale);
float func_0002d3e0(float y, float x);
void func_000f6b10(void *camera, float *point, float *screen_x, float *screen_y);
void stage_map_clear_selected_unit_route(s32 value);

void func_0016D600(void *value, u8 selection)
{
    int slot;
    D_8021EF04 = 1;
    D_8021EF06 = selection;
    slot = func_0000735C(0xC000, func_0016D6A4, 10, 10, 20, 20, 200);
    g_state_slot_records[slot].unk88 = selection;
    g_state_slot_records[slot].slotsB[0] = value;
}

unsigned char func_0016D698(void)
{
    return D_8021EF04;
}

void func_0016D6A4(s32 slot)
{
    s32 byte_offset;
    u8 *flags = D_800E7A32;
    D_800E7A44.update = func_0016D7E8;
    D_800E7A44.draw = func_0016DACC;
    D_800E7A44.size = 0x6C;
    D_800E7A54 = 0;
    D_800E91D0 = slot;
    *flags |= 8;
    D_800E7A33 |= 1;
    *flags |= 9;
    D_8021EF00->choice = D_800E7AB8;
    D_8021EF00->value = g_scenario_resource_containers;
    D_8021EF00->tick = 0;
    D_8021EF00->field65 = 13;
    D_8021EF00->field66 = 0;
    D_8021EF00->field67 = 15;
    D_8021EF00->field69 = D_8021EF00->choice;
    /* Byte offsets keep the individual coordinate loads in order on KMC. */
    byte_offset = D_800E7AD2 * sizeof(Scene);
    D_800E7A36 = *(s16 *)((u8 *)&g_state_slot_records[0].x + byte_offset);
    D_800E7A3A = *(s16 *)((u8 *)&g_state_slot_records[0].x2 + byte_offset);
    D_800E7A38 = *(s16 *)((u8 *)&g_state_slot_records[0].y + byte_offset);
    D_800E7A3C = *(s16 *)((u8 *)&g_state_slot_records[0].y2 + byte_offset);
}

void func_0016D7E8(int slot) {
    u8 *st = &D_8021EF04;
    switch (*st) {
        case 1:
            if (D_8021EF00->field65 < 25) {
                D_8021EF00->field65 += 3;
            } else {
                *st = 2;
            }
            break;
        case 2:
            if (*D_800C4BDC & 0x8000) {
                *st = 3;
                D_8021EF05 = 0;
                D_8021EF06 = D_8021EF00->choice;
                func_0015DF10(6);
            } else if (*D_800C4BDC & 0x4000) {
                *st = 3;
                D_8021EF05 = 0xFF;
                func_0015DF10(1);
            } else {
                u8 d = func_0016DB68(D_800C4BAC);
                Selection *o;
                u8 cur;
                u8 tgt;
                if (d != 0xFF) {
                    D_8021EF00->field69 = d;
                } else if (*D_800E8108 & 0x2030) {
                    D_8021EF00->tick &= 0x7F;
                    if (*D_800C4C0C & 0x10) {
                        Selection *q = D_8021EF00;
                        u8 v = q->field69;
                        if (v != 0) {
                            v--;
                        } else {
                            v = 7;
                        }
                        q->field69 = v;
                    } else if (*D_800C4C0C & 0x2020) {
                        D_8021EF00->field69 = (D_8021EF00->field69 + 1) % 8;
                    }
                }
                o = D_8021EF00;
                cur = o->choice;
                tgt = o->field69;
                if (tgt != cur) {
                    if (!(o->tick & 0x80)) {
                        if (cur < 4) {
                            o->choice = (u32)(tgt - cur - 1) < 3 ? cur + 1 : cur - 1;
                        } else {
                            o->choice = (u32)(tgt - cur + 4) < 4 ? cur - 1 : cur + 1;
                        }
                        D_8021EF00->choice &= 7;
                        func_0015DF10(5);
                    }
                    D_8021EF00->tick ^= 0x80;
                } else {
                    o->tick &= 0x7F;
                }
            }
            break;
        case 3:
            if (D_8021EF00->field65 >= 14) {
                D_8021EF00->field65 -= 3;
            } else {
                *st = 0;
                D_800E7A32[0] |= 2;
            }
            break;
    }
    {
        Selection *o = D_8021EF00;
        u8 f = o->tick;
        o->tick = (u8)((f & 0x7F) + 1) % 60 | (f & 0x80);
    }
}

void func_0016DACC(int slot) {
    CombatDrawCommand *g;
    boot_display_list_flagged_rect_packet_emit(D_800E7A36, D_800E7A38, D_800E7A3A, D_800E7A3C);
    func_0004ef18();
    D_8018F480 = 0;
    g = g_display_list_cursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_80186BD0;
    func_0016DCE4();
    g = g_display_list_cursor++;
    g->first = 0xDE000000;
    g->second = (u32)D_80186D90;
}

u8 func_0016DB68(u16 *buttons)
{
    u8 direction = 0;
    if (*buttons & 0x800)
        direction = 1;
    else if (*buttons & 0x400)
        direction = 2;
    if (*buttons & 0x100)
        direction |= 4;
    else if (*buttons & 0x200)
        direction |= 8;

    if (direction == 0) {
        D_8021EF00->field67 = 15;
    } else if (direction == 1 || direction == 2 || direction == 4 || direction == 8) {
        D_8021EF00->field67 |= 1 << D_8021EF00->field66;
        D_8021EF00->field66++;
        D_8021EF00->field66 &= 3;
    } else {
        D_8021EF00->field67 = 0;
        D_8021EF00->field68 = direction;
    }
    if (D_8021EF00->field67 != 15)
        direction = D_8021EF00->field68;
    switch (direction) {
    case 4: return 0;
    case 5: return 1;
    case 1: return 2;
    case 9: return 3;
    case 8: return 4;
    case 10: return 5;
    case 2: return 6;
    case 6: return 7;
    default: return 0xFF;
    }
}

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

    func_000f6b10(D_8018F58C, D_8021EF00->value, &screen_x, &screen_y);
    viewport_width = D_800E7A3A - D_800E7A36;
    half_width = (float) (viewport_width / 2);
    width = (float) viewport_width;
    viewport_height = D_800E7A3C - D_800E7A38;
    half_height = (float) (viewport_height / 2);
    height = (float) viewport_height;
    offset_x = (float) ((s32) ((((s32) (D_800E7A3A + D_800E7A36) / 2) - 0xA0) * 0x140) / viewport_width) - (160.0f - screen_x);
    offset_y = (float) ((s32) ((0x78 - ((s32) (D_800E7A3C + D_800E7A38) / 2)) * 0xF0) / (s32) viewport_height) + (120.0f - screen_y);
    func_000225d0(g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix,
                  (((-half_width * 320.0f) / width) * 320.0f) / width,
                  (((half_width * 320.0f) / width) * 320.0f) / width,
                  (((-half_height * 240.0f) / height) * 240.0f) / height,
                  (((half_height * 240.0f) / height) * 240.0f) / height, -100.0f, 100.0f, 1.0f);

    packet = g_display_list_cursor++;
    packet->first = 0xDA380007;
    packet->second = (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000;
    packet = g_display_list_cursor;
    packet->first = 0xDE000000;
    packet->second = (u32)D_8021F058;
    g_display_list_cursor++;

    index = 0;
    angle = 270.0f;
    func_00028900(view_matrix, (float)
                  ((sQuarterTurnDegrees - ((double) func_0002d3e0(D_8018F58C->eye[2] - D_8018F58C->at[2],
                                                       D_8018F58C->eye[1] - D_8018F58C->at[1]) * D_80220E18)) + D_80220E28), 1.0f, 0.0f, 0.0f);
    guTranslateF(translation, offset_x, offset_y, 0.0f);
    guMtxCatF(view_matrix, translation, view_matrix);

    do {
        if (((index + 4) % 8) != D_8021EF00->choice) {
            radians = (float) ((double) angle * D_80220E30);
            ring_x = sinf(radians) * (float) D_8021EF00->field65;
            guTranslateF(translation, ring_x, 0.0f, func_00020bf0(radians) * (float) D_8021EF00->field65);
            guMtxCatF(translation, view_matrix, translation);
            func_00028900(rotation, angle - 180.0f, 0.0f, 1.0f, 0.0f);
            guMtxCatF(rotation, translation, translation);
            guMtxF2L(translation, g_active_frame_buffers->matrix_slots[gCardMatrixCount].matrix);
            COMBAT_DRAW_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrix_slots[gCardMatrixCount++].matrix - 0x80000000);
            COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8021F0C0);
        }
        index += 1;
        angle += 45.0f;
    } while (index < 8);

    COMBAT_DRAW_PAIR(0xDB020000, 0x18);
    COMBAT_DRAW_PAIR(0xDC08060A, (u32)D_8021F198.diffuse);
    COMBAT_DRAW_PAIR(0xDC08090A, (u32)&D_8021F198);
    direction = D_8021EF00->choice;
    switch (direction) {
    case 2:
        func_0016E548(view_matrix, 0.0f, func_00020bf0(3.132f) * D_8021EF00->field65, 0.0f);
        break;
    case 1:
        func_0016E548(view_matrix, sinf(2.349f) * D_8021EF00->field65, func_00020bf0(2.349f) * D_8021EF00->field65, 315.0f);
        break;
    case 0:
        func_0016E548(view_matrix, sinf(1.566f) * D_8021EF00->field65, 0.0f, 270.0f);
        break;
    case 7:
        func_0016E548(view_matrix, sinf(0.783f) * D_8021EF00->field65, func_00020bf0(0.783f) * D_8021EF00->field65, 225.0f);
        break;
    case 6:
        func_0016E548(view_matrix, 0.0f, func_00020bf0(0.0f) * D_8021EF00->field65, 180.0f);
        break;
    case 5:
        func_0016E548(view_matrix, sinf(5.481f) * D_8021EF00->field65, func_00020bf0(5.481f) * D_8021EF00->field65, 135.0f);
        break;
    case 4:
        func_0016E548(view_matrix, sinf(4.698f) * D_8021EF00->field65, 0.0f, 90.0f);
        break;
    case 3:
        func_0016E548(view_matrix, sinf(3.915f) * D_8021EF00->field65, func_00020bf0(3.915f) * D_8021EF00->field65, 45.0f);
        break;
    }
}

static __inline__ u32 cycle_phase(u8 value)
{
    return value % 30U;
}

void func_0016E548(float matrix[4][4], float x, float z, float angle)
{
    float translation[4][4], rotation[4][4];
    u8 tick;
    u32 phase;
    float spin, offset;
    tick = D_8021EF00->tick;
    tick &= 0x7F;
    spin = tick * 6.0f;
    phase = cycle_phase(tick);
    if ((u8)phase < 15)
        offset = (u8)phase * 0.4f;
    else
        offset = (29 - (u8)phase) * 0.4f;
    guTranslateF(translation, x, 0.0f, z);
    guMtxCatF(translation, matrix, matrix);
    func_00028900(rotation, angle, 0.0f, 1.0f, 0.0f);
    guMtxCatF(rotation, matrix, matrix);
    guTranslateF(translation, 0.0f, 0.0f, -offset);
    guMtxCatF(translation, matrix, matrix);
    func_00028900(rotation, spin, 0.0f, 0.0f, 1.0f);
    guMtxCatF(rotation, matrix, matrix);
    guMtxF2L(matrix, g_active_frame_buffers->matrix_slots[D_800C4BE4].matrix);
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_active_frame_buffers->matrix_slots[D_800C4BE4++].matrix - 0x80000000);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_8021F108);
}

void func_0016E790(s32 *state)
{
    MapUnit *unit;
    u8 selection_flags;
    u32 unit_flags;
    u8 saved_selection;
    if (D_80214A60 == 1) {
        unit = g_map_unit_ptrs[D_801F3658];
        unit->target_angle = D_801F365C / 8.0f;
        selection_flags = D_801F365D;
        D_801F0DE0.state = 0;
        D_801F0DE0.field08 = 0;
        unit_flags = unit->flags;
        D_801F3658 = -1;
        D_801F365D = selection_flags & ~1;
        unit->field_20 = 0;
        unit->flags = unit_flags | 2;
        saved_selection = ((SelectionByte *)&D_80214A63)->selection;
        unit->byte_98 = 0;
        unit->float_9c = -1.0f;
        unit->bytes_90[2] = saved_selection;
        D_801F3658 = -1;
        D_801F1074 = -1;
        *state = 0;
    } else if (D_80214A60 == 2) {
        *state = 0;
    }
}

static inline void apply_selection(MapUnit *unit, int *state)
{
    u8 selection_flags;
    u32 unit_flags;
    u8 saved_selection;

    if (D_80214A60 == 1) {
        unit->target_angle = D_801F365C / 8.0f;
        selection_flags = D_801F365D;
        D_801F0DE0.state = 0;
        D_801F0DE0.field08 = 0;
        unit_flags = unit->flags;
        D_801F3658 = -1;
        D_801F365D = selection_flags & ~1;
        unit->field_20 = 0;
        unit->flags = unit_flags | 2;
        saved_selection = ((SelectionByte *)&D_80214A63)->selection;
        unit->byte_98 = 0;
        unit->float_9c = -1.0f;
        unit->bytes_90[2] = saved_selection;
        D_801F3658 = -1;
        D_801F1074 = -1;
        *state = 0;
    } else if (D_80214A60 == 2) {
        *state = 0;
    }
}

void func_0016E868(void)
{
    int state = D_801F0E14;
    s32 phase = D_801F0E15;
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];

    if (state) {
        apply_selection(unit, &state);
        D_801F0E15 = phase;
        D_801F0E14 = state;
        return;
    }
    if (!phase) {
        u8 direction;
        int slot;

        D_801F365C = (s8)(unit->target_angle * 8.0f + 0.5f) % 8;
        bcopy(unit->pos, D_80220F10, sizeof(unit->pos));
        direction = D_801F365C;
        D_8021EF04 = 1;
        D_8021EF06 = direction;
        D_80220F10[1] += 0.6f;
        slot = func_0000735C(0xC000, func_0016D6A4, 10, 10, 20, 20, 200);
        phase = 1;
        g_state_slot_records[slot].unk88 = direction;
        g_state_slot_records[slot].slotsB[0] = D_80220F10;
    }

    if (D_8021EF04 == 0) {
        D_801F365C = D_8021EF06;
        phase = 0;
        if (D_8021EF05 == 0) {
            if (!(unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER)) {
                if (func_0012DA10(unit) && unit->unit_kind != 7) {
                    func_0010746C(unit);
                    unit->flags &= ~MAP_UNIT_FLAG_HAS_DEST;
                    stage_map_clear_selected_unit_route(0);
                    {
                        u32 flag_word;
                        u8 selection;

                        unit->target_angle = D_801F365C / 8.0f;
                        selection = D_801F365D;
                        D_801F0DE0.state = 0;
                        D_801F0DE0.field08 = 0;
                        D_801F3658 = -1;
                        D_801F365D = selection & ~1;
                        flag_word = unit->flags;
                        unit->field_20 = 0;
                        unit->flags = flag_word | 2;
                    }
                } else {
                    goto clear_flags;
                }
            } else {
                func_0010746C(unit);
clear_flags:
                {
                    u32 cleared_flags;
                    u8 pending;

                    unit->target_angle = D_801F365C / 8.0f;
                    pending = D_801F365D;
                    D_801F0DE0.state = 0;
                    D_801F0DE0.field08 = 0;
                    unit->flags |= 2;
                    D_801F3658 = -1;
                    cleared_flags = unit->flags & ~MAP_UNIT_FLAG_HAS_DEST;
                    D_801F365D = pending & ~1;
                    unit->field_20 = 0;
                    D_801F3658 = -1;
                    D_801F1074 = -1;
                    unit->flags = cleared_flags;
                }
            }
        } else if (D_8021EF05 == 255) {
            D_801F0DE0.state = 4;
            if (unit->flags & MAP_UNIT_FLAG_LEGION_FOLLOWER) {
                int selected = D_801F1074;
                D_801F1074 = -1;
                D_801F3658 = selected;
            }
            D_801F0FE1 = map_unit_get_command_menu_mode(g_map_unit_ptrs[D_801F3658]);
            D_801F0FDF = 1;
            D_801F0FE0 = 1;
        }
    }

    D_801F0E15 = phase;
    D_801F0E14 = state;
}

static const double D_80220E18 = 57.3;
static const double sQuarterTurnDegrees = 90.0;
static const double D_80220E28 = 10.0;
static const double D_80220E30 = 0.0174;
