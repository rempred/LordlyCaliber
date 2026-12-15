/*
 * Build colored triangle fans on a selected plane
 * or project them to the screen. func_002664b0 closes
 * the rim and batches the vertices around a shared center.
 */
#include "common/bcopy.h"
#include "game/dispatch_view.h"
#include "game/effect_geometry_e05_internal.h"
#include "game/effect_setup_lists.h"

extern CombatDrawVertex *D_80197178;
extern float D_80220E20[4][4];
extern float D_801D06FC;

void func_002664b0(E05Point6U16 *first, E05Point6U16 *points, s32 count, s32 plane)
{
    CombatDrawVertex *cursor;
    s32 i, index;

    switch (plane) {
    case 0:
        D_80197178->x = first->x;
        D_80197178->y = first->y;
        D_80197178->field_04 = 0;
        break;
    case 1:
        D_80197178->x = first->x;
        D_80197178->y = 0;
        D_80197178->field_04 = first->y;
        break;
    case 2:
        D_80197178->x = 0;
        D_80197178->y = first->y;
        D_80197178->field_04 = first->x;
        break;
    default:
        for (;;) {}
    }
    D_80197178->u = 0;
    D_80197178->v = 0;
    D_80197178->field_0C[0] = 0;
    D_80197178->field_0C[1] = 0;
    D_80197178->field_0C[2] = 0;
    D_80197178->field_0C[3] = first->value_04;
    COMBAT_DRAW_PAIR(0x01001002, (u32)D_80197178);
    cursor = ++D_80197178;

    for (i = 0; i <= count; i++) {
        E05Point6U16 *point;

        index = i < count ? i : 0;
        /* Integer byte-address addition retains offset-before-base operand
         * order in the pinned compiler; typed pointer addition swaps it. */
        point = (E05Point6U16 *)((u32)(index * sizeof(*points)) + (u32)points);

        switch (plane) {
        case 0:
            D_80197178->x = point->x;
            D_80197178->y = point->y;
            D_80197178->field_04 = 0;
            break;
        case 1:
            D_80197178->x = point->x;
            D_80197178->y = 0;
            D_80197178->field_04 = point->y;
            break;
        case 2:
            D_80197178->x = 0;
            D_80197178->y = point->y;
            D_80197178->field_04 = point->x;
            break;
        default:
            for (;;) {}
        }
        D_80197178->u = 0;
        D_80197178->v = 0;
        D_80197178->field_0C[0] = 0;
        D_80197178->field_0C[1] = 0;
        D_80197178->field_0C[2] = 0;
        D_80197178->field_0C[3] = point->value_04;
        D_80197178++;
    }
    count++;
    while (count >= 2) {
        s32 nextCount;
        CombatDrawCommand *command;

        i = count;
        if (count >= 30) i = 30;
        /* Keep the command load ahead of the explicit next-count phase. */
        command = g_display_list_cursor++;
        nextCount = count + 1;
        count = nextCount - i;
        index = i;
        command->first = 0x01000000 | COMBAT_DRAW_FIELD(index, 12, 8) |
                         COMBAT_DRAW_FIELD(index + 1, 1, 7);
        command->second = (u32)cursor;
        cursor += i - 1;
        while (index >= 2) {
            /* Both indices remain live while their triangle fields are built. */
            s32 nextIndex = index - 1;

            COMBAT_DRAW_PAIR((((u32)nextIndex << 9) & 0xFE00) |
                             COMBAT_DRAW_FIELD(index * 2, 0, 8) | 0x05000000, 0);
            index = nextIndex;
        }
    }
}

void func_002667c0(E05Object2667C0 *object)
{
    E05Point6S16 points[128];

    if (object->value_4A > 128) return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80220410);
    guMtxF2L((float (*)[4])object, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    COMBAT_DRAW_PAIR(0xFA000000, (object->color[0] << 24) |
                     (object->color[1] << 16) | (object->color[2] << 8) |
                     object->color[3]);
    if (object->mode_44 == 0) {
        float angle = 0.0f;
        float radius = object->value_48;
        float step = 360.0f / object->value_4A;
        E05Point6S16 *cursor = points;
        float radiansPerDegree = 0.017453292f;
        s32 i = 0;

        do {
            float radians = angle * radiansPerDegree;

            cursor->x = (s32)(radius * func_00020bf0(radians));
            cursor->y = (s32)(radius * sinf(radians));
            cursor->value_04 = 255;
            i++;
            cursor++;
            angle += step;
        } while (angle < 360.0f);
        func_002664b0((E05Point6U16 *)&D_80220460, (E05Point6U16 *)points, i, object->plane_46);
    }
    COMBAT_DRAW_PAIR(0xD8380002, 64);
    D_801969B0++;
}

s32 func_002669F0(u8 *object)
{
    func_002667c0((E05Object2667C0 *)(object + 0x18));
    return 0;
}

s32 func_00266A10(u8 *object)
{
    func_002667c0((E05Object2667C0 *)(object + 0x14));
    return 0;
}

void func_00266A30(E05Object2667C0 *object)
{
    E05Point6S16 points[128];
    float matrix[4][4];
    float origin[2];
    float projected[3];

    if (object->value_4A > 128) return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80220410);
    COMBAT_DRAW_PAIR(0xFA000000, (object->color[0] << 24) |
                     (object->color[1] << 16) | (object->color[2] << 8) |
                     object->color[3]);
    if (object->mode_44 == 0) {
        E05Point6S16 *cursor;
        float radiansPerDegree;
        float angle, radius, step;
        s32 i, count;

        guScaleF(matrix, D_801D06FC, D_801D06FC, D_801D06FC);
        cursor = points;
        guMtxCatF((float (*)[4])object, matrix, matrix);
        guMtxCatF(matrix, D_80220E20, matrix);
        radiansPerDegree = 0.017453292f;
        func_002638D0(matrix[3][0], matrix[3][1], matrix[3][2], &origin[0], &origin[1]);
        i = 0;
        func_80098C20(D_801969B0, origin[0], origin[1], 0.0f);
        COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
        angle = 0.0f;
        step = 360.0f / object->value_4A;
        radius = object->value_48;
        do {
            float radians = angle * radiansPerDegree;

            cursor->x = (s32)(radius * func_00020bf0(radians));
            cursor->y = (s32)(radius * sinf(radians));
            cursor->value_04 = 255;
            i++;
            cursor++;
            angle += step;
        } while (angle < 360.0f);
        count = i;
        {
            s32 j;
            E05Point6S16 *point;

            for (j = 0, point = points; j < count; point++) {
                float x, y;

                mtx_apply_vec3(matrix, point->x, point->y, 0.0f,
                             &projected[0], &projected[1], &projected[2]);
                func_002638D0(projected[0], projected[1], projected[2],
                              &projected[0], &projected[1]);
                x = projected[0] - origin[0];
                y = projected[1] - origin[1];
                j++;
                /* Direct s16 conversion preserves the pinned compiler's
                 * temporary allocation; an intermediate s32 changes it. */
                point->x = (s16)x;
                point->y = (s16)y;
            }
        }
        func_002664b0((E05Point6U16 *)&D_80220468, (E05Point6U16 *)points, count, object->plane_46);
        COMBAT_DRAW_PAIR(0xD8380002, 64);
        D_801969B0++;
    }
}

s32 func_00266DB0(u8 *object)
{
    func_00266A30((E05Object2667C0 *)(object + 0x14));
    return 0;
}

void func_00266DD0(E05Object266DD0 *object)
{
    E05Point6S16 center;
    E05Point6S16 points[128];
    E05Point6S16 *cursor = points;
    float radiansPerDegree;
    float angle, radius, step;
    s32 i, count;

    if (object->value_4A > 128) return;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80220470);
    COMBAT_DRAW_PAIR(0xFA000000, (object->color[0] << 24) |
                     (object->color[1] << 16) | (object->color[2] << 8));
    guMtxF2L((float (*)[4])object, D_801969B0);
    radiansPerDegree = 0.017453292f;
    i = 0;
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    center.y = 0;
    center.x = 0;
    center.value_04 = object->value_44;
    angle = 0.0f;
    radius = object->value_48;
    step = 360.0f / object->value_4A;
    do {
        float radians = angle * radiansPerDegree;

        cursor->x = (s32)(radius * func_00020bf0(radians));
        cursor->y = (s32)(radius * sinf(radians));
        cursor->value_04 = 255;
        i++;
        cursor++;
        angle += step;
    } while (angle < 360.0f);
    count = i;
    {
        s32 j;
        for (j = 0; j < count; j++) {
            points[j].value_04 = object->color[3];
        }
    }
    func_002664b0((E05Point6U16 *)&center, (E05Point6U16 *)points, count, object->plane_46);
    COMBAT_DRAW_PAIR(0xD8380002, 64);
    D_801969B0++;
}

s32 func_00267018(u8 *object)
{
    func_00266DD0((E05Object266DD0 *)(object + 0x18));
    return 0;
}

s32 func_00267038(E05Object267038 *object)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_802204C0);
    guMtxF2L((float (*)[4])&object->unknown_00[0x14], D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)object->value_54);
    COMBAT_DRAW_PAIR(0xD8380002, 64);
    D_801969B0++;
    return 0;
}

void func_00267108(E05Object267108 *object)
{
    s32 vertical, horizontal, mode, shade, i;
    CombatDrawVertex *start;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80220520);
    guMtxF2L((float (*)[4])object, D_801969B0);
    COMBAT_DRAW_PAIR(0xDA380000, (u32)D_801969B0);
    COMBAT_DRAW_PAIR(0xFA000000, (u32)(object->value_40 * 255.0f) & 255);
    vertical = object->value_44;
    horizontal = object->value_46;
    start = D_80197178;
    shade = 255;
    mode = object->value_48;
    for (i = 0; i < 3; i++) {
        s32 x, z;

        if (i == 0) x = 0;
        else if (i == 1) x = horizontal;
        else x = -horizontal;
        bzero(D_80197178, 16);
        switch (mode) {
        case 0:
            if (i == 0) z = vertical;
            else z = -vertical;
            break;
        case 1:
            if (i == 0) {
                z = 0;
                shade = 128;
            } else {
                z = vertical * 2;
                shade = 0;
            }
            break;
        case 2:
            if (i == 0) z = -2 * vertical;
            else z = 0;
            break;
        default:
            for (;;) {}
        }
        D_80197178->x = x;
        D_80197178->field_04 = z;
        D_80197178->field_0C[0] = 255;
        D_80197178->field_0C[1] = shade;
        D_80197178->field_0C[2] = shade;
        D_80197178->field_0C[3] = 255;
        D_80197178++;
    }
    COMBAT_DRAW_PAIR(0x01003006, (u32)start);
    COMBAT_DRAW_PAIR(0x05000204, 0);
    COMBAT_DRAW_PAIR(0xD8380002, 64);
    D_801969B0++;
}

s32 func_002673C4(u8 *object)
{
    func_00267108((E05Object267108 *)(object + 0x18));
    return 0;
}
