/*
 * Compose the opening frame from image, panel and animation passes.
 * Draw animation key 17 between the two panel groups, then finish
 * with the scene fade and update the matrix and vertex counts.
 */
#include "game/descriptor_15_frame.h"
#include "game/descriptor_15_animation.h"
#include "game/combat_draw_commands.h"

typedef struct {
    u8 *img;
    s16 vis;
    u8 pad6[4];
    s16 x, y;
} Spr1D47;

extern u8 *D_801B81B0;
extern CombatDrawCommand D_801B8430[], D_801B8458[];
void func_001D7D84(void);
void func_001D7650(Spr1D47 *sprite);
void func_001D7324(void);
void func_001D573C(void);
void func_001D741C(void);
void func_001D54E8(void);

static inline void draw_selected(void)
{
    s32 i;
    u32 j;
    for (i = 0; i < *(s32 *)(D_801B81B0 + 0x810); i++) {
        Descriptor15Animation *animation = *(Descriptor15Animation **)(D_801B81B0 + i * 4 + 0x798);
        if (animation->root.scale == 17.0f) {
            for (j = 0; j < animation->resources.set->n; j++) {
                Descriptor15Slot *slot = animation->resources.slots[j];
                if (slot != 0) slot->draw(slot);
            }
        }
    }
}

static inline void draw_fade(s32 alpha)
{
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8430);
    COMBAT_DRAW_PAIR(0xFA000000, (u8)alpha);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
    COMBAT_DRAW_PAIR(0xE1000000, 0);
    COMBAT_DRAW_PAIR(0xF1000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

void func_001D84AC(s32 address)
{
    Descriptor15Frame *frame = (Descriptor15Frame *)address;
    s32 selected;
    s16 value;
    D_801969B0 = frame->matrices + gCardMatrixCount;
    D_80197178 = frame->vertices + D_800E79E0;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3000A01, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B8458);
    func_001D7D84();
    func_001D7650((Spr1D47 *)(D_801B81B0 + 0x780));
    func_001D7324();
    func_001D573C();
    draw_selected();
    func_001D7D84();
    func_001D7650((Spr1D47 *)(D_801B81B0 + 0x760));
    selected = *(s32 *)(D_801B81B0 + 0x794);
    if (selected < 10) {
        func_001D7650((Spr1D47 *)(D_801B81B0 + 0x6C0 + selected * 0x10));
    }
    func_001D7650((Spr1D47 *)(D_801B81B0 + 0x770));
    func_001D741C();
    func_001D573C();
    func_001D54E8();
    value = *(s32 *)(D_801B81B0 + 0x790) * 255 / 20;
    if (value != 255) draw_fade(255 - value);
    gCardMatrixCount += D_801969B0 - (frame->matrices + gCardMatrixCount);
    D_800E79E0 += D_80197178 - (frame->vertices + D_800E79E0);
}
