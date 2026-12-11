#include "game/ovl_17_records.h"
#include "game/class_field_lookups.h"
typedef struct {
    u16 id;
    u8 equipped;
    u8 count;
} Stock6D3;
extern Stock6D3 g_equipment_inventory[];
typedef struct {
    u8 b[0x38];
} Char6D3;
extern Char6D3 D_80193BC0_copy[];
int D_8016B6FC(int);
static inline u16 FreeStock6D3(void) {
    s32 i;
    for (i = 0; i < 0x116; i++) {
        if (g_equipment_inventory[i].id == 0) {
            return i;
        }
    }
    return 0x1FF;
}
void func_0006d634(u8 *src, s32 n) {
    s32 i;
    s32 j;
    for (i = 0; i < n; i++) {
        g_equipment_inventory[i].id = *(u16 *)(src + i * 4);
        g_equipment_inventory[i].count = (src + i * 4)[2];
    }
    for (i = 0; i < 100; i++) {
        u8 cls = D_80193BC0_copy[i].b[0x11];
        u8 base = D_80193BC0_copy[i].b[0x12];
        if (cls == 0) {
            continue;
        }
        for (j = 0; j < 4; j++) {
            u16 id = g_class_default_equipment_getters[j](cls, base);
            u16 s;
            if (id == 0) {
                continue;
            }
            s = D_8016B6FC(id);
            if (s == 0x1FF) {
                s = FreeStock6D3();
            }
            g_equipment_inventory[s].id = id;
            g_equipment_inventory[s].equipped++;
            g_equipment_inventory[s].count++;
        }
    }
}
