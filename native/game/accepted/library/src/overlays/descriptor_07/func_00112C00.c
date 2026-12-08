#include "game/stage_map_display.h"
#include "common/types.h"

typedef struct {
    u8 pad0[6];
    s8 dx, dy;
    float x, y;
    u8 pad10[8];
    u8 flags;
} Cursor;

extern Cursor *D_801AB850;
extern CamF63 *D_8018F58C;
extern u8 D_80196AEE[], D_801971E4[], D_801F365D, D_8018F481, D_801F0D88;
extern u8 g_scenario_resource_containers[];
extern u16 *D_801F0CA0, *D_800E8108;
extern int D_801E91C4, D_801E91C0, D_801F0DE0, D_801F3610, D_801F0DE8;
extern float D_801F0DB8, D_801F0DC0, D_801F0DBC, D_801F0DC4;

int func_801DD244(void);
int func_0005c110(int);
void func_000f6b10(void *, float *, float *, float *);

#define HELD(i) (*D_800E8108 & D_801F0CA0[i])
#define READ_AXIS(stick, axis, pos, neg) { \
    if ((u8)((stick) + 4) >= 9) { \
        D_801AB850->axis = stick; \
        D_801E91C4 = 0; \
        D_801F0D88 = 1; \
    } else if (HELD(pos)) { \
        digital = 1; \
        D_801AB850->axis = 26; \
        D_801F0D88 = 1; \
    } else if (HELD(neg)) { \
        digital = 1; \
        D_801AB850->axis = -26; \
        D_801F0D88 = 1; \
    } \
}

void func_00112C00(float speed)
{
    float point[3], projected_x, projected_y;
    float old_x, old_y, next_x, next_y;
    u8 changed;
    int digital;
    u8 use_map = func_801DD244() != 0;
    D_801F3610 = 0;
    {
        Cursor *cursor = D_801AB850;
        cursor->dx = cursor->dy = 0;
        old_x = cursor->x;
        old_y = cursor->y;
    }
    digital = 0;
    D_801F0D88 = 0;
    READ_AXIS(D_80196AEE[0], dx, 7, 6);
    READ_AXIS(D_801971E4[0], dy, 4, 5);
    if (digital) {
        if (D_801E91C4 < 10) D_801E91C4++;
    } else if (D_801E91C4 != 0) {
        D_801E91C4--;
    }
    if (HELD(7)) D_801AB850->dx = D_801E91C4 * 80 / 15;
    else if (HELD(6)) D_801AB850->dx = -(D_801E91C4 * 80 / 15);
    if (HELD(4)) D_801AB850->dy = D_801E91C4 * 80 / 15;
    else if (HELD(5)) D_801AB850->dy = -(D_801E91C4 * 80 / 15);
    if (HELD(14)) {
        if (!func_0005c110(0x24) && ((unsigned)D_801F0DE0 < 2 || D_801F0DE0 == 42)) {
            D_801F3610 = 1;
            D_801AB850->flags |= 1;
            D_801AB850->x = (D_801AB850->x * 2 + 160) / 3;
            D_801AB850->y = (D_801AB850->y * 2 + 120) / 3;
            return;
        }
    } else if (D_801E91C0 != -2) {
        D_801F0DE8 = D_801E91C0;
        D_801E91C0 = -2;
    }
    changed = 0;
    D_801AB850->flags &= ~1;
    D_801AB850->x += (float)D_801AB850->dx / 128.0f * speed;
    D_801AB850->y += (float)-D_801AB850->dy / 128.0f * speed;
    next_x = D_801AB850->x;
    next_y = D_801AB850->y;
    if (!use_map) {
        func_000f7b70(D_8018F58C, next_x, next_y, point);
    } else if (!D_801AA8A4(g_scenario_resource_containers[0x29], D_8018F58C, D_801AB850->x, D_801AB850->y, point)
            && (D_8018F481 != 0x27 || point[2] < 8.68f)) {
        D_801AB850->x = old_x;
        D_801AB850->y = old_y;
        D_801AA8A4(g_scenario_resource_containers[0x29], D_8018F58C, D_801AB850->x, D_801AB850->y, point);
    }
    if (point[0] < D_801F0DB8 || point[0] > D_801F0DC0
            || point[2] < D_801F0DBC || point[2] > D_801F0DC4) {
        int clipped_y = 0, clipped_x = 0;
        if (point[0] < D_801F0DB8) {
            point[0] = D_801F0DB8;
            clipped_x = 1;
        } else if (point[0] > D_801F0DC0) {
            point[0] = D_801F0DC0;
            clipped_x = 1;
        }
        if (point[2] < D_801F0DBC) {
            point[2] = D_801F0DBC;
            clipped_y = 1;
        } else if (point[2] > D_801F0DC4) {
            point[2] = D_801F0DC4;
            clipped_y = 1;
        }
        func_000f6b10(D_8018F58C, point, &projected_x, &projected_y);
        if (clipped_x) D_801AB850->x = projected_x;
        if (clipped_y) D_801AB850->y = projected_y;
    }
    if (D_801AB850->x < 40.0f) D_801AB850->x = 40.0f;
    else if (D_801AB850->x > 280.0f) D_801AB850->x = 280.0f;
    if (D_801AB850->y < 30.0f) D_801AB850->y = 30.0f;
    else if (D_801AB850->y > 210.0f) D_801AB850->y = 210.0f;
    if (D_801AB850->x != next_x) changed |= 1;
    if (D_801AB850->y != next_y) changed |= 2;
    if (!changed) {
        D_801AB850->dx = 0;
        D_801AB850->dy = 0;
    } else if (D_801F0D88) {
        D_801F3610 = 1;
    }
    if (D_801F0DE8 == -1 || (D_801F365D & 1)) {
        D_801AB850->x = old_x;
        D_801AB850->y = old_y;
        D_801AB850->dx = D_801AB850->dy = 0;
    }
    D_801AB850->flags |= 2;
}
