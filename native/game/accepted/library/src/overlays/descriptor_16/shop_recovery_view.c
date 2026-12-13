/*
 * Recovery shop camera and scroll task. D_801D0774 and D_801D0778 hold the live X
 * and Y offsets. Ovl16Scroll at Task27 offset 0x18 stores the previous coordinates,
 * target and movement mode.
 *
 * Adjust the targets in shop_recovery_run_scroll_task for framing. The dialogue task
 * waits for state 0x105, so preserve the completion check and account for the nine
 * tick pause when changing scroll timing.
 */

#include "game/dispatch_view.h"
#include "game/ovl16_list.h"
#include "game/ovl16_task.h"

typedef struct { float scale[3], translation[3], rotation[3]; } ViewTransform;

const double D_8022D0B0 = 0.5;
const double D_8022D0B8 = 0.5;
static const double D_8022D0C0 = 160.0;
static const double D_8022D0C8 = 120.0;

extern float D_801D06FC;
extern float D_801D0700;
extern float D_801D0704;
extern float D_801D0710;
extern float D_801D0720;
extern float D_801D072C;
extern float D_801D0730;
extern float D_801D0774;
extern float D_801D0778;
extern float D_801D083C;
extern float D_801D07A4;
extern float D_801D07A8;
extern s16 D_8022CB90[];

void func_00028740(void *, void *, void *);
void guScale(void *, float, float, float);
void guTranslate(void *, float, float, float);

/* === Recovery view === */

/* Emit three view matrices and cover the top edge when Y + 5 is nonpositive. */
void func_002806F8(void)
{
    struct {
        ViewTransform original;
        ViewTransform view;
        u8 padding[8];
    } transforms;
    DispatchMatrix scale;
    DispatchMatrix translation;
    u16 norm;
    transforms.original.scale[0] = transforms.view.scale[0] = 1.0f;
    transforms.original.scale[1] = transforms.view.scale[1] = 1.0f;
    transforms.original.scale[2] = transforms.view.scale[2] = 1.0f;
    /* Use (X / 160, (Y + 5) / 120, 0) for the matrix translation below. */
    transforms.original.translation[0] = transforms.view.translation[0] = D_801D0774 - 0.0f;
    transforms.original.translation[1] = transforms.view.translation[1] = D_801D0778 + 5.0f;
    transforms.original.translation[2] = transforms.view.translation[2] = -50.0f;
    transforms.original.rotation[0] = transforms.view.rotation[0] = 0.0f;
    transforms.original.rotation[1] = transforms.view.rotation[1] = 0.0f;
    transforms.original.rotation[2] = transforms.view.rotation[2] = 0.0f;
    /*
     * Save the raw offsets before setting a 4 to 3 aspect and near and
     * far planes of 1 and 4000.
     */
    D_801D07A4 = D_801D0774;
    D_801D07A8 = D_801D0778;
    func_000228d0(D_801969B0, &norm, D_801D0710, 4.0f / 3.0f, 1.0f, 4000.0f, 1.0f);
    func_000210c0(D_801969B0 + 1, D_801D0720, D_801D072C, D_801D0704,
                  D_801D0730, D_801D083C, D_801D0700, 0.0f, 1.0f, 0.0f);
    guScale(&scale, transforms.view.scale[0], transforms.view.scale[1], 1.0f);
    /* Address private doubles directly to keep KMC from emitting a second literal. */
    guTranslate(&translation, transforms.view.translation[0] / *(&D_8022D0C0),
                transforms.view.translation[1] / *(&D_8022D0C8), 0.0f);
    func_00028740(&scale, &translation, &translation);
    func_00028740(D_801969B0, &translation, D_801969B0);
    guScale(D_801969B0 + 2, D_801D06FC, D_801D06FC, D_801D06FC);
    OVL16_GFX(0xDB0E0000, norm);
    OVL16_GFX(0xDA380007, (u32)D_801969B0++);
    OVL16_GFX(0xDA380005, (u32)D_801969B0++);
    OVL16_GFX(0xDA380003, (u32)D_801969B0++);
    if (transforms.view.translation[1] <= 0.0f) {
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xE3000A01, 0);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xD9000000, 0);
        OVL16_GFX(0xFA000000, 0xFF);
        OVL16_GFX(0xFCFFFFFF, 0xFFFDF6FB);
        OVL16_GFX(0xE200001C, 0x005041C8);
        OVL16_GFX(0xE7000000, 0);
        OVL16_GFX(0xE7000000, 0);
        /* Truncate to whole pixels before encoding quarter pixels. */
        OVL16_GFX(0xE44FC000 | (((s32)-transforms.view.translation[1] * 4) & 0xFFF), 0);
        OVL16_GFX(0xE1000000, 0);
        OVL16_GFX(0xF1000000, 0);
        OVL16_GFX(0xE7000000, 0);
    }
}

/* This entry returns immediately without updating the view. */
void func_00280B34(void)
{
}

/* This second empty entry also leaves the scene unchanged. */
void func_00280B3C(void)
{
}

/* === Camera commands === */

/* Scalar writes keep the float loads and scroll updates in their retail order. */
static inline void set_scroll_value(s16 *field, s16 value)
{
    *field = value;
}

/*
 * Handle a task message and return zero. Commands 0x101 through 0x104 select a
 * target and mode, then state 0x100 advances the scroll. The parent reads task state
 * to detect completion.
 */
s32 shop_recovery_run_scroll_task(u16 message, Task27 *task)
{
    Ovl16Scroll *scroll = (Ovl16Scroll *)&task->unk12[6];
    s16 next;

    switch (message) {
    case 0x11:
        shop_recovery_release_task(task);
        break;
    case 0x10: {
        s32 *field0C = &scroll->field0C;

        /*
         * Keep the previous coordinates as signed halfwords. Start at (25, -90) and
         * issue the opening move through 0x103.
         */
        *(s16 **)task->unk00 = D_8022CB90;
        set_scroll_value(&scroll->previousX, D_801D0774);
        set_scroll_value(&scroll->previousY, D_801D0778);
        D_801D0774 = 25.0f;
        set_scroll_value(&scroll->targetX, 25);
        D_801D0778 = -90.0f;
        set_scroll_value(&scroll->targetY, -90);
        set_scroll_value(&scroll->field08, 0);
        set_scroll_value(&scroll->mode, 0);
        *field0C = 0;
        next = 0x103;
        goto set_state;
    }
    case 0x100:
        /*
         * A result of 2 starts a nine tick countdown to the ready state. See
         * func_002804E0 for the two axis step calculation.
         */
        if ((s16)func_8022BD50(scroll) == 2) {
            task->hE = 9;
            task->hC = 0x105;
            task->state = 0;
        }
        break;
    case 0x101:
        /* Keep the previous target X and send Y back to its opening value. */
        scroll->mode = 1;
        /* Retail reloads and stores X even when only Y changes. */
        scroll->targetX = scroll->targetX;
        scroll->targetY = -90;
        task->state = 0x100;
        break;
    case 0x102:
        /* The return and opening moves share (25, -50) but use different modes. */
        scroll->mode = 0;
        scroll->targetX = 25;
        scroll->targetY = -50;
        task->state = 0x100;
        break;
    case 0x103:
        scroll->mode = 1;
        scroll->targetX = 25;
        scroll->targetY = -50;
        task->state = 0x100;
        break;
    case 0x104:
        /* After text 6 the dialogue requests this view for member selection. */
        scroll->mode = 0;
        scroll->targetX = -15;
        scroll->targetY = -10;
        task->state = 0x100;
        break;
    case 0x105:
        /* Hold here until the parent sends another command. */
        break;
    case 0x106:
        /* Request release on the next task dispatch. */
        task->state = 0x11;
        break;
    }
    return 0;
set_state:
    task->state = next;
    return 0;
}

/* Create the scroll task or return null if the pool is full. */
struct Task27 *shop_recovery_create_scroll_task(void)
{
    return shop_recovery_create_task(shop_recovery_run_scroll_task);
}
