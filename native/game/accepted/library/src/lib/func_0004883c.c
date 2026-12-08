typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
s32 D_8016B6FC(s32 a);
typedef struct { u16 id; u8 count; u8 unk3; } InvEntry;
extern InvEntry g_equipment_inventory[];
s32 func_0004883c(u16 id) {
    u16 slot = D_8016B6FC(id);
    if (slot < 278) {
        return g_equipment_inventory[slot].unk3 - g_equipment_inventory[slot].count;
    }
    return 0;
}
