#include "game/army_org.h"

void army_org_play_sound_effect(s32 k);
s32 func_000b246c(void);
typedef struct {
    s8 v[5][4];
} Moves7D;
extern Moves7D D_801EFF58;
void army_org_play_sound_effect(s32 se);
void func_000c8c60(u16 legion) {
    Moves7D t = D_801EFF58;
    s32 d = func_000b246c();
    s32 to;
    u16 cur;
    if (d >= 0) {
        cur = (*(u16 *)((u8 *)(g_army_org_workspace) + (0x198)));
        to = t.v[cur][d];
        if (to >= 0) {
            if (cur != to) {
                army_org_play_sound_effect(2);
            }
            (*(u16 *)((u8 *)(g_army_org_workspace) + (0x198))) = to;
        }
    }
}
