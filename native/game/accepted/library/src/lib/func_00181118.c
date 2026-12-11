#include "game/battle_clash.h"
#include "game/scenario_17f9c0.h"
#include "game/ovl08_resource_slots.h"
#include "game/character_display_records.h"
#include "game/character_record.h"

extern float D_801976E0, D_801976EC;
extern u8 D_80187C59[][0x48];
extern u8 D_8021AB9C[], D_8021ABA0[];
extern u8 D_8021E121, D_8021E122;
extern u8 *D_80214F54[];
extern u16 *D_80214E88[];
extern void *resource_alloc(u32 bytes);
extern s32 func_00145210(s32 index, s32 alt);
extern void func_00145C14(u8 *source, u8 *dest, s32 size);
extern void func_00145C4C(u8 *source, u8 *image, u16 alt, u16 *dest, s32 size);
extern s32 func_00181454(float value);

void func_00181118(void)
{
    s32 side;
    s32 image_size = 0x400;
    for (side = 0; side < 2; side++) {
        MapUnit *unit;
        u8 primary, fallback, alternate;
        s32 mode, offset, selected, index;
        s32 palette_variant;
        u16 image_index;
        u8 *source, *image;
        s16 direction_index;
        if (side == 0) {
            u8 member;
            unit = g_map_unit_ptrs[g_battle_side0_source.squad_index];
            member = D_801971F2[g_battle_side0_source.squad_index].members[0];
            primary = g_player_character_records[member].record.primary_class_id;
            fallback = g_player_character_records[member].record.secondary_class_id;
            mode = unit->unit_kind == 1 && !(unit->flags & 0x40);
            palette_variant = 0;
            {
                s16 direction;
                u8 first = func_00181454(D_801976E0);
                u8 second = func_00181454(D_801976EC);
                /* KMC barrier: preserves saved-register allocation for image_size and direction. */
                do { direction = D_8021AB9C[first]; } while (0);
                direction_index = (s8)(direction - 1);
                D_8021E121 = (u8)(direction_index + 1);
                D_8021E122 = D_8021ABA0[second];
            }
            offset = (u8)direction_index == 0 || (u8)direction_index == 1 ? 4 : 10;
        } else {
            u8 member;
            unit = g_map_unit_ptrs[g_battle_side1_source.squad_index];
            member = D_801971F2[g_battle_side1_source.squad_index].members[0];
            primary = g_scenario_character_records[member].primary_class_id;
            fallback = g_scenario_character_records[member].secondary_class_id;
            mode = unit->unit_kind == 1 && !(unit->flags & 0x40);
            palette_variant = 1;
            offset = D_8021E122 == 1 || D_8021E122 == 2 ? 4 : 10;
            if (primary == 0x87) {
                /* KMC barrier: preserves saved-register allocation for image_size. */
                do { image_size = 0x780; } while (0);
                palette_variant = 0;
                offset = 1;
                D_8021E122 = 2;
            }
        }
        alternate = D_80187C59[primary][0];
        if (alternate == 0) {
            selected = primary;
            if (selected != fallback) selected = fallback;
        } else {
            selected = primary;
            if (alternate != fallback) selected = fallback;
        }
        if (selected >= 0xAA) selected = fallback;
        D_80214F54[side] = resource_alloc(image_size / 2);
        D_80214E88[side] = resource_alloc(image_size * 2);
        index = func_00145210(selected, mode);
        if (index == -1) index = func_00145210(fallback, mode);
        image_index = index;
        source = func_00145914(offset + index);
        image = func_0014595C(image_index);
        func_00145C14(source, D_80214F54[side], image_size);
        func_00145C4C(source, image, palette_variant, D_80214E88[side], image_size);
        func_00145290(source);
        func_00145290(image);
    }
}
