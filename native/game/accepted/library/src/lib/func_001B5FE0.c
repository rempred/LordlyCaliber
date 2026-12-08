#include "game/class_field_lookups.h"
typedef struct {
    u16 id;
    u8 equipped;
    u8 count;
} StockEntry;
extern StockEntry g_equipment_inventory[];
int D_8016B6FC(int);
s32 func_001B5FE0(void) {
    u16 ids[4];
    s32 i;
    ids[0] = D_8016DF88(0x24, 0x24);
    ids[1] = D_8016DFDC(0x24, 0x24);
    ids[2] = D_8016E030(0x24, 0x24);
    ids[3] = D_8016E084(0x24, 0x24);
    for (i = 0; i < 4; i++) {
        if (ids[i] != 0) {
            u16 s = D_8016B6FC(ids[i]);
            if (s >= 0x117 || !(g_equipment_inventory[s].count > g_equipment_inventory[s].equipped)) {
                return 0;
            }
        }
    }
    return 1;
}
