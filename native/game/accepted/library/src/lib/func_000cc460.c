#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/combat_draw.h"

extern CombatDrawVertex D_801EF800[];

float func_00020bf0(float angle);
float sinf(float angle);

#define MENU_VERTICES (*(CombatDrawVertex **)(g_army_org_workspace + 0x1ED0))

static inline void set_corner(s32 offset, s32 corner, CombatDrawVertex *vertices, float radians, float radius)
{
    vertices[corner].x = (s16)(s32)(100.0f - func_00020bf0(radians) * radius);
    vertices = (CombatDrawVertex *)(offset + (u32)MENU_VERTICES);
    vertices[corner].y = (s16)(s32)(sinf(radians) * radius + 69.0f);
}

void func_000cc460(void)
{
    s32 vertex, group;
    float degrees;
    s32 offset;
    double pi;
    float radius, turn, adjustment;

    for (vertex = 0; vertex < 21; vertex++) {
        if (vertex == 0) {
            group = 5;
        } else if (vertex == 7) {
            group = 0;
        } else if (vertex == 14) {
            group = 4;
        } else {
            group = vertex / 7 + 1;
        }
        memcpy(&D_801EF800[group], &MENU_VERTICES[vertex], sizeof(CombatDrawVertex));
    }
    for (; vertex < 33; vertex++) {
        memcpy(&D_801EF800[6], &MENU_VERTICES[vertex], sizeof(CombatDrawVertex));
    }
    group = 0;

    for (vertex = 21; vertex < 33; vertex += 4) {
        radius = 24.0f;
        turn = 180.0f;
        adjustment = 2.0f;
        pi = 3.141592;
        offset = vertex * sizeof(CombatDrawVertex);
        degrees = group * 60.0f + 90.0f;
        set_corner(offset, 0, (CombatDrawVertex *)(offset + (u32)MENU_VERTICES), ((degrees - adjustment) / turn) * pi, radius);
        set_corner(offset, 1, (CombatDrawVertex *)(offset + (u32)MENU_VERTICES), ((degrees + adjustment) / turn) * pi, radius);
        degrees += turn;
        set_corner(offset, 2, (CombatDrawVertex *)(offset + (u32)MENU_VERTICES), ((degrees - adjustment) / turn) * pi, radius);
        set_corner(offset, 3, (CombatDrawVertex *)(offset + (u32)MENU_VERTICES), ((degrees + adjustment) / turn) * pi, radius);
        group++;
    }
}
