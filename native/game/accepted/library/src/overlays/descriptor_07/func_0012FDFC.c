typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef struct {
    u16 flags;
    u8 pref;
    u8 unk03[0x21];
} LocationRec;
extern LocationRec g_stage_site_records[];
extern u8 g_chaos_frame;
void func_0012FDFC(s32 loc) {
    s32 v;
    if (g_stage_site_records[loc].pref != 0xFF) {
        v = g_chaos_frame - 2;
        if (v > 100) {
            v = 100;
        } else if (v < 0) {
            v = 0;
        }
        g_chaos_frame = v;
    }
}
