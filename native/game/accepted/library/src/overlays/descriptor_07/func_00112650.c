#include "game/combat_draw_commands.h"
#include "game/texture_load_calls.h"
#include "game/map_unit.h"

typedef struct {
    unsigned char pad[0x20];
    unsigned char point_count;
    unsigned char pad21[3];
    int first_point;
    float points[3][3];
} PointUnit;

extern int D_801F3658, D_801F0DE0, D_801F36C4[];
extern unsigned char D_801F3600;
extern float D_801F3664[];
extern void *D_8018F58C;
extern unsigned D_801E9010, D_801E9148;
extern int D_801E914C[];
void func_000f6b10(void *, float *, float *, float *);
int func_8007913C(float, float, float);
void func_0004cb6c(int, int, int, int, int, int, int);

#define DRAW_MARKER(ordinal) { \
    frame = D_801E9010; \
    bounded = frame < D_801E9148 ? D_801E9010 : 0; \
    tile = D_801E914C[bounded]; \
    func_000E4BE0(0x0218E9B4, 0, tile); \
    if (25.0f <= height) { \
        COMBAT_DRAW_PAIR(0xEE000000, 0x00110000); \
    } else { \
        COMBAT_DRAW_PAIR(0xEE000000, (unsigned)func_8007913C(point[0], point[1], point[2] + 0.5f) << 16); \
    } \
    func_0004cb6c(x, y - 16.0f, x + 15.0f, y + 15.0f - 16.0f, 0, 0, 0); \
    if ((ordinal) == 0) tile = 0; \
    else if ((ordinal) == 1) tile = 7; \
    else if ((ordinal) == 2) tile = 15; \
    func_000E4BE0(0x0218E9B4, 0, 35); \
    func_0004cb6c(x + 8.0f, y - 16.0f, x + 7.0f + 8.0f, y + 7.0f - 16.0f, 0, tile, 0); \
}

void func_00112650(int selector, float height)
{
    int tile;
    unsigned frame, bounded;
    float point[3], x, y;
    int index, ordinal;
    PointUnit *unit;

    COMBAT_DRAW_PAIR(0xD9FFFFFF, 5);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504A50);
    COMBAT_DRAW_PAIR(0xE2001D00, 4);
    unit = (PointUnit *)g_map_unit_ptrs[D_801F3658];
    if (D_801F0DE0 != 42) {
        for (index = 0; index < 3; index++) {
            if (D_801F36C4[index] == -1)
                continue;
            if (D_801F3600 && unit->point_count == index + 1) {
                point[0] = D_801F3664[0];
                point[1] = D_801F3664[1];
                point[2] = D_801F3664[2];
            } else {
                point[0] = unit->points[index][0];
                point[1] = unit->points[index][1];
                point[2] = unit->points[index][2];
            }
            func_000f6b10(D_8018F58C, point, &x, &y);
            DRAW_MARKER(index);
        }
    } else {
        ordinal = 0;
        for (index = unit->first_point - 1; index < unit->point_count; index++) {
            point[0] = unit->points[index][0];
            point[1] = unit->points[index][1];
            point[2] = unit->points[index][2];
            func_000f6b10(D_8018F58C, point, &x, &y);
            DRAW_MARKER(ordinal);
            ordinal++;
        }
    }
}
