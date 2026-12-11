#include "game/dispatch_view.h"

void guScale(void *, float, float, float);
extern float D_801B954C, D_801B9550, D_801B9554, D_801B9558, D_801B955C, D_801B9560;
extern float D_801B9564, D_801B9568;

#include "game/descriptor_15_draw_entry.h"

extern float D_801BA60C, D_801BA610, D_801BA614, D_801BA618, D_801BA61C, D_801BA620;
extern float D_801BA624, D_801BA628, D_801BA62C;
void func_000225d0(void *, float, float, float, float, float, float, float);
void guTranslate(void *, float, float, float);
void func_00023018(void *, float, float, float);

void func_001E8A7C(Descriptor15DrawQueue *queue)
{
    u32 index;
    for (index = 0; index < 256; index++) {
        Descriptor15DrawEntry *entry = queue->entries[index];
        if (entry && entry->draw) {
            if (entry->type == 3) {
                u16 normalization;
                COMBAT_DRAW_PAIR(0xE7000000, 0);
                func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
                guTranslate(D_801969B0 + 1, D_801BA60C, D_801BA610, D_801BA614);
                guScale(D_801969B0 + 2, D_801BA624, D_801BA628, D_801BA62C);
                func_00023018(D_801969B0 + 3, D_801BA618, D_801BA61C, D_801BA620);
                COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380002, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380001, (u32)D_801969B0++);
                entry->draw(entry);
                COMBAT_DRAW_PAIR(0xD8380002, 0x40);
                func_000228d0(D_801969B0, &normalization, D_801B9568, 4.0f / 3.0f, 1.0f, 4000.0f, 1.0f);
                func_000210c0(D_801969B0 + 1, D_801B954C, D_801B9550, D_801B9554,
                              D_801B9558, D_801B955C, D_801B9560, 0.0f, 1.0f, 0.0f);
                COMBAT_DRAW_PAIR(0xDB0E0000, normalization);
                COMBAT_DRAW_PAIR(0xDA380007, (u32)D_801969B0++);
                COMBAT_DRAW_PAIR(0xDA380005, (u32)D_801969B0++);
            } else {
                entry->draw(entry);
            }
        }
    }
}
