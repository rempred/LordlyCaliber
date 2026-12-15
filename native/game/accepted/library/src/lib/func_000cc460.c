/*
 * Initialize the 33 vertices shared by the army class menus.
 * Copy color templates from D_801EF800 and position three chart axes
 * around (100, 69) with a radius of 24.
 */
#include "common/bcopy.h"
#include "game/army_org.h"
#include "game/combat_draw.h"

extern const CombatDrawVertex D_801EF800[];

float func_00020bf0(float angle);
float sinf(float angle);

typedef struct {
    u8 pad_0000[0x1ED0];
    CombatDrawVertex *vertices;
} ClassChart;

#define CHART ((ClassChart *)g_army_org_workspace)

/* KMC adds the byte displacement first on each reload of the chart. */
static inline CombatDrawVertex *chart_group(s32 offset)
{
    return (CombatDrawVertex *)(offset + (u32)CHART->vertices);
}

static inline void set_corner(s32 offset, s32 corner, CombatDrawVertex *vertices, float radians, float radius)
{
    vertices[corner].x = (s16)(s32)(100.0f - func_00020bf0(radians) * radius);
    vertices = chart_group(offset);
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
        bcopy(&D_801EF800[group], &CHART->vertices[vertex], sizeof(CombatDrawVertex));
    }
    for (; vertex < 33; vertex++) {
        bcopy(&D_801EF800[6], &CHART->vertices[vertex], sizeof(CombatDrawVertex));
    }
    group = 0;

    for (vertex = 21; vertex < 33; vertex += 4) {
        radius = 24.0f;
        turn = 180.0f;
        adjustment = 2.0f;
        pi = 3.141592;
        offset = vertex * sizeof(CombatDrawVertex);
        degrees = group * 60.0f + 90.0f;
        set_corner(offset, 0, chart_group(offset), ((degrees - adjustment) / turn) * pi, radius);
        set_corner(offset, 1, chart_group(offset), ((degrees + adjustment) / turn) * pi, radius);
        degrees += turn;
        set_corner(offset, 2, chart_group(offset), ((degrees - adjustment) / turn) * pi, radius);
        set_corner(offset, 3, chart_group(offset), ((degrees + adjustment) / turn) * pi, radius);
        group++;
    }
}
