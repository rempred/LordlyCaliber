#include "game/army_org.h"

typedef struct {
    u16 id;
    u8 equipped;
    u8 count;
} StockEntry;
unsigned char func_00195410_helper(int);
extern StockEntry g_equipment_inventory[];

u16 func_000bc718(u16 k) {
    u16 n = 0;
    s32 i;
    u8 c;
    u16 *out;
    if (k == 0) {
        return 0;
    }
    c = func_00195410_helper(k);
    out = (u16 *)ARMY_ORG_WORKSPACE->list_entries;
    for (i = 0; i < 0x116; i++) {
        if (g_equipment_inventory[i].id != 0 && g_equipment_inventory[i].count != 0 && func_00195410_helper(g_equipment_inventory[i].id) == c) {
            n++;
            *out++ = i;
        }
    }
    *out = 0;
    return n;
}
