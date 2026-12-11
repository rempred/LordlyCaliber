#include "game/cutscene_panels.h"
#include "game/ovl14_names.h"

extern void *resource_alloc(u32 bytes);
extern void bzero(void *dst, s32 bytes);
extern void *cutscene_find_character_by_class(s32 class_id);
extern s8 *D_8023E0F0[];
extern u8 rodata_0029a070[];

static inline u8 *subject_name(s16 subject) {
    u8 *name;

    if (subject == 0xDC) {
        subject = 0x6D;
    }
    if (subject == 0xDD) {
        subject = 0x63;
    }
    name = cutscene_find_character_by_class(subject);
    if (subject != 0x51) {
        goto named;
    }
    if (name != 0) {
        goto named;
    }
    name = cutscene_find_character_by_class(0x52);
    if (!name) {
        name = cutscene_find_character_by_class(0x53);
    }
named:
    if (subject == 0x4D) {
        name = rodata_0029a070;
    } else if (subject == 0x64) {
        name = rodata_0029a070 + 8;
    }
    return name;
}

PanelContent *func_00296DB0(Panel *panel, s32 key) {
    PanelSubject *subject = g_cutscene_panel_position_state->subjects[g_cutscene_panel_position_state->field23D];
    s32 display_key;
    PanelContent *content;
    u8 *third;

    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    /* KMC barrier: group the key initialization with the first layout byte. */
    do {
        content = panel->content;
        display_key = key & 0xFF;
        content->key = key;
        content->field5F3 = 26;
    } while (0);
    content->field5F6 = 16;
    content->field5FE = 2;
    content->field5F4 = 3;
    /* KMC retains the observed low-byte mask for this byte store. */
    *(volatile u8 *)&content->field5FD = display_key;
    content->field5F0 = 0;
    panel->field25 = 5;
    content->field5F5 = 5;
    content->field5F2 = 0x30;
    strcpy_0002c950((s8 *)content->text, D_8023E0F0[subject->pad00[2]]);
    strcpy_0002c950((s8 *)content->text + 0x24, D_8023E0F0[subject->pad00[3]]);
    {
        s8 *label = (s8 *)subject_name(subject->field2C);
        third = content->text + 0x48;
        strcpy_0002c950((s8 *)third, label);
    }
    content->rows[0] = content->text;
    content->rows[1] = content->text + 0x24;
    content->rows[2] = third;
    if (!content->rows[0][0] && !content->rows[0][1] &&
        !content->rows[1][0] && !content->rows[1][1]) {
        u8 *second = content->rows[1];
        content->rows[1] = third;
        content->rows[2] = second;
    }
    return content;
}
