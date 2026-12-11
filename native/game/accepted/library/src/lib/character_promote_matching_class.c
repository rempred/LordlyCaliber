typedef unsigned char u8;
typedef signed int s32;
extern struct { u8 v; u8 pad[55]; } D_80193BD1[];
extern struct { u8 v; u8 pad[55]; } D_80193BD2[];
u8 class_ids_are_equivalent(u8 a, u8 b);
static inline s32 func_000484c0(u8 c) {
    s32 r = 0;
    if ((u8)(c - 0x2D) < 2 || c == 0x2F || (u8)(c - 0x24) < 2 || c == 0x30) {
        r = 1;
    }
    return r;
}
extern u8 g_player_character_records[][0x38];
void character_replace_default_equipment(u8 *c);
void character_promote_matching_class(u8 v, u8 cls, u8 base) {
    u8 i;
    for (i = 1; i < 100; i++) {
        if (func_000484c0(D_80193BD2[i].v) == 0) {
            if (class_ids_are_equivalent(D_80193BD1[i].v, v) == 1) {
                D_80193BD2[i].v = cls;
                D_80193BD1[i].v = base;
                character_replace_default_equipment(g_player_character_records[i]);
            }
        }
    }
}
