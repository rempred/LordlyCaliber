typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef struct {
    u16 id;
    u8 equipped;
    u8 count;
} StockEntry;
extern StockEntry g_item_inventory[];
u16 func_000bceb0(void) {
    u16 n = 0;
    s32 i;
    for (i = 0; i < 0x28; i++) {
        if (g_item_inventory[i].id != 0) {
            n++;
        }
    }
    return n;
}
