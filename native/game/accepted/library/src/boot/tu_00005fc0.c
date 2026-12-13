#include "common/types.h"
#include "game/boot_display_frame_buffers.h"
#include "game/boot_mode_message_fields.h"

typedef struct BootSlot {
    struct BootSlot *parent;
    u16 state;
    u16 field06;
} BootSlot;

typedef struct {
    void (*enter)(void);
    void (*update)(void);
    void (*draw)(BootFrameBuffers *);
    void (*leave)(void);
    s32 mask;
} BootScene;

typedef void *(*SceneGetter)(void);

static BootSlot D_800AEFE0[8];
u8 D_800AF020;

extern BootSlot *D_800C4BBC;
extern u8 D_800A81FC;
extern u8 D_800C4808;
extern u8 D_800C4CE4;
extern u8 D_800E810C;
extern volatile u16 g_state_slot_status;
extern u16 D_800E810E;
extern u16 D_800E8214;
extern BootScene *D_800E8294;
extern u8 D_8018F481_check4;
extern u8 D_8018F5A3[];
extern u8 D_800D7970[];
extern u8 D_800CF970[];
extern u8 D_800A872C[];
extern SceneGetter D_800AF028[];
extern SceneGetter D_800AF02C;
extern SceneGetter D_800AF030;
extern SceneGetter D_800AF034;
extern SceneGetter D_800AF038;
extern SceneGetter D_800AF03C;
extern SceneGetter D_800AF040;
extern SceneGetter D_800AF044;
extern SceneGetter D_800AF048;
extern SceneGetter D_800AF04C;
extern SceneGetter D_800AF050;
extern SceneGetter D_800AF054;
extern SceneGetter D_800AF058;
extern SceneGetter D_800AF05C;
extern SceneGetter D_800AF060;
extern SceneGetter D_800AF064;
extern SceneGetter D_800AF068;
extern SceneGetter D_800AF06C;
extern SceneGetter D_800AF070;
extern SceneGetter D_800AF074;
extern SceneGetter D_800AF078;
extern SceneGetter D_800AF07C;
extern SceneGetter D_800AF080;
extern SceneGetter D_800AF084;
extern SceneGetter D_800AF088;

void *boot_scene_get_state_1(void);
void *boot_scene_get_state_2(void);
void *func_000495e0(void);
void *boot_scene_get_state_4(void);
void *boot_scene_get_state_5(void);
void *boot_scene_get_state_6(void);
void *boot_scene_get_state_7(void);
void *boot_scene_get_state_8(void);
void *boot_scene_get_state_9(void);
void *boot_scene_get_state_10(void);
void *func_00049730(void);
void *boot_scene_get_state_12(void);
void *boot_scene_get_state_13(void);
void *boot_scene_get_state_14(void);
void *func_00049820(void);
void *boot_scene_get_state_16(void);
void *boot_scene_get_state_17(void);
void *boot_scene_get_state_18(void);
void *func_0004df60(void);
void *func_0004e004(void);
void *boot_scene_get_state_21(void);
void *func_0004e1b8(void);
void *func_0005c1d0(void);
void *boot_scene_get_state_24(void);
void func_00023780(void *start, u32 bytes);
void func_00019e10(void);
void func_00025a10(u32 features);
void func_000065E4(u32 mask);
void func_00006724(u32 mask);
void func_0001b360(u32 size);
s32 resource_arena_register(u32 start, u32 bytes);
u8 boot_status_flag_test(void);
void boot_state_service_loop(s32 retrace);
void func_00019d90(void *func);
void func_0001a050(void);
void func_00019fc0(void);
void func_00019e30(u32 retraces);
void func_00003798(void);
void func_00001314(void);

static s32 func_00006550(s32 state);
static void *func_00006588(void);

static inline void set_stack_top(BootSlot *parent, BootSlot *top, u16 state)
{
    top->parent = parent;
    top->state = state;
}

void boot_state_dispatch_loop_init(void)
{
    u16 selected;
    u32 index;
    BootSlot *top, *parent, *next;
    void (*callback)(void);

    D_800AF028[0] = func_00006588;
    D_800AF02C = boot_scene_get_state_1;
    D_800AF030 = boot_scene_get_state_2;
    D_800AF034 = func_000495e0;
    D_800AF038 = boot_scene_get_state_4;
    D_800AF03C = boot_scene_get_state_5;
    D_800AF040 = boot_scene_get_state_6;
    D_800AF044 = boot_scene_get_state_7;
    D_800AF048 = boot_scene_get_state_8;
    D_800AF04C = boot_scene_get_state_9;
    D_800AF050 = boot_scene_get_state_10;
    D_800AF054 = func_00049730;
    D_800AF058 = boot_scene_get_state_12;
    D_800AF05C = boot_scene_get_state_13;
    D_800AF060 = boot_scene_get_state_14;
    D_800AF064 = func_00049820;
    D_800AF068 = boot_scene_get_state_16;
    D_800AF06C = boot_scene_get_state_17;
    D_800AF070 = boot_scene_get_state_18;
    D_800AF074 = func_0004df60;
    D_800AF078 = func_0004e004;
    D_800AF07C = boot_scene_get_state_21;
    D_800AF080 = func_0004e1b8;
    D_800AF084 = func_0005c1d0;
    D_800AF088 = boot_scene_get_state_24;

    D_800AF020 = 1;
    D_800C4BBC = D_800AEFE0;
    func_00023780(D_800AEFE0, sizeof(BootSlot));
    D_800C4BBC->state = D_800E8214;

    for (;;) {
        u8 flag;
        s32 mask;

        if (D_800C4BBC->state == D_800E8214) {
            D_800AF020 = 1;
            D_800C4BBC = D_800AEFE0;
            func_00023780(D_800AEFE0, sizeof(BootSlot));
            D_800C4BBC->state = D_800E8214;
        }
        func_00019e10();
        func_00025a10(0x5A);
        selected = D_800C4BBC->state;
        index = selected < 31U ? selected : 0;
        D_800E810E = index;
        D_800E8294 = D_800AF028[index]();
        flag = func_00006550(D_800E810E);
        mask = D_800E8294->mask;
        D_800A81FC = flag;
        func_000065E4(mask);
        func_00006724(D_800E8294->mask);
        if (D_800E8294->mask < 0 ||
            (D_800E810E == 3 && (u32)(D_8018F5A3[D_8018F481_check4 * 9] - 42) < 3)) {
            func_0001b360(0x10000);
            resource_arena_register((u32)D_800D7970, 0x10000);
        } else if (D_800E8294->mask & 0x40000000) {
            func_0001b360(0x8000);
            resource_arena_register((u32)D_800CF970, 0x18000);
        } else {
            func_0001b360(0x20000);
        }
        callback = D_800E8294->enter;
        D_800C4808 = 0;
        g_state_slot_status = 0xFFFF;
        if (callback) {
            callback();
        }
        if (boot_status_flag_test()) {
            break;
        }
        if (g_state_slot_status == 0xFFFF || g_state_slot_status == 0xFFFD) {
            D_800E810C = 0;
            D_800C4CE4 = 1;
            func_00019d90((void *)boot_state_service_loop);
            func_0001a050();
            while (g_state_slot_status == 0xFFFF || g_state_slot_status == 0xFFFD) {
            }
            func_00019fc0();
            func_00019d90(0);
        }
        func_00019e10();
        func_00019fc0();
        func_00019e30(1);
        if (g_state_slot_status == 0xFFFC) {
            break;
        }
        callback = D_800E8294->leave;
        if (callback) {
            callback();
        }
        func_00003798();
        func_00001314();
        if (g_state_slot_status == 0xFFFE) {
            top = D_800C4BBC;
            if (top->parent) {
                g_state_slot_status = top->state;
                D_800C4BBC = top->parent;
                --D_800AF020;
            } else {
                top->state = 0;
            }
        } else if (g_state_slot_status & 0x8000) {
            g_state_slot_status &= 0x7FFF;
            D_800C4BBC->state = g_state_slot_status;
        } else {
            u8 depth;
            parent = D_800C4BBC;
            depth = D_800AF020;
            next = &D_800AEFE0[depth];
            D_800AF020 = D_800AF020 + 1;
            D_800C4BBC = next;
            func_00023780(next, sizeof(BootSlot));
            set_stack_top(parent, D_800C4BBC, g_state_slot_status);
        }
    }
}

static s32 func_00006550(s32 state)
{
    switch (state) {
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 10:
    case 11:
    case 15:
    case 18:
    case 23:
        return 0;
    default:
        return 1;
    }
}

static void *func_00006588(void)
{
    return D_800A872C;
}

static void func_00006594(void)
{
    g_state_slot_status = 0xFFFE;
}

void boot_mode_message_accumulator_seed_wrapper(void)
{
    func_00003564(0, 1, 1, 0x80, 1, 0x100, 0x2000);
}
