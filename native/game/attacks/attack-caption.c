#include "battle-state.h"
#include "game/battle_image_record.h"
/* Battle caption integration. Native setup/frame/palette drawing is retained.
 * The native frame callback uses a pre-rendered label, not the supplied text.
 * Keep the action identity per side so identical names may have independent art. */
typedef struct {
    u32 first;
    u32 second;
} CaptionDrawCommand;
typedef struct {
    u8 prefix[0x530];
    const char *row;
} CaptionText;
typedef struct {
    u8 prefix[0x2c];
    s32 x, y;
    u8 gap34[0xd0 - 0x34];
    CaptionText *text;
} CaptionNode;
typedef struct {
    u8 prefix[0x27];
    u8 action;
} CaptionLogEntry;
typedef struct {
    u8 signature[8];
    u32 version, count, reserved;
    void **images;
} CaptionDirectory;
typedef struct {
    u8 reserved[0x5748 - 0x56c4];
    CaptionNode *nodes[2];
} CaptionWindows;
extern const CaptionDirectory lc_caption_data;
typedef struct {
    CaptionNode *node;
    u32 identity;
} CaptionSlot;
/* Store ID + 1 so zero identifies an unassigned caption. */
typedef struct {
    u32 pending, active;
    CaptionSlot slots[2];
} CaptionState;
typedef char CaptionStateSize[sizeof(CaptionState) == 24 ? 1 : -1];
extern CaptionState lc_caption_state;
extern CaptionDrawCommand *g_display_list_cursor;
extern CaptionDrawCommand D_80186BD0[];
extern u8 *D_801D0830;
extern void lc_original_caption_setup(const char *, int);
extern void *lc_original_caption_image(int);
extern void lc_original_caption_log_draw(void *, int, int);
extern void battle_show_attack_name_panel(const char *, int);
extern int strcmp_0002c9e0(const char *, const char *);
extern u8 attack_get_effective_element(int, int, int, int, u16);
extern int battle_get_attack_label_index(u32);
extern u8 *battle_scene_get_cached_attack_label(u32);
extern void *battle_scene_get_cached_resource(int);
extern u32 func_00201E9C(int, u32);
extern void func_001F8DDC(BattleImageRecord *, int, int, int, int, int, int);
extern void func_001F913C(BattleImageRecord *, int, int);

#define CAP_FIELD(value, shift, width) (((u32)(value) & ((1u << (width)) - 1)) << (shift))
#define CAP_X(x) CAP_FIELD((x) * 4, 12, 12)
#define CAP_Y(y) CAP_FIELD((y) * 4, 0, 12)
#define CAP_PAIR(a, b)                                                                             \
    {                                                                                              \
        CaptionDrawCommand *cmd = g_display_list_cursor++;                                         \
        cmd->first = (a);                                                                          \
        cmd->second = (b);                                                                         \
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
    u32 count = lc_caption_data.count;
    for (i = 1; i < (int)count; i++)
        if (equal(name, attack_get_name(i)))
            return i + 1;
    return 0;
}
void lc_attack_caption_name(int id, int side) {
    lc_caption_state.pending = id + 1;
    battle_show_attack_name_panel(attack_get_name(id), side);
    lc_caption_state.pending = 0;
}
void lc_caption_setup(const char *name, int side) {
    char bounded[64];
    int i;
    int slot = side ? 0 : 1;
    CaptionSlot *current = &lc_caption_state.slots[slot];
    CaptionSlot *other = &lc_caption_state.slots[!slot];
    u32 identity = lc_caption_state.pending ? lc_caption_state.pending : identify(name);
    /* Native per-side text buffers are 64 bytes; the editor permits 128-byte
     * names. Artwork retains the full name and identity even when this legacy
     * lookup string must be truncated. */
    for (i = 0; i < 63 && name[i]; ++i)
        bounded[i] = name[i];
    bounded[i] = 0;
    lc_original_caption_setup(bounded, side);
    current->node = ((CaptionWindows *)g_battle_scene_context->field_56C4)->nodes[slot];
    /* An expired opposite-side window can be recycled at the same address. */
    if (other->node == current->node)
        other->node = 0;
    current->identity = identity;
}
/* Compiled C replacement for accepted func_001F265C (battle caption renderer).
 * Scans all 1..254 attack entries in lc_attack_records and sets lc_caption_state.active
 * so palette and artwork lookups follow the exact queued action identity. */
void lc_caption_draw(CaptionNode *node) {
    static const u8 palette_map[15] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 1, 2, 3, 4, 1, 2};
    u32 previous = lc_caption_state.active;
    int x = node->x;
    int y = node->y;
    const char *row0 = node->text->row;
    int attack;
    u8 palette;
    BattleImageRecord *frame;
    lc_caption_state.active =
        node == lc_caption_state.slots[0].node   ? lc_caption_state.slots[0].identity
        : node == lc_caption_state.slots[1].node ? lc_caption_state.slots[1].identity
                                                 : 0;
    for (attack = 1; attack < 255; attack++) {
        const char *name = lc_attack_records[attack].name;
        if (name && strcmp_0002c9e0(name, row0) == 0)
            break;
    }
    palette = attack < 255 ? attack_get_effective_element((u8)attack, 0, 0, 0, 0) : 8;
    palette = palette < 15 ? palette_map[palette] : 8;
    CAP_PAIR(0xDE000000u, (u32)D_80186BD0);
    frame = (BattleImageRecord *)battle_scene_get_cached_resource(0x3950C4);
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xED000000u, 0x004FC3BCu);
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE200001Cu, 0x00504240u);
    CAP_PAIR(0xE2001E01u, 0);
    func_001F8DDC(frame, 0, 0, 7, frame->h, x - 7, y - 4);
    func_001F8DDC(frame, 17, 0, 8, frame->h, x + 90, y - 4);
    CAP_PAIR(0xFD180000u | ((func_00201E9C(frame->siz, frame->w) - 1) & 0xFFFu), (u32)frame->data);
    CAP_PAIR(0xF5180400u, 0x07000030u);
    CAP_PAIR(0xE6000000u, 0);
    CAP_PAIR(0xF4020000u, 0x0703C000u | CAP_Y(frame->h - 1));
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xF5180400u, 0x30u);
    CAP_PAIR(0xF2020000u, 0x3C000u | CAP_Y(frame->h - 1));
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE4000000u | CAP_X(x + 90) | CAP_Y((y - 4) + frame->h), CAP_X(x) | CAP_Y(y - 4));
    CAP_PAIR(0xE1000000u, 0x01000000u);
    CAP_PAIR(0xF1000000u, 0x04000400u);
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE200001Cu, 0x0F0A4000u);
    CAP_PAIR(0xE2001E01u, 1u);
    x = node->x;
    y = node->y;
    CAP_PAIR(0xE7000000u, 0);
    CAP_PAIR(0xE3001001u, 0x8000u);
    CAP_PAIR(0xFD100000u, (u32)(D_801D0830 + palette * 8));
    CAP_PAIR(0xE8000000u, 0);
    CAP_PAIR(0xF5000100u, 0x07000000u);
    CAP_PAIR(0xE6000000u, 0);
    CAP_PAIR(0xF0000000u, 0x0703C000u);
    CAP_PAIR(0xE7000000u, 0);
    func_001F913C((BattleImageRecord *)battle_scene_get_cached_attack_label(
                      (u32)battle_get_attack_label_index((u32)attack)),
                  x, y + 1);
    lc_caption_state.active = previous;
}
/* The animations-off action log has its own frame owner. Its entry already
 * stores the actual action ID; it never creates an animated caption window. */
void lc_caption_log_draw(CaptionLogEntry *entry, int x, int y) {
    u32 previous = lc_caption_state.active;
    lc_caption_state.active = entry->action + 1;
    lc_original_caption_log_draw(entry, x, y);
    lc_caption_state.active = previous;
}
void *lc_caption_image(int slot) {
    u32 id = lc_caption_state.active;
    if (id && id <= lc_caption_data.count && lc_caption_data.version >= 7) {
        void **table = lc_caption_data.images;
        if (table && table[id - 1])
            return (void *)table[id - 1];
    }
    return lc_original_caption_image(slot);
}

/* The native caption scan can find a different action sharing this name.
 * Palette selection must follow the actual queued action, just like its art. */
extern unsigned char lc_original_caption_element(int, int, int, int, unsigned short);
unsigned char lc_caption_element(int id, int a, int b, int c, unsigned short d) {
    if (lc_caption_state.active)
        id = (int)lc_caption_state.active - 1;
    return lc_original_caption_element(id, a, b, c, d);
}
