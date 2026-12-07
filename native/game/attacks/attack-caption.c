/* Battle caption integration. Native setup/frame/palette drawing is retained.
 * The native frame callback uses a pre-rendered label, not the supplied text.
 * Keep the action identity per side so identical names may have independent art. */
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef struct {
    u32 first;
    u32 second;
} CaptionDrawCommand;
typedef struct {
    u8 unk0[4];
    u16 w;
    u16 h;
} CaptionSize1F;
extern u8 lc_caption_data[];
extern u32 lc_caption_state[]; /* pending ID+1, active ID+1, two node/ID pairs */
extern u8 lc_attack_records[];
extern void *D_801CE8BC;
extern CaptionDrawCommand *D_800E9BA0;
extern CaptionDrawCommand D_80186BD0[];
extern u8 *D_801D0830;
extern void lc_original_caption_setup(const char *, int);
extern void *lc_original_caption_image(int);
extern void lc_original_caption_log_draw(void *, int, int);
extern void func_001F2BC0(const char *, int);
extern const char *func_00044340(int);
extern int func_0002C9E0(const char *, const char *);
extern u8 func_00044370(int, int, int, int, u16);
extern int func_00201B18(u32);
extern u8 *func_001F0C24(u32);
extern void *func_001F0A9C(int);
extern u32 func_00201E9C(int, u32);
extern void func_001F8DDC(CaptionSize1F *, int, int, int, int, int, int);
extern void func_001F913C(CaptionSize1F *, int, int);

#define CAP_FIELD(value, shift, width) (((u32)(value) & ((1u << (width)) - 1)) << (shift))
#define CAP_X(x) CAP_FIELD((x) * 4, 12, 12)
#define CAP_Y(y) CAP_FIELD((y) * 4, 0, 12)
#define CAP_PAIR(a, b) { \
    CaptionDrawCommand *cmd = D_800E9BA0++; \
    cmd->first = (a); \
    cmd->second = (b); \
}
static int equal(const char *a, const char *b) {
    int i;
    for (i = 0; i < 129; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static int identify(const char *name) {
    int i;
    u32 count = *(u32 *)(lc_caption_data + 12);
    for (i = 1; i < (int)count; i++)
        if (equal(name, func_00044340(i)))
            return i + 1;
    return 0;
}
void lc_attack_caption_name(int id, int side) {
    lc_caption_state[0] = id + 1;
    func_001F2BC0(func_00044340(id), side);
    lc_caption_state[0] = 0;
}
void lc_caption_setup(const char *name, int side) {
    char bounded[64];
    int i;
    u32 slot = side ? 2 : 4;
    u32 identity = lc_caption_state[0] ? lc_caption_state[0] : identify(name);
    /* Native per-side text buffers are 64 bytes; the editor permits 128-byte
     * names. Artwork retains the full name and identity even when this legacy
     * lookup string must be truncated. */
    for (i = 0; i < 63 && name[i]; ++i)
        bounded[i] = name[i];
    bounded[i] = 0;
    lc_original_caption_setup(bounded, side);
    lc_caption_state[slot] = *(u32 *)((u8 *)D_801CE8BC + (side ? 0x5748 : 0x574c));
    /* An expired opposite-side window can be recycled at the same address. */
    if (lc_caption_state[side ? 4 : 2] == lc_caption_state[slot])
        lc_caption_state[side ? 4 : 2] = 0;
    lc_caption_state[slot + 1] = identity;
}
/* Compiled C replacement for accepted func_001F265C (battle caption renderer).
 * Scans all 1..254 attack entries in lc_attack_records and sets lc_caption_state[1]
 * so palette and artwork lookups follow the exact queued action identity. */
void lc_caption_draw(void *node) {
    static const u8 palette_map[15] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 1, 2};
    u32 previous = lc_caption_state[1];
    int x = *(int *)((u8 *)node + 0x2C);
    int y = *(int *)((u8 *)node + 0x30);
    const char *row0 = *(const char **)(*(u8 **)((u8 *)node + 0xD0) + 0x530);
    int attack;
    u8 palette;
    CaptionSize1F *frame;
    lc_caption_state[1] = (u32)node == lc_caption_state[2]   ? lc_caption_state[3]
                          : (u32)node == lc_caption_state[4] ? lc_caption_state[5]
                                                             : 0;
    for (attack = 1; attack < 255; attack++) {
        const char *name = *(const char **)(lc_attack_records + attack * 16);
        if (name && func_0002C9E0(name, row0) == 0)
            break;
    }
    palette = attack < 255 ? func_00044370((u8)attack, 0, 0, 0, 0) : 8;
    palette = palette < 15 ? palette_map[palette] : 8;
    CAP_PAIR(0xDE000000u, (u32)D_80186BD0);
    frame = (CaptionSize1F *)func_001F0A9C(0x3950C4);
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xED000000u, 0x004FC3BCu);
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE200001Cu, 0x00504240u);
    CAP_PAIR(0xE2001E01u, 0);
    func_001F8DDC(frame, 0, 0, 7, frame->h, x - 7, y - 4);
    func_001F8DDC(frame, 17, 0, 8, frame->h, x + 90, y - 4);
    CAP_PAIR(0xFD180000u | ((func_00201E9C(frame->unk0[3], frame->w) - 1) & 0xFFFu),
             (u32)(frame + 1));
    CAP_PAIR(0xF5180400u, 0x07000030u);
    CAP_PAIR(0xE6000000u, 0);
    CAP_PAIR(0xF4020000u, 0x0703C000u | CAP_Y(frame->h - 1));
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xF5180400u, 0x30u);
    CAP_PAIR(0xF2020000u, 0x3C000u | CAP_Y(frame->h - 1));
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE4000000u | CAP_X(x + 90) | CAP_Y((y - 4) + frame->h),
             CAP_X(x) | CAP_Y(y - 4));
    CAP_PAIR(0xE1000000u, 0x01000000u);
    CAP_PAIR(0xF1000000u, 0x04000400u);
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE200001Cu, 0x0F0A4000u);
    CAP_PAIR(0xE2001E01u, 1u);
    x = *(int *)((u8 *)node + 0x2C);
    y = *(int *)((u8 *)node + 0x30);
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE3001001u, 0x8000u);
    CAP_PAIR(0xFD100000u, (u32)(D_801D0830 + palette * 8));
    CAP_PAIR(0xE8000000u, 0);
    CAP_PAIR(0xF5000100u, 0x07000000u);
    CAP_PAIR(0xE6000000u, 0);
    CAP_PAIR(0xF0000000u, 0x0703C000u);
    CAP_PAIR(0xE7000000u, 0);
    func_001F913C((CaptionSize1F *)func_001F0C24((u32)func_00201B18((u32)attack)), x, y + 1);
    lc_caption_state[1] = previous;
}
/* The animations-off action log has its own frame owner. Its entry already
 * stores the actual action ID; it never creates an animated caption window. */
void lc_caption_log_draw(void *entry, int x, int y) {
    u32 previous = lc_caption_state[1];
    lc_caption_state[1] = *((u8 *)entry + 0x27) + 1;
    lc_original_caption_log_draw(entry, x, y);
    lc_caption_state[1] = previous;
}
void *lc_caption_image(int slot) {
    u32 id = lc_caption_state[1];
    if (id && id <= *(u32 *)(lc_caption_data + 12) && *(u32 *)(lc_caption_data + 8) >= 7) {
        u32 *table = *(u32 **)(lc_caption_data + 20);
        if (table && table[id - 1])
            return (void *)table[id - 1];
    }
    return lc_original_caption_image(slot);
}

/* The native caption scan can find a different action sharing this name.
 * Palette selection must follow the actual queued action, just like its art. */
extern unsigned char lc_original_caption_element(int,int,int,int,unsigned short);
unsigned char lc_caption_element(int id,int a,int b,int c,unsigned short d) {
    if(lc_caption_state[1]) id=(int)lc_caption_state[1]-1;
    return lc_original_caption_element(id,a,b,c,d);
}
