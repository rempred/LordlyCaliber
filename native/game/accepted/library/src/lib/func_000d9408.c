#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/menu_cursor_stack.h"

extern u8 D_801939D6;
void func_000b1f00(void);
void func_000b1f24(u8 first, u8 second);
s32 func_000b246c(void);
void func_000b4a70(s32 message);
void func_000b4bb8(void);
void func_000b876c(s16 x, s16 y, s8 enabled);
void func_000b8a94(void);
void func_000BA2C0(s32 type, s32 mode);
u16 func_000c4380(void);
void func_000c4a40(void *buffer, s32 mode);
void func_000ad6e0(s32 index, s32 rows, u8 both);
void func_000ada30(s32 index, s32 mode);

typedef struct {
    u8 reserved_00[0x50];
    s32 position;
    s32 count;
    s32 field_58;
} ArmyOrgMenuPage;

#define HALF(base, off) (*(u16 *)((base) + (off)))
#define WORD(base, off) (*(s32 *)((base) + (off)))
#define PHASE(base) (*(s16 *)((base) + 0x122))
#define PAGE_INDEX(base) WORD(base, 0x1BD0)
#define PAGE(base) (((ArmyOrgMenuPage *)((base) + 0x1AB8))[PAGE_INDEX(base)])
#define LEGION(base) (((ArmyOrgWorkspace *)(base))->legions[HALF(base, 0x18E)])

static inline s32 *page_position(u8 *base)
{
    s32 page_offset = PAGE_INDEX(base) * (s32)sizeof(ArmyOrgMenuPage);
    u8 *address = base + page_offset;
    return (s32 *)(address + 0x1B08);
}

void func_000d9408(void)
{
    u8 *menu = g_army_org_workspace;
    ArmyOrgMenuPage *page;
    s32 direction;
    s32 done;
    u16 previous_legion;
    u16 buttons;

    switch (PHASE(menu)) {
    case 0:
        if (!((ArmyOrgWorkspace *)menu)->legion_count) {
            PHASE(menu) = 99;
            func_000b4a70(0x4000A);
        } else {
            PHASE(menu)++;
            func_000b4a70(0x50014);
        }
        break;
    case 1:
        HALF(menu, 0x136) = 8;
        HALF(menu, 0x156) = 0;
        func_000BA2C0(0, 4);
        g_army_org_workspace[0x14D] = 0;
        g_army_org_workspace[0x609] = 3;
        HALF(g_army_org_workspace, 0x130) = 8;
        PHASE(g_army_org_workspace)++;
        /* fall through */
    case 2:
        func_000c4380();
        func_000b8a94();
        PHASE(g_army_org_workspace)++;
        break;
    case 3:
        buttons = D_800E8100;
        if (buttons & 0x1000) {
            D_801939D6 = HALF(menu, 0x18E);
            func_000c4a40(menu + 0x610, 4);
            func_000ae30c(13, 1, 0);
        } else if (buttons & 0x4000) {
            army_org_play_sound_effect(1);
            PHASE(g_army_org_workspace) = 99;
        } else if (buttons & 0x8000) {
            if (LEGION(menu).flags & 0x10) {
                func_000b4a70(0x4005D);
            } else {
                army_org_play_sound_effect(6);
                WORD(g_army_org_workspace, 0x144) = 180;
                PAGE_INDEX(g_army_org_workspace)++;
                func_000ad6e0(PAGE_INDEX(g_army_org_workspace), 6, 0);
                *page_position(g_army_org_workspace) = LEGION(g_army_org_workspace).field_07 - 1;
                HALF(g_army_org_workspace, 0x1BCC) = 1;
                func_000b876c(32, 32, 1);
                PHASE(g_army_org_workspace)++;
                if (g_army_org_workspace[0x9E]) {
                    g_army_org_workspace[0x9E] = 0;
                    func_000b4a70(0x50008);
                }
            }
        } else {
            func_000b1f00();
        }
        break;
    case 4:
        done = 0;
        page = &PAGE(menu);
        direction = func_000b246c();
        if (direction == 3) {
            if (++page->position >= page->count) {
                page->position = 0;
            }
            army_org_play_sound_effect(2);
        } else if (direction == 2) {
            if (--page->position < 0) {
                page->position = page->count - 1;
            }
            army_org_play_sound_effect(2);
        } else if (D_800E8100 & 0x1000) {
            army_org_play_sound_effect(16);
            func_000b4a70(page->position | 0x120000);
        } else if (D_800E8100 & 0x8000) {
            if (LEGION(g_army_org_workspace).flags & 0x10) {
                func_000b4a70(0x4005D);
            } else {
                army_org_play_sound_effect(0);
                LEGION(g_army_org_workspace).field_07 = page->position + 1;
                done = 1;
            }
        } else if (D_800E8100 & 0x4000) {
            army_org_play_sound_effect(1);
            done = 1;
        } else if (func_000b246c() < 0) {
            previous_legion = HALF(g_army_org_workspace, 0x18E);
            func_000b1f24(0, 1);
            if (previous_legion != HALF(g_army_org_workspace, 0x18E)) {
                *page_position(g_army_org_workspace) = LEGION(g_army_org_workspace).field_07 - 1;
            }
        }
        if (done) {
            func_000b876c(0, 0, 0);
            HALF(g_army_org_workspace, 0x1BCC) = 0;
            PAGE_INDEX(g_army_org_workspace)--;
            PHASE(g_army_org_workspace)--;
        }
        break;
    case 99:
        PAGE_INDEX(menu) = 1;
        HALF(menu, 0x1BCC) = 0;
        *page_position(menu) = 3;
        func_000ada30(PAGE_INDEX(menu), 3);
        func_000b4bb8();
        break;
    }
}
