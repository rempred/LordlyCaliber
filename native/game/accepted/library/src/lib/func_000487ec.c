typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
s32 D_8016B738(s32 a);
typedef struct { u16 id; u8 count; u8 unk3; } InvEntry;
extern InvEntry g_item_inventory[];
s32 func_000487ec(u8 id) {
    u16 slot = D_8016B738(id);
    if (slot < 40) {
        return g_item_inventory[slot].unk3 - g_item_inventory[slot].count;
    }
    return 0;
}
