/*
 * Stage map input and camera controls. D_801AB850 points to the Cursor
 * with signed input bytes, screen position, zoom level and angular speed.
 * D_8018F58C points to the CamF63 view. D_801F3610 reports activity to the
 * controller and gates both the idle clock step and unit updates.
 *
 * Tune screen motion and world panning separately. func_00102FA0 passes
 * 32.0 for cursor speed and a table value times 8.5 for pan speed. It
 * also derives the XZ limits from the stage bounds in units of 1/256 of
 * each span. Stage 0x27 uses 37 and 218 for the X limits.
 */

#include "common/types.h"
#include "game/stage_map_camera_pointer.h"
#include "game/boot_euler_matrix.h"
#include "game/stage_map_display.h"

typedef struct {
    u8 pad00[4], level, pad05;
    s8 dx, dy;
    float x, y;
    float angle, speed;
    u8 flags, pad19[3];
    s32 counter;
    u8 field20;
} Cursor;

extern void *D_801AB850;
#define D_801AB850 ((Cursor *)D_801AB850)
extern u8 D_80196AEE[];
extern u8 D_801971E4[];
extern u8 D_801F365D;
extern u8 D_8018F481;
u8 D_801F0D88;
extern u8 g_scenario_resource_containers[];
extern u16 *D_801F0CA0;
extern u16 *D_800E8108;

extern int D_801F0DE0;
extern int D_801F3610;
extern int D_801F0DE8;
extern float D_801F0DB8;
extern float D_801F0DC0;
extern float D_801F0DBC;
extern float D_801F0DC4;
extern s8 D_801F0E13;
extern u16 D_800E8100;
extern u8 D_801F0D90;
extern float D_801F0D94;

extern float D_8018F578;
extern float D_8018F580;
extern float D_8018F584;
extern float D_8018F588;

int func_00131984(void);
int func_0005c110(int);
void func_000f6b10(void *, float *, float *, float *);

static int D_801E91C0 = -2;
static int D_801E91C4 = 0;
static float D_801E91C8[2] = { 30.0f, 74.755f };

/* Palette data loaded by the stage map drawing routines. */
u16 D_801E91D0[16] = {
    0x0400, 0xFF5D, 0xFF5F, 0x7301, 0xFF1D, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
};

u16 D_801E91F0[16] = {
    0x532B, 0xCEBD, 0xC637, 0x4457, 0xCFB5, 0xBF31, 0xAC16, 0xF6B5,
    0x8A51, 0x9293, 0xE673, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
};

u16 D_801E9210[32] = {
    0x0019, 0xE72D, 0xDEFF, 0x6D59, 0xC5DD, 0x328B, 0x131F, 0x838D,
    0x19DB, 0xF7BD, 0xDEFB, 0xBEBD, 0x4B65, 0x1AD3, 0x9CEF, 0xFFD3,
    0xEEF9, 0xA9CB, 0xA9CB, 0x894B, 0x8401, 0xC221, 0x07F1, 0xE72D,
    0x7AAD, 0xFBEB, 0x0269, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
};

u16 D_801E9250[256] = {
    0x0019, 0xE72D, 0xDEFF, 0x6D59, 0xC5DD, 0x328B, 0x131F, 0x838D,
    0x19DB, 0xF7BD, 0xDEFB, 0xBEBD, 0x4B65, 0x1AD3, 0x9CEF, 0xFFD3,
    0xEEF9, 0xA9CB, 0xA9CB, 0x894B, 0x8401, 0xC221, 0x07F1, 0x19DB,
    0x7AAD, 0xFBEB, 0x0269, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
};

u16 D_801E9450[256] = {
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0xF775, 0xF773, 0xEF73, 0xEF31, 0xEF2F, 0xEF2D,
    0xEEEB, 0xE6E9, 0xDF29, 0xDF27, 0xDEE7, 0xD6E7, 0xDEE5, 0xD6E5,
    0xD6E3, 0xCEE3, 0xD6A3, 0xCEA3, 0xCEA1, 0xC69F, 0xC65D, 0xBE1B,
    0xB5D9, 0xADD7, 0xAD99, 0xAD97, 0xA597, 0xA557, 0xA555, 0x9D55,
    0x9D15, 0x9D13, 0x7C49, 0x740D, 0x7449, 0x7409, 0x6BCB, 0x6BC7,
    0x63C7, 0x6387, 0x5B87, 0x5B09, 0x5B47, 0x5B45, 0x5345, 0x5307,
    0x5305, 0x4B05, 0x52C5, 0x4AC5, 0x4243, 0x4185, 0x1085, 0x0456,
};

u16 D_801E9650[256] = {
    0x3917, 0x30D5, 0x28D1, 0x188D, 0x1049, 0x0847, 0x8427, 0xCE75,
    0xDEF9, 0xEF7D, 0x4A9D, 0x84AD, 0x8CEF, 0xADF3, 0xCEB7, 0x07C0,
    0x1083, 0xFFFF, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001,
    0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0x0001, 0xF801,
};

const char rodata_00142A50[32] = "vtx_cnt number over : %d\n";

/* === Cursor input and bounds === */

/* HELD takes an index into the input mask table, independent of button layout. */
#define HELD(i) (*D_800E8108 & D_801F0CA0[i])
/*
 * The unsigned byte test leaves signed inputs from -4 through 4 in
 * the dead zone. A stick value outside it resets the shared ramp.
 */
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

/*
 * Move the screen cursor by (dx, negative dy) times speed / 128.
 * Retain input for panning if projection or clamping changes the
 * attempted point. A hidden or locked cursor restores the old point
 * on the ordinary movement path.
 */
void stage_map_update_cursor_input(float speed)
{
    float point[3], projected_x, projected_y;
    float old_x, old_y, next_x, next_y;
    u8 changed;
    int digital;
    u8 use_map = func_00131984() != 0;
    D_801F3610 = 0;
    {
        Cursor *cursor = D_801AB850;
        cursor->dx = cursor->dy = 0;
        old_x = cursor->x;
        old_y = cursor->y;
    }
    digital = 0;
    D_801F0D88 = 0;
    /* The positive and negative mask indices are 7 and 6 for X, 4 and 5 for Y. */
    READ_AXIS(D_80196AEE[0], dx, 7, 6);
    READ_AXIS(D_801971E4[0], dy, 4, 5);
    /* Either digital axis advances the same ramp once, up to ten. */
    if (digital) {
        if (D_801E91C4 < 10) D_801E91C4++;
    } else if (D_801E91C4 != 0) {
        D_801E91C4--;
    }
    /*
     * Held directions override even analog values on the same axis.
     * Integer division replaces the provisional 26 with up to 53.
     */
    if (HELD(7)) D_801AB850->dx = D_801E91C4 * 80 / 15;
    else if (HELD(6)) D_801AB850->dx = -(D_801E91C4 * 80 / 15);
    if (HELD(4)) D_801AB850->dy = D_801E91C4 * 80 / 15;
    else if (HELD(5)) D_801AB850->dy = -(D_801E91C4 * 80 / 15);
    /*
     * With flag 0x24 clear, states 0, 1 and 42 allow centering. Move
     * one third of the remaining distance to (160, 120) and return
     * before the projection and cursor lock checks.
     */
    if (HELD(14)) {
        if (!func_0005c110(0x24) && ((unsigned)D_801F0DE0 < 2 || D_801F0DE0 == 42)) {
            D_801F3610 = 1;
            D_801AB850->flags |= 1;
            D_801AB850->x = (D_801AB850->x * 2 + 160) / 3;
            D_801AB850->y = (D_801AB850->y * 2 + 120) / 3;
            return;
        }
    } else if (D_801E91C0 != -2) {
        /* On release restore the saved cursor state once. -2 means none. */
        D_801F0DE8 = D_801E91C0;
        D_801E91C0 = -2;
    }
    changed = 0;
    D_801AB850->flags &= ~1;
    D_801AB850->x += (float)D_801AB850->dx / 128.0f * speed;
    D_801AB850->y += (float)-D_801AB850->dy / 128.0f * speed;
    next_x = D_801AB850->x;
    next_y = D_801AB850->y;
    /*
     * The map projection retries at the previous point on failure,
     * except on stage 0x27 when the returned Z is at least 8.68.
     */
    if (!use_map) {
        func_000f7b70(D_8018F58C, next_x, next_y, point);
    } else if (!func_000f7604(g_scenario_resource_containers[0x29], D_8018F58C, D_801AB850->x, D_801AB850->y, point)
            && (D_8018F481 != 0x27 || point[2] < 8.68f)) {
        D_801AB850->x = old_x;
        D_801AB850->y = old_y;
        func_000f7604(g_scenario_resource_containers[0x29], D_8018F58C, D_801AB850->x, D_801AB850->y, point);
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
        /* Only replace screen components whose world axes were clipped. */
        func_000f6b10(D_8018F58C, point, &projected_x, &projected_y);
        if (clipped_x) D_801AB850->x = projected_x;
        if (clipped_y) D_801AB850->y = projected_y;
    }
    /* Keep the cursor inside a 40 pixel horizontal and 30 pixel vertical margin. */
    if (D_801AB850->x < 40.0f) D_801AB850->x = 40.0f;
    else if (D_801AB850->x > 280.0f) D_801AB850->x = 280.0f;
    if (D_801AB850->y < 30.0f) D_801AB850->y = 30.0f;
    else if (D_801AB850->y > 210.0f) D_801AB850->y = 210.0f;
    /*
     * Compare with the attempted position, even if it was rolled back.
     * One constrained axis is enough to retain both input deltas.
     */
    if (D_801AB850->x != next_x) changed |= 1;
    if (D_801AB850->y != next_y) changed |= 2;
    if (!changed) {
        D_801AB850->dx = 0;
        D_801AB850->dy = 0;
    } else if (D_801F0D88) {
        D_801F3610 = 1;
    }
    if (D_801F0DE8 == -1 || (D_801F365D & 1)) {
        /* The lock cancels both deltas without resetting D_801F3610 here. */
        D_801AB850->x = old_x;
        D_801AB850->y = old_y;
        D_801AB850->dx = D_801AB850->dy = 0;
    }
    D_801AB850->flags |= 2;
}

#undef HELD
#undef READ_AXIS

/* === Camera panning === */

/*
 * Pan an active view outside scripted state 2. Scale the remaining
 * input by speed / 128 in world units. Move eye and focus together,
 * preserving their separation and both Y coordinates.
 */
void stage_map_pan_camera_from_cursor(f32 speed) {
    f32 point[3];
    f32 dx;
    f32 dz;
    f32 x;
    f32 z;
    u8 use_map = func_00131984() != 0;
    if (D_801F0DE0 != 2 && D_801F3610 != 0) {
        dx = (f32)D_801AB850->dx / 128.0f * speed;
        dz = (f32)-D_801AB850->dy / 128.0f * speed;
        if (!use_map) {
            func_000f7b70(D_8018F58C, D_801AB850->x, D_801AB850->y, point);
        } else {
            func_000f7604(g_scenario_resource_containers[0x29], D_8018F58C, D_801AB850->x, D_801AB850->y, point);
        }
        /*
         * Test the projected cursor plus the proposed step against world
         * limits. On overflow use only the distance left and clear that
         * axis so the other can continue along the boundary.
         */
        x = point[0] + dx;
        z = point[2] + dz;
        if (D_801F0DB8 <= x && x <= D_801F0DC0) {
            D_8018F58C->at[0] += dx;
            D_8018F58C->eye[0] += dx;
        } else {
            if (x < D_801F0DB8) {
                x = D_801F0DB8;
            } else if (D_801F0DC0 < x) {
                x = D_801F0DC0;
            }
            D_8018F58C->at[0] += x - point[0];
            D_8018F58C->eye[0] += x - point[0];
            D_801AB850->dx = 0;
        }
        if (D_801F0DBC <= z && z <= D_801F0DC4) {
            D_8018F58C->at[2] += dz;
            D_8018F58C->eye[2] += dz;
        } else {
            if (z < D_801F0DBC) {
                z = D_801F0DBC;
            } else if (D_801F0DC4 < z) {
                z = D_801F0DC4;
            }
            D_8018F58C->at[2] += z - point[2];
            D_8018F58C->eye[2] += z - point[2];
            D_801AB850->dy = 0;
        }
    }
}

/* === Zoom and centering === */

/*
 * Advance the selected zoom angle and recompute field of view and eye
 * position. States 0, 1, 31 and 42 allow updates. State 1 skips them
 * when D_801F0E13 is 1. State 31 keeps the current level.
 */
void stage_map_update_camera_zoom(void)
{
    s32 state = D_801F0DE0;
    float target, radians, radius, horizontal_radius;
    CamF63 *camera;

    if (((state != 42) & (state != 0)) && ((state != 1) & (state != 31)))
        return;
    if (state == 1 && D_801F0E13 == 1)
        return;
    if (state != 31) {
        /* Test increase before decrease. Both inputs can act in one update. */
        if ((D_800E8100 & D_801F0CA0[12]) && D_801AB850->level < 2)
            ++D_801AB850->level;
        if ((D_800E8100 & D_801F0CA0[13]) && D_801AB850->level != 0)
            --D_801AB850->level;
    }
    D_801F0D90 = D_801AB850->level;
    /* This KMC barrier preserves level store scheduling ahead of angle load. */
    do {} while (0);
    D_801F0D94 = D_801AB850->angle;
    switch (D_801AB850->level) {
    case 1:
        /* The middle target is 60 percent of the sum of the two endpoints. */
        target = (D_801E91C8[0] + D_801E91C8[1]) * 0.6f;
        break;
    case 2:
        target = D_801E91C8[1];
        break;
    case 0:
    default:
        target = D_801E91C8[0];
        break;
    }
    /*
     * Change angular speed by 0.18 per update toward the target.
     * Limit it to 2.5 in that direction. Crossing the target resets
     * speed, but landing exactly on it leaves speed unchanged.
     */
    if (D_801AB850->angle < target) {
        D_801F3610 = 1;
        D_801AB850->speed += 0.18f;
        if (D_801AB850->speed > 2.5f) D_801AB850->speed = 2.5f;
        D_801AB850->angle += D_801AB850->speed;
        if (D_801AB850->angle > target) {
            D_801AB850->angle = target;
            D_801AB850->speed = 0;
        }
    } else if (D_801AB850->angle > target) {
        D_801F3610 = 1;
        D_801AB850->speed -= 0.18f;
        if (D_801AB850->speed < -2.5f) D_801AB850->speed = -2.5f;
        D_801AB850->angle += D_801AB850->speed;
        if (D_801AB850->angle < target) {
            D_801AB850->angle = target;
            D_801AB850->speed = 0;
        }
    }
    /* Also limit the angle itself, including when reversing direction. */
    if (D_801AB850->angle < D_801E91C8[0]) {
        D_801AB850->angle = D_801E91C8[0];
        D_801AB850->speed = 0;
    }
    if (D_801AB850->angle > D_801E91C8[1]) {
        D_801AB850->angle = D_801E91C8[1];
        D_801AB850->speed = 0;
    }
    D_801F0D94 = D_801AB850->angle;
    camera = D_8018F58C;
    {
        /* KMC retains the separate angle and lower-bound reads in this order. */
        float angle = *(volatile float *)&D_801AB850->angle;
        float lower = *(volatile float *)&D_801E91C8[0];
        /* Interpolate FOV by angle. The two angle limits must differ. */
        camera->fov = D_8018F584 + (D_8018F588 - D_8018F584) *
            (angle - lower) / (D_801E91C8[1] - lower);
    }
    /*
     * Convert degrees to radians. Only the Y displacement gets the
     * extra scale D_8018F580. Eye X stays unchanged.
     */
    radians = D_801AB850->angle / 360.0f * 6.2831855f;
    {
        float cosine = func_00020bf0(radians);
        radius = D_8018F578;
        horizontal_radius = radius * D_8018F580;
        camera->eye[2] = camera->at[2] + radius * cosine;
    }
    camera = D_8018F58C;
    camera->eye[1] = camera->at[1] + horizontal_radius * sinf(radians);
}

/*
 * Raise the center counter to four while cursor flag 1 is set, then
 * let it fall toward zero on release. Only the step from three to four
 * clears the byte at +0x20 that the controller increments before this call.
 */
void stage_map_update_cursor_center_counter(void) {
    Cursor *cursor = D_801AB850;
    if (cursor->flags & 1) {
        if (cursor->counter < 4 && ++cursor->counter == 4) {
            cursor->field20 = 0;
        }
    } else if (cursor->counter > 0) {
        cursor->counter--;
    }
}
