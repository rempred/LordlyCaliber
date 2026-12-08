#include "game/army_records.h"
#include "game/battle_clash.h"
#include "game/ovl_17_records.h"
#include "game/character_record.h"

typedef struct { u8 rows[3][6]; } ByteRows;
typedef struct { u8 rows[8][6]; } PackedRows;
extern const ByteRows D_8019C880;
extern const PackedRows D_8019C894;
extern u8 D_801939D0, D_801939D1;
extern u8 D_80196A58[], D_80196AA7[], g_item_inventory[];
extern u8 g_equipment_inventory[], g_character_roster_order[];
void bzero(void *destination, unsigned int size);

void func_0006d3d0(void)
{
    ByteRows bytes;
    PackedRows packed;
    s32 row, col, output;

    D_801939D0 = 0;
    D_801939D1 = 0;
    bzero(D_80196A58, 0x94);
    bytes = D_8019C880;
    output = 0;
    for (row = 0; row < 3; row++) {
        for (col = 0; col < 6; col++) {
            D_80196A58[0x7f + output++] = bytes.rows[row][col];
        }
    }

    {
        s32 row, col, output;
        packed = D_8019C894;
        output = 0;
        for (row = 0; row < 8; row++) {
            for (col = 0; col < 6; col += 2) {
                D_80196AA7[output++] = packed.rows[row][col] | (packed.rows[row][col + 1] << 4);
            }
        }
    }
    bzero(g_player_character_records, 0x15e0);
    bzero(g_squad_records, 0x4e2);
    bzero(g_legion_records, 0x6e);
    bzero(&g_player_soldier_pool, 0x16c);
    bzero(g_equipment_inventory, 0x458);
    bzero(g_item_inventory, 0xa0);
    bzero(g_army_legion_order, 10);
    bzero(g_army_squad_order, 0x1e);
    bzero(g_character_roster_order, 0x64);
}
