#include "common/types.h"

typedef struct BootSlot {
    struct BootSlot *parent;
    u16 state;
    u16 field06;
} BootSlot;

typedef struct {
    void (*enter)(void);
    void (*update)(void);
    void (*draw)(void *);
    void (*leave)(void);
    s32 mask;
} BootScene;

typedef void *(*SceneGetter)(void);
extern BootSlot D_800AEFE0[], *D_800C4BBC;
extern u8 D_800AF020, D_800A81FC, D_800C4808, D_800C4CE4, D_800E810C;
extern volatile u16 g_state_slot_status;
extern u16 D_800E810E, D_800E8214;
extern BootScene *D_800E8294;
extern u8 D_8018F481_check4, D_8018F5A3[], D_800D7970[], D_800CF970[];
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
void *func_0004d5c0(void);
void *func_0004e36c(void);
void *func_000495e0(void);
void *func_0004d8f8(void);
void *func_000514b0(void);
void *func_000514bc(void);
void *func_000514e0(void);
void *func_0004e3bc(void);
void *func_0004dc74(void);
void *func_0004dd4c(void);
void *func_00049730(void);
void *func_0004da78(void);
void *func_0004e360(void);
void *func_0004d628(void);
void *func_00049820(void);
void *func_0004ddd8(void);
void *func_0004de54(void);
void *func_0004df54(void);
void *func_0004df60(void);
void *func_0004e004(void);
void *func_0004d5f4(void);
void *func_0004e1b8(void);
void *func_0005c1d0(void);
void *func_00051934(void);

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

static inline void set_stack_top(BootSlot *parent, BootSlot *top, u16 state) {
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
    D_800AF02C = func_0004d5c0;
    D_800AF030 = func_0004e36c;
    D_800AF034 = func_000495e0;
    D_800AF038 = func_0004d8f8;
    D_800AF03C = func_000514b0;
    D_800AF040 = func_000514bc;
    D_800AF044 = func_000514e0;
    D_800AF048 = func_0004e3bc;
    D_800AF04C = func_0004dc74;
    D_800AF050 = func_0004dd4c;
    D_800AF054 = func_00049730;
    D_800AF058 = func_0004da78;
    D_800AF05C = func_0004e360;
    D_800AF060 = func_0004d628;
    D_800AF064 = func_00049820;
    D_800AF068 = func_0004ddd8;
    D_800AF06C = func_0004de54;
    D_800AF070 = func_0004df54;
    D_800AF074 = func_0004df60;
    D_800AF078 = func_0004e004;
    D_800AF07C = func_0004d5f4;
    D_800AF080 = func_0004e1b8;
    D_800AF084 = func_0005c1d0;
    D_800AF088 = func_00051934;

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
            while (g_state_slot_status == 0xFFFF || g_state_slot_status == 0xFFFD) {}
            func_00019fc0();
            func_00019d90(0);
        }
        func_00019e10();
        func_00019fc0();
        func_00019e30(1);
        if ((g_state_slot_status & 0xFFFF) == 0xFFFC) {
            break;
        }
        callback = D_800E8294->leave;
        if (callback) {
            callback();
        }
        func_00003798();
        func_00001314();
        if ((g_state_slot_status & 0xFFFF) == 0xFFFE) {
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
    g_state_slot_status = 0xfffe;
}
