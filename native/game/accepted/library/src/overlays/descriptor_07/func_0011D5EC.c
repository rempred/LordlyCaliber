#include "common/types.h"
#include "game/map_unit.h"
#include "game/unit_cleanup.h"

typedef struct RuntimeUnit RuntimeUnit;
#define FIELD(type, off) (*(type *)((u8 *)unit + (off)))
extern s32 D_801F3658, D_801F1074, D_801F36CC, D_801F36C8, D_801F36C4, D_801F0DE8, D_801F0DE0;
extern float D_801F0D9C[];
extern u8 D_80214A61, D_80214A62, D_80214A63, D_801F365D, D_80210219;
extern s8 D_801F1039[];
extern u8 D_801F1052[];
extern u16 D_801F1042[];
extern void func_00106F34(RuntimeUnit *), func_00109C04(void), func_00127E98(void *),
    func_0012896C(void *);


/* The retail code addresses all four map bounds from the z minimum. */
#define MIN_X (*(float *)((u32)D_801F0D9C - sizeof(float)))
#define MIN_Z D_801F0D9C[0]
#define MAX_X D_801F0D9C[1]
#define MAX_Z D_801F0D9C[2]

static __inline__ void clear_route_flags(MapUnit *unit)
{
    u32 flags, masked;
    {
        u32 entry_flags = FIELD(u32, 0);
        u32 active = 4;
        if ((entry_flags & 0x204) == active)
            FIELD(u32, 0) = entry_flags | 4;
        flags = FIELD(u32, 0);
        masked = flags & ~0x200;
        FIELD(u32, 0) = masked;
        if ((flags & active) != active)
            FIELD(u32, 0) = masked & ~4;
        flags = FIELD(u32, 0);
        masked = flags & ~0x200;
        FIELD(u32, 0) = masked;
        if ((flags & active) != active)
            FIELD(s32, 0x80) = -1;
    }
}

void func_0011D5EC(s32 restore)
{
    MapUnit *unit = g_map_unit_ptrs[D_801F3658];
    s32 i;
    u32 flags;
    /* Additional stack space in the retail frame. */
    volatile u8 frame_padding[16];
    u8 previous;
    u32 masked;
    u8 mode_flags;
    func_00109C04();
    func_001072B8(unit);
    flags = FIELD(u32, 0);
    if (flags & 0x2000) {
        masked = ~0x2000;
        masked &= flags;
        FIELD(volatile u32, 0) = masked;
        previous = FIELD(volatile u8, 0x98);
        FIELD(u8, 0x98) = 0;
        masked = -1;
        FIELD(s32, 0x84) = masked;
        FIELD(u8, 0x91) = previous;
        FIELD(float, 0x9C) = -1.0f;
    }
    D_801F36C4 = D_801F36C8 = D_801F36CC = -1;
    FIELD(s32, 0x24) = 1;
    for (i = 0; i < FIELD(u8, 0x20); i++) {
        u8 *cell = (u8 *)unit + i * 4;
        u8 *point = (u8 *)unit + i * 12;

        s32 row = (s32)((*(float *)(point + 0x30) - MIN_Z) * 64.0f / (MAX_Z - MIN_Z));
        s32 col = (s32)((*(float *)(point + 0x28) - MIN_X) * 64.0f / (MAX_X - MIN_X));
        *(s32 *)(cell + 0x58) = row * 64 + col;
    }
    func_00106F34((RuntimeUnit *)unit);
    {
        u32 route_flags;
        mode_flags = D_801F365D;
        D_801F0DE8 = 0;
        D_801F0DE0 = 0;
        route_flags = FIELD(u32, 0);
        FIELD(s32, 0x6C) = 1;
        D_801F365D = mode_flags & ~1;
        FIELD(u32, 0) = route_flags | 2;
    }
    if (restore) {
        FIELD(u8, 0x90) = D_80214A61;
        FIELD(u8, 0x91) = D_80214A62;
        FIELD(u8, 0x92) = D_80214A63;
    }
    FIELD(u8, 0x98) = 0;
    D_801F3658 = -1;
    D_801F1074 = -1;
    FIELD(float, 0x9C) = -1.0f;
    if (FIELD(u8, 0x91) == 1)
        func_00127E98(unit);
    else if (FIELD(u8, 0x91) == 2)
        func_0012896C(unit);
    if (FIELD(u32, 0) & 0x80)
        FIELD(s32, 0x88) = 0;
    clear_route_flags(unit);
    D_80210219 = 0x11;
    FIELD(s32, 0x84) = -1;
    FIELD(u32, 0) &= ~0x800000;
    for (i = 0; i < 8; ++i)
        if (D_801F1039[i] == FIELD(u8, 4))
            break;
    if (i != 8) {
        D_801F1039[i] = -1;
        D_801F1042[i] = 0xFFFF;
        D_801F1052[i] = 0;
    }
}
