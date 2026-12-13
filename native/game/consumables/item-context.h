#ifndef LC_ITEM_CONTEXT_H
#define LC_ITEM_CONTEXT_H
#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/character_record.h"
#include "game/equipment_data.h"
#include "game/member_sprite_count.h"

typedef struct {
    s16 field00, field02, field04, field06;
    u16 field08;
} ScenarioCursor;
typedef struct {
    u16 id;
    u8 assigned, count;
} ScenarioInventory;
extern ScenarioInventory g_item_inventory[];
extern ScenarioCursor D_8021E3A0, D_8021E3AA;
extern s32 func_00041098(u8, s32, u16, u8);
extern u16 stage_map_get_stored_character_stat(s32, s32, u8);
extern u8 scenario_is_item_target_eligible(u16, u8, s32);
extern int lc_tree_has(int);
extern void lc_tree_context(int);
extern int lc_tree_allowed(int, int, int);
extern int lc_tree_prepare(int, int, int, int);
extern void lc_item_visual_select(int, u8 *, u8 *);
#endif
