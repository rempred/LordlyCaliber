struct Panel;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
extern u8 *g_cutscene_panel_position_state;
extern u16 D_800E8100;
int cutscene_panel_commit_selection(struct Panel *);
int cutscene_panel_commit_selection(struct Panel *);
s32 func_00299324(struct Panel *o) {
    u8 *s = g_cutscene_panel_position_state;
    s32 r = -1;
    if (s[0x23C] == 0) {
        return cutscene_panel_commit_selection(o);
    }
    if ((*(s16 *)((u8 *)(o) + (0x18))) < 0xDF) {
        (*(s16 *)((u8 *)(o) + (0x18))) += 0x20;
        return -1;
    }
    if (D_800E8100 & 0x8000) {
        /* KMC barrier: preserves r vs s register allocation. */
        do {
            r = 0;
        } while (0);
    } else if ((D_800E8100 & 0x4000) || s[0x23E] != s[0x23D]) {
        r = cutscene_panel_commit_selection(o);
    }
    return r;
}
