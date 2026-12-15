/*
 * Build textured strips between adjacent radial lines. Generate local or
 * projected coordinates and adjust texture bounds per quad with func_00265014.
 */
#include "game/effect_setup_lists.h"
#include "game/dispatch_view.h"
#include "game/effect_geometry_e05_internal.h"
#include "game/effect_math_e04.h"

extern s32 D_80220324[];
extern u8 D_80220320[];
extern CombatDrawVertex *D_80197178;
extern const double D_80220B70;
extern const double D_80220B78;
extern u16 D_802203F8[];
extern u16 D_80220E70[15];
extern const double D_80220B80;
extern const double D_80220B88;
extern float D_80220E90[4][4];
extern u16 D_80220400[];
extern float D_80220E20[4][4];
extern float D_801D06FC;

void func_00264fc0(E05Header *input, E05Descriptor *output)
{
    if (input->value_00 == 0x36) {
        if (input->value_01 == 0x34) {
            output->data_00 = input + 1;
            output->value_04 = input->value_04;
            output->value_06 = input->value_06;
            output->value_08 = input->value_02;
            output->value_0A = input->value_03;
            return;
        }
    }
    for (;;) {
    }
}

static inline void order_coordinates(u16 *workspace)
{
    s32 pair_index;
    for (pair_index = 0; pair_index < 10;) {
        s32 first_index = D_80220324[pair_index++];
        s32 second_index = D_80220324[pair_index++];
        if (workspace[second_index] < workspace[first_index]) {
            u16 value = workspace[second_index];
            workspace[second_index] = workspace[first_index];
            workspace[first_index] = value;
        }
    }
}

#define F COMBAT_DRAW_FIELD

#define PAIR COMBAT_DRAW_PAIR

#define COORD(x, y, prefix) ((prefix) | F((u32)(x) << 2, 12, 12) | F((u32)(y) << 2, 0, 12))

#define LINE(x0, x1, size) (F((((x1) - (x0) + 1) * D_80220320[(size)] + 7) >> 3, 9, 9))

#define TYPE(prefix, format, size) ((prefix) | F((format), 21, 3) | F((size), 19, 2))

void func_00265014(E05Descriptor *descriptor, E05TextureVertex16 *vertices, s32 first)
{
    u16 values[4];
    u16 x0, x1, y0, y1;
    s32 i;

    for (i = 0; i < 4; i++) {
        values[i] = vertices[i].value_08;
    }
    order_coordinates(values);
    x0 = values[0];
    x1 = values[3];
    for (i = 0; i < 4; i++) {
        vertices[i].value_08 = ((u32)vertices[i].value_08 - x0) << 6;
    }

    for (i = 0; i < 4; i++) {
        values[i] = vertices[i].value_0A;
    }
    order_coordinates(values);
    y0 = values[0];
    y1 = values[3];
    for (i = 0; i < 4; i++) {
        vertices[i].value_0A = ((u32)vertices[i].value_0A - y0) << 6;
    }

    PAIR(TYPE(0xFD000000, descriptor->value_08, descriptor->value_0A) | ((descriptor->value_04 - 1) & 0xFFF), (u32)descriptor->data_00);
    PAIR(TYPE(0xF5000000, descriptor->value_08, descriptor->value_0A) | LINE(x0, x1, descriptor->value_0A), 0x07080200);
    PAIR(0xE6000000, 0);
    PAIR(COORD(x0, y0, 0xF4000000), COORD(x1, y1, 0x07000000));
    PAIR(0xE7000000, 0);
    PAIR(TYPE(0xF5000000, descriptor->value_08, descriptor->value_0A) | LINE(x0, x1, descriptor->value_0A), 0x00080200);
    PAIR(0xF2000000, COORD(x1 - x0, y1 - y0, 0));
    /* KMC schedules the final packet differently if its opcode comes first. */
    PAIR(F((u32)first << 1, 16, 8) | F((u32)(first + 1) << 1, 8, 8) | F((u32)(first + 2) << 1, 0, 8) | 0x06000000,
         F((u32)first << 1, 16, 8) | F((u32)(first + 2) << 1, 8, 8) | F((u32)(first + 3) << 1, 0, 8));
}

#undef TYPE
#undef LINE
#undef COORD
#undef PAIR
#undef F

void func_002653d8(E05Descriptor *descriptor, E05Point8U16 *first,
                  E05Point8U16 *second, s32 count)
{
    struct {
        E05Point8U16 *points[4];
        CombatDrawVertex *cursor;
    } work;
    s32 i, j;

    /* Keeping the cursor with the point workspace retains its local home. */
    work.cursor = D_80197178;

    /* Evaluate the bound before incrementing i: KMC then hoists count - 1. */
    for (i = -1; count - 1 > ++i;) {
        s32 point;

        work.points[0] = second;
        work.points[1] = second + 1;
        work.points[2] = first + 1;
        work.points[3] = first;
        for (point = 0; point < 4; point++) {
            D_80197178->x = work.points[point]->value_00;
            D_80197178->y = work.points[point]->value_02;
            D_80197178->field_04 = 0;
            D_80197178->field_06 = 0;
            D_80197178->u = work.points[point]->value_04;
            D_80197178->v = work.points[point]->value_06;
            D_80197178->field_0C[0] = 0;
            D_80197178->field_0C[1] = 0;
            D_80197178->field_0C[2] = 0;
            D_80197178->field_0C[3] = 255;
            D_80197178++;
        }
        first++;
        second++;
    }
    count = (count - 1) * 4;
    while (count >= 4) {
        CombatDrawVertex *chunk;
        CombatDrawVertex *start;

        i = 32;
        if (count < 32) i = count;
        count -= i;
        start = work.cursor;
        COMBAT_DRAW_PAIR(0x01000000 | COMBAT_DRAW_FIELD(i, 12, 8) |
                         COMBAT_DRAW_FIELD(i, 1, 7), (u32)start);
        /* Snapshot the batch address before giving the call loop its cursor. */
        for (j = 0, chunk = start; j < i; j += 4, chunk += 4) {
            func_00265014(descriptor, (E05TextureVertex16 *)chunk, j);
        }
        work.cursor = chunk;
    }
}

void func_002655a0(E05Descriptor *descriptor, E05Point16U16 *first,
                  E05Point16U16 *second, s32 count, s32 emit_field)
{
    E05Point16U16 *points[4];
    CombatDrawVertex *cursor = D_80197178;
    s32 i, j, ordinal;

    for (i = -1; count - 1 > ++i;) {
        s32 point;

        points[0] = &second[i];
        points[1] = &second[i + 1];
        points[2] = &first[i + 1];
        points[3] = &first[i];
        for (point = 0; point < 4; point++) {
            D_80197178->x = points[point]->value_00;
            D_80197178->y = points[point]->value_02;
            D_80197178->field_04 = 0;
            D_80197178->field_06 = 0;
            D_80197178->u = points[point]->value_04;
            D_80197178->v = points[point]->value_06;
            D_80197178->field_0C[0] = 0;
            D_80197178->field_0C[1] = 0;
            D_80197178->field_0C[2] = 0;
            D_80197178->field_0C[3] = 255;
            D_80197178++;
        }
    }
    count = (count - 1) * 4;
    ordinal = 0;
    while (count >= 4) {
        i = 32;
        if (count < 32) i = count;
        count -= i;
        COMBAT_DRAW_PAIR(0x01000000 | COMBAT_DRAW_FIELD(i, 12, 8) |
                         COMBAT_DRAW_FIELD(i, 1, 7), (u32)cursor);
        for (j = 0; j < i; j += 4) {
            if (emit_field) {
                COMBAT_DRAW_PAIR(0xEE000000, first[ordinal++].value_0A << 16);
            }
            func_00265014(descriptor, (E05TextureVertex16 *)cursor, j);
            cursor += 4;
        }
        ordinal++;
    }
}

void func_002657d0(E05Geometry2657D0 *geometry, float angle, s32 step, E05Point8S16 *points)
{
    float radians = (double)angle * D_80220B70 / D_80220B78;
    E05Point8S16 *cursor = points;
    s16 i = 0, done = 0;

    do {
        s16 distance = step * i;
        float value;
        if (distance >= geometry->value_44) {
            done = 1;
            distance = geometry->value_44;
        }
        value = distance;
        cursor->x = (s32)(value * func_00020bf0(radians));
        cursor->y = (s32)(value * sinf(radians));
        cursor->value_04 = cursor->x + geometry->value_4A;
        {
            s16 y = cursor->y;
            cursor->value_06 = geometry->value_4C - y;
        }
        cursor++;
        i++;
    } while (!done);
    {
        float scale = (float)(geometry->value_44 - geometry->value_42) /
                      (float)geometry->value_44;
        s16 count = i - 1;
        s16 x = points[count].x;
        s16 y = points[count].y;

        cursor = points;
        for (done = 0; done < count; done++, cursor++) {
            cursor->x = (s32)((cursor->x - x) * scale + (float)x);
            cursor->y = (s32)((cursor->y - y) * scale + (float)y);
        }
    }
}

void func_00265a28(E05Geometry265A28 *geometry)
{
    E05Point8S16 points[2][128];
    E05Point8S16 *buffers[2];
    s32 count;

    if (geometry->value_44 <= 0) return;
    if (geometry->value_46 > 128) return;
    if (geometry->value_48 > 2) return;
    count = geometry->value_44 / D_802203F8[geometry->descriptor.value_0A] + 1;
    count += geometry->value_44 % D_802203F8[geometry->descriptor.value_0A] != 0;
    if (count >= 128) return;

    guMtxF2L((float (*)[4])geometry, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    D_801969B0++;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80220350);
    COMBAT_DRAW_PAIR(0xFA000000, COMBAT_DRAW_FIELD(D_80220E70[0], 24, 8) |
                     COMBAT_DRAW_FIELD(D_80220E70[1], 16, 8) |
                     COMBAT_DRAW_FIELD(D_80220E70[2], 8, 8) | 255);
    if (geometry->value_42 > 0) {
        s32 done;
        float angle;
        s32 step;
        s32 current;
        float angle_step;

        buffers[0] = points[0];
        buffers[1] = points[1];
        angle = 0.0f;
        step = D_802203F8[geometry->descriptor.value_0A];
        func_002657d0((E05Geometry2657D0 *)geometry, angle, step, buffers[0]);
        done = 0;
        current = 0;
        angle_step = 360.0f / geometry->value_46;
        do {
            s32 next;

            angle += angle_step;
            if (angle >= 360.0f) {
                angle = 0.0f;
                done = 1;
            }
            next = current ^ 1;
            func_002657d0((E05Geometry2657D0 *)geometry, angle, step, buffers[next]);
            func_002653d8(&geometry->descriptor, (E05Point8U16 *)buffers[current], (E05Point8U16 *)buffers[next], count);
            current = next;
        } while (!done);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 64);
}

s32 func_00265cd0(void *argument)
{
    func_00265a28((struct E05Geometry265A28 *)((u8 *)argument + 0x18));
    return 0;
}

s32 func_00265cf0(void *argument)
{
    func_00265a28((struct E05Geometry265A28 *)((u8 *)argument + 0x14));
    return 0;
}

void func_00265d10(E05Geometry265D10 *geometry, float angle, s32 step,
                  E05FloatPoint16 *points, float origin_x, float origin_y, void *matrix)
{
    E05PackedPoint16 packed;
    float projected[4];
    E05FloatPoint16 *cursor;
    s16 i, done;

    bzero(&packed, sizeof(packed));
    angle = (double)angle * D_80220B80 / D_80220B88;
    cursor = points;
    i = 0;
    done = 0;
    do {
        s16 distance = step * i;
        float value;

        if (distance >= geometry->value_44) {
            done = 1;
            distance = geometry->value_44;
        }
        value = distance;
        cursor->x = value * func_00020bf0(angle);
        cursor->y = value * sinf(angle);
        cursor->z = 0.0f;
        i++;
        cursor++;
    } while (!done);
    {
        float scale = (float)(geometry->value_44 - geometry->value_42) /
                      (float)geometry->value_44;
        s16 count = i;
        float x = points[count - 1].x;
        float y = points[count - 1].y;
        float z = points[count - 1].z;

        cursor = points;
        for (done = 0; done < count; done++, cursor++) {
            s32 coordinate;

            mtx_apply_vec3(matrix, cursor->x, cursor->y, cursor->z,
                         &projected[0], &projected[1], &projected[2]);
            func_002638D0(projected[0], projected[1], projected[2],
                          &projected[0], &projected[1]);
            coordinate = projected[0] + geometry->value_4A;
            if (coordinate < 0) coordinate = 0;
            if (coordinate >= geometry->width) coordinate = geometry->width - 1;
            packed.value_04 = coordinate;
            coordinate = -projected[1] + geometry->value_4C;
            if (coordinate < 0) coordinate = 0;
            if (coordinate >= geometry->height) coordinate = geometry->height - 1;
            packed.value_06 = coordinate;

            cursor->x = (cursor->x - x) * scale + x;
            cursor->y = (cursor->y - y) * scale + y;
            cursor->z = (cursor->z - z) * scale + z;
            mtx_apply_vec3(matrix, cursor->x, cursor->y, cursor->z,
                         &projected[0], &projected[1], &projected[2]);
            projected[3] = 1.0f;
            if (geometry->value_4E) {
                func_0025F620(D_80220E90, projected, cursor);
                packed.value_08 = cursor->z / cursor->w * 16352.0f + 16352.0f;
            }
            func_002638D0(projected[0], projected[1], projected[2],
                          &projected[0], &projected[1]);
            packed.x = projected[0] - origin_x;
            packed.y = projected[1] - origin_y;
            bcopy(&packed, cursor, sizeof(packed));
        }
    }
}

void func_002660d0(E05Geometry2660D0 *geometry)
{
    E05FloatPoint16 points[2][128];
    float matrix[4][4];
    float origin[2];
    E05FloatPoint16 *buffers[2];
    s32 count;
    float angle;

    if (geometry->value_44 <= 0) return;
    if (geometry->value_46 > 128) return;
    if (geometry->value_48 > 2) return;
    if (geometry->descriptor.value_04 < 320) return;
    if (geometry->descriptor.value_06 < 240) return;
    count = geometry->value_44 / D_80220400[geometry->descriptor.value_0A] + 1;
    count += geometry->value_44 % D_80220400[geometry->descriptor.value_0A] != 0;
    if (count >= 128) return;

    if (geometry->value_4E) {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_802203A0);
    } else {
        COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80220350);
    }
    COMBAT_DRAW_PAIR(0xFA000000, COMBAT_DRAW_FIELD(D_80220E70[0], 24, 8) |
                     COMBAT_DRAW_FIELD(D_80220E70[1], 16, 8) |
                     COMBAT_DRAW_FIELD(D_80220E70[2], 8, 8) | 255);
    guScaleF(matrix, D_801D06FC, D_801D06FC, D_801D06FC);
    guMtxCatF(matrix, D_80220E20, matrix);
    guMtxCatF((float (*)[4])geometry, matrix, matrix);
    func_002638D0(matrix[3][0], matrix[3][1], matrix[3][2], &origin[0], &origin[1]);
    func_80098C20(D_801969B0, origin[0], origin[1], 0.0f);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    D_801969B0++;
    if (geometry->value_42 > 0) {
        s32 step;
        s32 done, current;
        float angle_step;

        buffers[0] = points[0];
        buffers[1] = points[1];
        step = D_80220400[geometry->descriptor.value_0A];
        angle = 0.0f;
        func_00265d10((E05Geometry265D10 *)geometry, angle, step, points[0], origin[0], origin[1], matrix);
        done = 0;
        current = 0;
        angle_step = 360.0f / geometry->value_46;
        do {
            s32 next;

            angle += angle_step;
            if (angle >= 360.0f) {
                angle = 0.0f;
                done = 1;
            }
            next = current ^ 1;
            func_00265d10((E05Geometry265D10 *)geometry, angle, step, buffers[next], origin[0], origin[1], matrix);
            func_002655a0(&geometry->descriptor, (E05Point16U16 *)buffers[current], (E05Point16U16 *)buffers[next], count,
                          geometry->value_4E);
            current = next;
        } while (!done);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 64);
}

s32 func_00266484(void *argument)
{
    func_002660d0((struct E05Geometry2660D0 *)((u8 *)argument + 0x14));
    return 0;
}
