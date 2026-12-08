typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef struct {
    u16 id;
    u8 equipped;
    u8 count;
} StockEntry;
extern StockEntry g_equipment_inventory[];
int D_8016B6FC(int);
void func_00131B50(u16 v) {
    s32 i;
    if (v != 0) {
        i = (unsigned short)D_8016B6FC((unsigned short)(v));
        if (i == 0x1FF) {
            for (i = 0; i < 0x116; i++) {
                if (g_equipment_inventory[i].id == 0) {
                    g_equipment_inventory[i].id = v;
                    g_equipment_inventory[i].equipped++;
                    g_equipment_inventory[i].count++;
                    break;
                }
            }
        } else {
            g_equipment_inventory[i].equipped++;
            g_equipment_inventory[i].count++;
        }
        if (g_equipment_inventory[i].count >= 100) {
            g_equipment_inventory[i].count = 99;
        }
        if (g_equipment_inventory[i].equipped >= 100) {
            g_equipment_inventory[i].equipped = 99;
        }
    }
}
