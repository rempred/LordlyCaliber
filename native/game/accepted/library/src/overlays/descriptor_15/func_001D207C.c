#include "game/army_records.h"
#include "game/battle_clash.h"

void bzero(void *p, s32 n);
void D_8016C900(void);
void D_80184D70(void);
extern s32 D_80186FF0;
extern u8 g_item_inventory[];
extern u8 D_80193BC0_copy[];
extern u8 D_80195560_copy[];
extern u8 g_equipment_inventory[];
extern u8 g_character_roster_order[];
extern u8 D_80197168[];
extern u8 D_801951B0[];
extern u8 D_80196A38[];
typedef struct {
    s16 v[9];
} Cfg1CE;
extern Cfg1CE D_800E9C08;
extern Cfg1CE D_800ABD80;
void func_001D207C(void) {
    u8 keep;
    bzero(D_80193BC0_copy, 0x15E0);
    bzero(D_80195560_copy, 0x1450);
    bzero(g_squad_records, 0x4E2);
    bzero(g_legion_records, 0x6E);
    bzero(&g_player_soldier_pool, 0x16C);
    bzero(&g_scenario_soldier_pool, 0x16C);
    bzero(g_item_inventory, 0xA0);
    bzero(g_equipment_inventory, 0x458);
    bzero(g_character_roster_order, 0x64);
    bzero(g_army_squad_order, 0x32);
    bzero(g_army_legion_order, 0xA);
    bzero(D_80196A38, 0x20);
    bzero(D_80197168, 0x10);
    bzero(D_801951B0, 0x240);
    D_80186FF0 = 0;
    D_80184D70();
    D_8016C900();
    keep = ((u8 *)&D_800E9C08)[9];
    D_800E9C08 = D_800ABD80;
    ((u8 *)&D_800E9C08)[9] = keep;
}
