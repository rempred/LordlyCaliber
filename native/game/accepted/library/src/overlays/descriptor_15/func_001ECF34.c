#include "game/descriptor_15_image_slots.h"
#include "game/combat_draw_commands.h"

extern u8 *D_801B989C;
extern CombatDrawCommand D_801B9920[];
void func_001EC2E8(void);
void func_001EC480(void);
void func_001EC618(void);
void func_001EC7B0(void);
void func_001EC948(void);
void func_001ECC28(void);

void func_001ECF34(void)
{
    u8 *state = D_801B989C;
    SizeCE *image;

    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801B9920);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCFA7D);
    image = *(SizeCE **)(state + 0x108);
    if (state[0x118] & 1) {
        COMBAT_DRAW_PAIR(0xFB000000, 0xFFFFFF00 | state[0x115]);
        func_001CEE8C(image, 0, 0, image->w, image->h, *(s16 *)(state + 0x110), *(s16 *)(state + 0x112));
    }
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x504240);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xFC129A25, 0xFF37FFFF);
    func_001EC2E8();
    func_001EC480();
    func_001EC618();
    func_001EC7B0();
    func_001EC948();
    func_001ECC28();
}
