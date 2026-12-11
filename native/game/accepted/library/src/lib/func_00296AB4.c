#include "game/cutscene_panels.h"

extern void *resource_alloc(u32 size);
extern void bzero(void *dst, s32 size);
#include "game/boot_memory_copy.h"
extern s16 func_002950A0(PanelContent *content, s32 section, PanelSlot *slot);

PanelContent *func_00296AB4(Panel *panel, s32 key, PanelSlot *slot) {
    PanelContent *content;
    s32 row;
    u32 kind;

    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    /* KMC barrier: keep the key setup ordered before the byte initializers. */
    do {
        content = panel->content;
        content->key = key;
        kind = (u8)key;
        content->field5F0 = 6;
    } while (0);
    content->field5F3 = 20;
    content->field5F6 = 17;
    content->field5FE = 2;
    content->field5FD = kind;
    switch (kind) {
    case 6:
        slot->field08 = resource_alloc(0x500);
        slot->field04 = resource_alloc(0x1F40);
        content->field5F4 = 5;
        func_002950A0(content, 0, slot);
        break;
    case 11: {
        u8 *text;
        s16 visible;
        content->field5F4 = 7;
        text = *(u8 **)slot->field04;
        visible = content->field5F4;
        bzero(content->text, sizeof(content->text));
        memcpy_aligned(content->text, text, sizeof(content->text));
        for (row = 0; row < visible; row++) {
            u8 **lines = slot->field04;
            content->rows[row] = content->text + (lines[row] - lines[0]);
        }
        break;
    }
    case 16:
        content->field5F4 = 8;
        func_002956F8(content, 0, slot);
        content->field5FC = 1;
        break;
    }
    panel->field25 = 5;
    content->field5F5 = 5;
    content->field5F2 = 0x30;
    return content;
}
