#include "game/cold_boot_loader_panels.h"
#include "game/panel_constructor.h"
#include "game/unit_record_lookup.h"

#include "game/ovl09_menu.h"
#include "game/army_records.h"
#include "game/map_unit.h"

extern s32 D_801F3658;
extern u8 D_800E7A32[], D_80214EB8, D_80214EB9;
extern u16 *D_800C4BDC, *D_800C4C4C;
void func_00155CC8(void);
void func_00155CF0(void);
void func_0015DF10(u32);
s32 func_0005c110(s32);
s32 func_0005c140(s32);
void func_0005c184(s32);
void func_0005c190(void);

#define STATE D_80213670
#define REFRESH() { \
    STATE->count = func_00155D14(STATE->entries, STATE->group); \
    STATE->current = func_00155D58(STATE->entries, STATE->group); \
    STATE->last = STATE->current; \
}

static __inline__ s16 raise_opacity(s16 current)
{
    if (current + 64 < 256) return current + 64;
    return 255;
}

static __inline__ s16 lower_opacity(s16 current)
{
    if (current - 64 >= 0) return current - 64;
    return 0;
}

void func_0015550C(s32 slot)
{
    MenuEntry *entry = &STATE->entries[STATE->current];
    s16 value;
    MenuState *fade_state;
    switch (STATE->phase) {
    case 0:
        if (!STATE->step) {
            func_00155CC8();
            STATE->panel = func_00051f74(4, 0, func_00155DAC, 16, 94, 304, 178);
            STATE->panel->flags |= 3;
            STATE->step++;
            STATE->opacity += 64;
        } else if (STATE->step == 4) {
            STATE->phase = 1;
        } else {
            STATE->step++;
            fade_state = STATE;
            value = raise_opacity(fade_state->opacity);
            goto store_opacity;
        }
        return;
    case 1:
        if ((*D_800C4BDC & 0x1000) && !func_0005526c(0x300)) {
            u16 key;
            u8 low = entry->key;
            if ((low == 0x4C) | (low == 0x5A)) {
                if (func_0005c110(17)) entry->key = 0x105A;
                else entry->key = 0x104C;
            }
            key = entry->key;
            if (D_801F3658 != -1 && (((g_map_unit_ptrs[D_801F3658]->flags >> 6) & 1) & (key == 0x1040))) key++;
            func_00054e24(key | 0x30000, 0x200, 152, 32, 168, 48, 24, 20, 296, 60);
            func_0005526c(0x300)->content->field5F4 = 2;
            func_0015DF10(16);
            return;
        }
        if (func_0005526c(0x300)) return;
        break;
    case 2:
        if (!STATE->step) {
            STATE->step++;
            STATE->opacity -= 64;
        } else if (STATE->step == 4) {
            STATE->phase = 3;
        } else {
            STATE->step++;
            fade_state = STATE;
            value = lower_opacity(fade_state->opacity);
        store_opacity:
            fade_state->opacity = value;
        }
        return;
    case 3:
        if (STATE->returning) D_80214EB9 = STATE->current;
        else {
            D_80214EB9 = STATE->current;
            D_80214EB8 = STATE->position;
        }
        func_000521fc(STATE->panel);
        func_00155CF0();
        D_800E7A32[0] |= 2;
        return;
    case 4:
        STATE->transition -= 64;
        if (STATE->transition < 0) {
            STATE->transition = 255;
            if (!STATE->reverse) {
                STATE->previous = STATE->group;
                STATE->group = entry->next;
                STATE->saved[STATE->previous] = STATE->position;
                if (entry->next == 4) {
                    STATE->parent = g_legion_records[func_0012E968(g_map_unit_ptrs[D_801F3658])].formation - 1;
                    STATE->position = STATE->parent;
                    STATE->returning = 0;
                    STATE->parent |= 0x80;
                } else {
                    STATE->position = STATE->saved[STATE->group];
                }
            } else {
                MenuEntry *cursor;
                s32 matching = -1;
                STATE->previous = STATE->group;
                STATE->group = entry->previous;
                STATE->saved[STATE->previous] = STATE->position;
                {
                    MenuEntry *start = STATE->entries;
                    MenuEntry *current = (MenuEntry *)(STATE->current * sizeof(MenuEntry) + (u32)start);
                    s32 desired_group = current->previous;
                    s32 desired_next = current->group;
                    cursor = start;
                scan_entries:
                    matching += cursor->group == desired_group;
                    if (desired_next == cursor->next) goto found_entry;
                    cursor++;
                    goto scan_entries;
                found_entry:
                    ;
                }
                STATE->position = matching;
                STATE->returning = 1;
            }
            REFRESH();
            STATE->phase = 1;
            STATE->step = 0;
        }
        return;
    }
    func_0005c184(entry->flag);
    if (*D_800C4BDC & 0x8000) {
        STATE->step = 0;
        func_0015DF10(6);
        if (entry->next != -1) {
            if (func_0005c140(entry->flag)) {
                STATE->reverse = 0;
                STATE->phase = 4;
            } else {
                func_0005c190();
                func_0015DF10(9);
            }
        } else if (func_0005c140(entry->flag)) {
            STATE->current &= 127;
            STATE->phase = 2;
            return;
        } else {
            func_0005c190();
            func_0015DF10(9);
        }
    } else if (*D_800C4BDC & 0x4000) {
        STATE->step = 0;
        func_0015DF10(1);
        if (entry->previous != -1) {
            if (STATE->parent & 0x80) {
                STATE->parent &= 127;
                D_80214EB8 = STATE->parent;
            }
            STATE->reverse = 255;
            STATE->phase = 4;
        } else {
            STATE->current = 255;
            STATE->phase = 2;
            return;
        }
    } else {
        if (*D_800C4C4C & 0x100) {
            if (STATE->position >= STATE->count - 1) STATE->position = 0;
            else STATE->position++;
            func_0015DF10(2);
        } else if (*D_800C4C4C & 0x200) {
            STATE->position = STATE->position == 0 ? STATE->count - 1 : STATE->position - 1;
            func_0015DF10(2);
        }
        if (STATE->returning) D_80214EB9 = STATE->current | 128;
        else {
            D_80214EB9 = STATE->current | 128;
            D_80214EB8 = STATE->position | 128;
        }
    }
    REFRESH();
}
