#include "game/descriptor_15_slot_state.h"
#include "game/descriptor_15_image_slots.h"
#include "game/combat_draw_commands.h"

extern u8 D_801BA6E1, D_801BA544, D_801BA533;
extern s32 D_801BA6EC, D_801BA538, D_801BA6F0;
extern u8 D_801B8128[], D_801B812C[], D_801B8130[], D_801B8198[], D_801B8110[];
void func_001D2AB4(s32 index);
void func_001D30B8(s32 opacity);
void func_001D338C(void);
void func_001D359C(void);
void func_001D37EC(void);
void func_001D3938(u8 opacity);

static inline void draw_layer(s32 slot, s32 opacity)
{
    s32 src_y = D_801B8128[slot];
    s32 dst_y = D_801B812C[slot] + 32;
    SizeCE *image = D_801B80C0[10].data;
    s32 i;
    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)opacity);
    for (i = 0; i < 4; i++) {
        func_001CEE8C(image, 0, src_y, image->w, 6, 32, dst_y);
        src_y += 6;
        dst_y += 6;
    }
}

static inline void draw_scene_slot(s32 index)
{
    Descriptor15SceneSlot *slot = &D_801B80C0[index];
    func_001CF3AC(slot->data, slot->state.row.x, slot->state.row.y);
}

void func_001D3A48(void)
{
    s32 layer;
    if (!D_801BA6E1) return;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDC080008, (u32)D_801B8198);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8130);
    draw_scene_slot(0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFF73B9);
    func_001D2AB4(0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    draw_scene_slot(1);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFF73B9);
    func_001D2AB4(2);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    draw_scene_slot(2);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFF73B9);
    func_001D2AB4(1);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8110);
    COMBAT_DRAW_PAIR(0xFA000000, 0);
    func_001CF3AC(D_801B80C0[D_801BA538 + 4].data, 22, 127);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B8130);
    draw_scene_slot(3);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xFC119623, 0xFF2FFFFF);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    switch (D_801BA6EC) {
    case 3: case 4: case 5: case 6: case 7:
        for (layer = 0; layer < D_801BA6EC - 3; layer++) draw_layer(layer, 255);
        draw_layer(layer, D_801BA6F0 * 255 / 80);
        break;
    case 8: case 9:
        draw_layer(0, 255);
        draw_layer(1, 255);
        draw_layer(2, 255);
        draw_layer(3, 255);
        draw_layer(4, 255);
        break;
    case 10:
        draw_layer(0, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(1, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(2, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(3, 255 - D_801BA6F0 * 255 / 80);
        draw_layer(4, 255 - D_801BA6F0 * 255 / 80);
        break;
    case 12:
        COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | (u8)(D_801BA6F0 * 255 / 80));
        func_001CF3AC(D_801B80C0[11].data, 30, 40);
        func_001D30B8(D_801BA6F0 * 255 / 80);
        break;
    case 13: case 16:
        {
            Descriptor15SceneSlot *slots = D_801B80C0;
            COMBAT_DRAW_PAIR(0xFA000000, -1);
            func_001CF3AC(slots[11].data, 30, 40);
        }
        func_001D30B8(255);
        if (!D_801BA544) {
            func_001D338C();
            break;
        }
        goto draw_last;
    case 14: case 15:
        {
            Descriptor15SceneSlot *slots = D_801B80C0;
            COMBAT_DRAW_PAIR(0xFA000000, -1);
            func_001CF3AC(slots[11].data, 30, 40);
        }
        func_001D30B8(255);
draw_last:
        func_001D359C();
        func_001D37EC();
        break;
    }
    func_001D3938(D_801BA533);
    COMBAT_DRAW_PAIR(0xD7000000, 0);
}
