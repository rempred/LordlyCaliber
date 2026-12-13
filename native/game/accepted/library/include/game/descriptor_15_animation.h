#ifndef OB64_DESCRIPTOR_15_ANIMATION_H
#define OB64_DESCRIPTOR_15_ANIMATION_H

#include "common/types.h"

typedef struct {
    u8 unk0[6];
    u16 h6;
    u8 unk8[2];
} RecCE;

typedef struct {
    u8 unk0[4];
    u32 n;
    u8 unk8[4];
    RecCE *recs;
    u16 (*links)[2];
} SkelCE;

void campaign_alloc_animation_slots(SkelCE *set, void **out);

typedef struct {
    float matrix[4][4];
    float scale;
} Descriptor15Transform;

typedef struct Descriptor15Slot {
    s32 (*draw)(struct Descriptor15Slot *);
    Descriptor15Transform *transform;
    s32 index;
    u16 field0C;
    u8 pad0E[2];
    void *segment;
    void *display_list;
    void *resource;
    s16 left, top, right, bottom;
} Descriptor15Slot;

typedef struct {
    SkelCE *set;
    Descriptor15Transform *transforms;
    Descriptor15Slot **slots;
    u8 *allocation;
    s32 frame;
} Descriptor15Resources;

typedef struct {
    Descriptor15Transform root;
    Descriptor15Resources resources;
} Descriptor15Animation;

extern Descriptor15Animation *D_801B8490;

s32 func_001D4A68(Descriptor15Slot *slot);
s32 campaign_intro_draw_animation_slot(Descriptor15Slot *slot);
void func_001D4C90(SkelCE *set, Descriptor15Transform *transforms,
                   Descriptor15Slot **slots, s32 kind);
void campaign_intro_init_animation_slots(SkelCE *set, Descriptor15Transform *transforms,
                   Descriptor15Slot **slots);

#endif
