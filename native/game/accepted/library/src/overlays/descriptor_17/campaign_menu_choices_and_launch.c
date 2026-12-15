/*
 * Run the campaign menu from opening text through scene selection.
 * func_0006b488 routes choices to army presets or story setup and saves
 * the menu position for a return visit.
 */
#include "overlays/descriptor_18_panels.h"
#include "game/ovl_17_menus.h"
#include "game/ovl_17_records.h"
#include "game/sound_channel_services.h"

typedef struct { s32 used; u8 b[0x58]; } ScriptRes;
typedef struct { u8 key, value; } ChoicePair;
typedef struct { u8 key; u8 padding[3]; s32 text; } ChoiceText;
typedef struct { u8 first, second, mode; } ChoiceMode;
typedef struct { u16 words[9]; } SavedSelection;

extern volatile u16 D_800C4C26;
extern volatile u16 D_8019C904;
extern s8 D_8019C8FC;
extern MenuItems D_8019C2C4[];
extern s32 D_8019C2C8[];
extern s32 *D_8019C374[];
extern s32 D_8019C384[], D_8019C394[], D_8019C2E4[];
extern s32 D_8019C210[], D_8019C224[];
extern u8 D_8019C220[], D_8019C238[], D_8019C240[], D_8019C244[], D_8019C790[];
extern ChoicePair D_8019C3A4[];
extern ChoiceText D_8019C3BC[];
extern ChoiceMode D_8019C3EC[];
extern u8 *D_8019C8E0;
extern s32 D_8019C8E4, D_8019C91C, D_8019C920, D_80186FF0, g_player_goth;
extern u16 D_8019C918, D_800E8100;
extern u16 D_8019C91A;
extern s16 D_8019C924;
extern u8 D_801936B2, D_801936B3, D_801936B4, D_801936B5, D_801936B6;
extern u8 D_80196AEC, D_8022A820, D_8022A821, D_801969B4, D_80197AFC;
extern u8 D_801951A0, D_80196A9A, D_80197AE6, D_8019C8E8;
extern SavedSelection D_800E9C08, D_801976F8;
extern SoundChannel g_bgm_sound_channel;

void bzero(void *destination, unsigned int size);
u16 func_0004f3c8(s8 *text);
Panel *func_0005219c(Panel *panel, s16 x0, s16 y0, s16 x1, s16 y1);
void func_00052284(Panel *panel);
void event_flag_set(s32 flag, s32 value);
void story_event_free_programs(void);
s32 func_0004813C(s32 value);
void story_event_reset_context(void);
void story_event_reload_programs(void);
void func_00049510(void);
void func_00049574(u8 mode);
void panel_destroy_all(void);
void func_001BA074(u16 id, u8 value);
ScriptRes *func_001BF274(u32 id);
int func_001BF530(void *state);
void func_001BF540(u8 *state, s32 text);
void func_001C0F10(s32 id);
void func_001C0FC8(u8 *state, s32 resource, s32 b, s32 flags);
void func_001C1024(u32 id, s32 value);
void func_0003fd74(SoundChannel *channel, s32 value);
void func_0003FE14(SoundChannel *channel, s32 value);

static inline void set_menu_text(u32 resource, s32 item)
{
    u8 *text = D_8019C8E0 + ((s32 *)D_8019C8E0)[item];
    func_001BF540((u8 *)func_001BF274(resource), (s32)text);
}

static inline void script_flags(s32 enabled)
{
    u8 *script = (u8 *)func_001BF274(0);
    if (enabled) {
        script[15] = (script[15] | 2) & ~0x40;
    } else {
        script[15] = (script[15] & ~2) | 0x40;
    }
}

static inline s32 move_script_up(void)
{
    Panel *panel = (Panel *)func_001BF274(0)->used;
    s32 done = 0;
    if (!(panel->field26 & 4)) {
        if (panel->field38 >= 231) {
            func_0005219c(panel, panel->field2C, panel->field30 - 8, panel->field34, panel->field38 - 8);
        } else {
            func_0005219c(panel, panel->field2C, 170, panel->field34, 222);
            done = 1;
        }
    }
    return done;
}

static inline s32 widest_item(void)
{
    s32 i;
    s32 max_width = 0;
    for (i = 0; i < D_8019C8F0.count; i++) {
        u16 width = func_0004f3c8((s8 *)D_8019C8E0 + ((s32 *)D_8019C8E0)[D_8019C8F0.items[i]]);
        if (max_width < width) {
            max_width = width;
        }
    }
    return max_width;
}

static inline void open_list(s32 *items, s32 count, s32 visible, s32 fixed_list)
{
    Panel *parent = D_8019C900.list.panel;
    s16 x = fixed_list ? ((volatile Panel *)parent)->field2C : parent->field2C;
    s32 origin = fixed_list ? ((volatile Panel *)parent)->field30 : parent->field30;
    s32 row_offset = D_8019C900.list.selected * 20 + 8;
    s16 y = origin + row_offset;
    s16 x0 = x + 20, y0 = y - 4, x1 = x + 30, y1 = y;
    s16 list_top = y + 8, list_bottom;
    s32 width;
    s32 list_right;
    bzero(&D_8019C8F0, sizeof(D_8019C8F0));
    D_8019C8F0.items = items;
    D_8019C8F0.count = count;
    D_8019C8F0.visible = visible;
    width = widest_item();
    list_right = (s16)(width + 106);
    list_bottom = list_top + visible * 20 + 4;
    if (list_bottom > 164) {
        list_top += 164 - list_bottom;
        list_bottom = list_top + visible * 20 + 4;
    }
    D_8019C8F0.panel = func_00051eb0(0x401, 8, func_00069900, x0, y0, x1, y1,
                                     76, list_top, list_right, list_bottom);
}

static inline s32 poll_list(s32 group)
{
    s32 result = func_0006a258();
    s8 selected = D_8019C8F0.selected;
    if (D_8019C924 != selected) {
        set_menu_text(0, D_8019C374[group][selected]);
        D_8019C924 = D_8019C8F0.selected;
    }
    return result;
}

static inline s32 resume_state(u8 group)
{
    return D_8019C384[group];
}

void func_0006b488(void)
{
    switch (D_8019C918) {
    case 0:
        D_8019C918++;
        break;
    case 1:
        func_0003fb94(&g_bgm_sound_channel, 3);
        D_8022A820 = 2;
        D_8019C91A = 20;
        D_8019C918++;
        break;
    case 2: {
        u8 *script = func_001C1158(0, D_8019C240, 0xA2, 27, 270, 293, 322, 27, 270, 293, 322);
        func_001C0FC8(script, 0xA3, 0, 1);
        script[0x23] = 3;
        *(s16 *)(script + 0x14) = 4;
        *(s16 *)(script + 0x46) = 4;
        *(s16 *)(script + 0x20) = 0x30;
        func_001C1024(0, 5);
        D_8019C918++;
        break;
    }
    case 3:
        if (move_script_up()) {
            D_8019C918++;
        }
        break;
    case 4:
        set_menu_text(0, D_8019C8E4 ? 6 : 0);
        D_80196AEC |= 1;
        D_8019C918++;
        break;
    case 5:
        if (((func_001BF530(func_001BF274(0)) ^ 1) == 0) && (D_800E8100 & 0xC000)) {
            script_flags(0);
            D_8019C918 = 9;
        }
        break;
    case 6:
        func_0006af64();
        D_8019C918++;
        break;
    case 7:
        func_0003fb94(&g_bgm_sound_channel, 3);
        func_0006b11c();
        D_8019C918++;
        break;
    case 8:
        D_8022A820 = 2;
        script_flags(0);
        D_8019C91A = 20;
        if (D_801936B4) {
            D_8019C918 = resume_state(D_801936B2);
        } else {
            D_8019C918 = 10;
        }
        break;
    case 9:
        bzero(&D_8019C900, sizeof(D_8019C900));
        if (D_8019C8E4) {
            D_8019C900.list.count = 5;
            D_8019C900.list.items = D_8019C224;
            D_8019C900.choices = D_8019C238;
        } else {
            D_8019C900.list.count = 4;
            D_8019C900.list.items = D_8019C210;
            D_8019C900.choices = D_8019C220;
        }
        D_8019C900.list.panel = func_00051eb0(0x400, 8, func_0006a628, 32, 20, 42, 20, 32, 20,
                                              168, D_8019C900.list.count * 20 + 24);
        D_8019C918++;
        break;
    case 10:
        if (!D_8019C900.list.panel->field26) D_8019C918++;
        break;
    case 11:
        D_8019C924 = -1;
        D_8019C91A = 4;
        D_8019C918++;
        break;
    case 12: {
        s32 result = func_0006ae20(1);
        s32 selected = D_8019C900.choices[D_8019C900.list.selected];
        if (D_8019C924 != selected) {
            set_menu_text(0, D_8019C2E4[selected]);
            D_8019C924 = selected;
        }
        if (result == -2) break;
        if (result == 4) {
            D_8019C918 = 13;
            break;
        }
        if (result != -1) {
            D_8019C924 = -1;
            if (result != 2) {
                s32 count, visible;
                D_8019C900.list.flags = (D_8019C900.list.flags | 1) & ~2;
                count = D_8019C2C8[result * 2];
                visible = count > 6 ? 6 : count;
                open_list(D_8019C2C4[result].items, count, visible, 0);
            }
            D_8019C918 = D_8019C394[result];
        }
        break;
    }
    case 13:
        script_flags(1);
        set_menu_text(0, 8);
        D_8019C918++;
        break;
    case 14:
        if (((func_001BF530(func_001BF274(0)) ^ 1) == 0) && (D_800E8100 & 0xC000)) D_8019C918 = 42;
        break;
    case 15:
        if (!D_8019C8F0.panel->field26) D_8019C918++;
        break;
    case 16: {
        s32 result = poll_list(3);
        D_80196AEC &= ~0x20;
        switch (result) {
        case -2:
            func_00052284(D_8019C8F0.panel);
            D_8019C918 = 19;
            break;
        case 0:
            D_801969B4 = 12;
            campaign_menu_build_nine_squad_army();
            D_8019C918 = 20;
            D_80196AEC |= 0x28;
            break;
        case 1:
            D_801969B4 = 12;
            campaign_menu_build_nine_squad_army();
            D_8019C918 = 20;
            break;
        case 2:
            D_80197AFC = 9;
            D_801951A0 = 9;
            D_80196A9A = 50;
            D_8019C920 = 1;
            D_8019C918 = 37;
            break;
        case 3:
            D_801969B4 = 13;
            campaign_menu_build_nine_squad_army();
            D_8019C918 = 20;
            break;
        case 4:
            D_80197AFC = 10;
            D_801951A0 = 10;
            D_80196A9A = 50;
            D_8019C920 = 1;
            D_8019C918 = 37;
            break;
        }
        break;
    }
    case 17:
        if (!D_8019C8F0.panel->field26) D_8019C918++;
        break;
    case 18: {
        s32 result = func_0006a258();
        s8 selected = D_8019C8FC;
        if (D_8019C924 != selected) {
            set_menu_text(0, D_8019C374[1][selected]);
            D_8019C924 = D_8019C8F0.selected;
        }
        if (result == -2) {
            func_00052284(D_8019C8F0.panel);
            D_8019C918++;
        } else if (result != -1) {
            u32 i;
            s32 found = 0;
            for (i = 0; i < 12; i++) {
                if (D_8019C3A4[i].key == result) {
                    D_801969B4 = D_8019C3A4[i].value;
                    found = 1;
                    break;
                }
            }
            if (found) {
                campaign_menu_build_five_squad_army();
                D_8019C918 = 20;
            } else {
                u8 *script = func_001C1158(1, D_8019C244, 0x82, -290, 179, -30, 213, -290, 179, -30, 213);
                script[0x23] = 2;
                func_001BA074(0x5201, 6);
                D_8022A821 = 1;
                D_8019C918 = 22;
            }
        }
        break;
    }
    case 19:
        if (panel_find_by_id(0x401) == 0) {
            D_8019C918 = 11;
            D_8019C904 = D_8019C900.list.flags | 2;
        }
        break;
    case 20:
        D_8019C920 = 2;
        D_8019C91C = 6;
        event_flag_set(11, 1);
        func_0003fd74(&g_bgm_sound_channel, 4);
        D_8019C918++;
        break;
    case 21:
        func_0003fb94(&g_bgm_sound_channel, 6);
        D_8019C918 = 39;
        break;
    case 22:
        func_0003FE14(&g_bgm_sound_channel, 64);
        D_8019C918++;
        /* fall through */
    case 23: {
        Panel *panel = (Panel *)func_001BF274(0)->used;
        s32 done = 0;
        if (!(panel->field26 & 4)) {
            if (panel->field30 < 256) {
                func_0005219c(panel, panel->field2C, panel->field30 + 8, panel->field34, panel->field38 + 8);
            } else {
                done = 1;
            }
        }
        if (done) D_8019C918++;
        break;
    }
    case 24: {
        Panel *panel = (Panel *)func_001BF274(1)->used;
        s32 done = 0;
        if (!(panel->field26 & 4)) {
            if (panel->field2C < 10) {
                func_0005219c(panel, panel->field2C + 20, panel->field30, panel->field34 + 20, panel->field38);
            } else {
                func_0005219c(panel, 30, 179, 290, 213);
                done = 1;
            }
        }
        if (done) {
            D_8019C91A = 4;
            D_8019C918++;
        }
        break;
    }
    case 25: {
        u32 i;
        for (i = 0; i < 6; i++) {
            if (D_8019C3BC[i].key == D_8019C8F0.selected) break;
        }
        set_menu_text(1, D_8019C3BC[i].text);
        D_8019C918++;
        break;
    }
    case 26:
        if (((func_001BF530(func_001BF274(1)) ^ 1) == 0) && (D_800E8100 & 0xC000)) {
            func_001BF540((u8 *)func_001BF274(1), (s32)D_8019C790);
            D_8019C918++;
        }
        break;
    case 27:
        D_8022A821 = 2;
        D_8019C918++;
        break;
    case 28: {
        Panel *panel = (Panel *)func_001BF274(1)->used;
        s32 done = 0;
        if (!(panel->field26 & 4)) {
            if (panel->field2C >= -289) {
                func_0005219c(panel, panel->field2C - 20, panel->field30, panel->field34 - 20, panel->field38);
            } else {
                done = 1;
            }
        }
        if (done) {
            panel_destroy((Panel *)func_001BF274(1)->used);
            func_001C0F10(1);
            D_8019C918++;
        }
        break;
    }
    case 29:
        if (move_script_up()) {
            D_8019C918++;
        }
        break;
    case 30:
        func_0003FE14(&g_bgm_sound_channel, 128);
        D_8019C91A = 2;
        D_8019C918 = 17;
        break;
    case 31:
        if (D_8019C8E4) {
            s32 *items = D_8019C2C4[2].items;
            s32 count = D_8019C2C4[2].count;
            D_8019C904 = (D_8019C904 | 1) & ~2;
            open_list(items, count, count, 1);
            D_8019C918++;
        } else {
            func_0006df34();
            D_80196A9A = 51;
            D_8019C918 = 34;
        }
        break;
    case 32:
        if (!D_8019C8F0.panel->field26) D_8019C918++;
        break;
    case 33:
        switch (poll_list(2)) {
        case -2:
            func_00052284(D_8019C8F0.panel);
            D_8019C918 = 19;
            break;
        case 0:
            func_0006df34();
            D_80196A9A = 51;
            D_8019C918 = 34;
            break;
        case 1:
            func_0006df34();
            D_80196A9A = 52;
            event_flag_set(3, 1);
            D_8019C918 = 34;
            break;
        }
        break;
    case 34:
        D_800E9C08 = D_801976F8;
        D_80197AE6 = 0;
        D_80197AFC = 0;
        D_801951A0 = 0;
        D_8019C920 = 0;
        D_8019C918 = 37;
        D_80196AEC |= 16;
        break;
    case 35:
        if (!D_8019C8F0.panel->field26) D_8019C918++;
        break;
    case 36: {
        s32 result = poll_list(0);
        if (result == -2) {
            func_00052284(D_8019C8F0.panel);
            D_8019C918 = 19;
        } else if (result != -1) {
            s32 row = D_8019C8F0.selected;
            D_80197AFC = D_8019C3EC[row].first;
            D_801951A0 = D_8019C3EC[row].second;
            D_80196A9A = D_8019C3EC[row].mode;
            D_8019C920 = 1;
            g_player_goth = 10000;
            D_8019C918 = 37;
        }
        break;
    }
    case 37:
        D_8019C91C = 2;
        func_0003fd74(&g_bgm_sound_channel, 4);
        event_flag_set(11, 1);
        event_flag_set(5, 1);
        event_flag_set(6, 1);
        event_flag_set(7, 1);
        event_flag_set(8, 1);
        D_80186FF0 = 0;
        story_event_reset_context();
        story_event_reload_programs();
        func_0004813C(1);
        story_event_free_programs();
        D_8019C918++;
        break;
    case 38:
        D_8019C918 = 39;
        break;
    case 39: {
        s32 selected_row = D_8019C900.list.selected;
        s16 row = (s8)selected_row;
        u8 choice = D_8019C900.choices[row];
        u8 flags = D_8019C900.list.flags;
        u8 selected = D_8019C8F0.selected;
        u16 next = D_8019C918 + 1;
        u8 first = D_8019C8F0.first;
        D_801936B2 = choice;
        D_801936B3 = row;
        D_801936B5 = selected;
        D_801936B6 = first;
        D_801936B4 = flags & 1;
        D_8022A820 = 1;
        D_8019C91A = 10;
        D_8019C918 = next;
        break;
    }
    case 40:
        D_8019C8E8 = 1;
        panel_destroy_all();
        func_00049574(D_8019C920);
        D_800C4C26 = D_8019C91C;
        D_8019C918++;
        break;
    case 42:
        func_0003fd74(&g_bgm_sound_channel, 4);
        func_00049510();
        D_800E9C08 = D_801976F8;
        D_8022A820 = 1;
        D_8019C91A = 10;
        D_8019C918++;
        break;
    case 43:
        D_8019C8E8 = 1;
        panel_destroy_all();
        D_800C4C26 = 0xFFFE;
        D_8019C918++;
        break;
    case 44:
        break;
    }
}
