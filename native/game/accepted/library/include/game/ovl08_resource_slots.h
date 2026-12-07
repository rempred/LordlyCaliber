#ifndef OB64_OVL08_RESOURCE_SLOTS_H
#define OB64_OVL08_RESOURCE_SLOTS_H

#include "game/scenario_graphics_request.h"
#include "game/boot_command_stream.h"

typedef union {
    struct {
        u32 key;
        u8 index;
        u8 variant;
        u8 padding[2];
    } request;
    u16 short_key;
    u8 bytes[8];
} Ovl08ResourceMessage;

typedef struct {
    u8 next;
    u8 kind;
    Ovl08ResourceMessage message;
    u16 references;
    u8 *resource;
} Ovl08ResourceSlot;

extern s16 D_801FDA00;
extern u8 D_801FDA02;
extern Ovl08ResourceSlot *D_801FDA54;
void *resource_free(void *pointer);
void func_00145290(void *resource);
void func_001459EC(void);
u8 *func_001457B0(s32 key, u8 index, u8 variant);
u8 *func_001459A4(u8 palette);
#endif
