#include "game/loader_scene.h"
#include "game/panel_constructor.h"
extern u16 D_8019715E;
extern u8 *g_cutscene_dispatch_state;
void *resource_alloc(u32 size);
void bzero(void *memory, s32 size);
void *resource_load_decompressed(u32 key);
void func_00052484(Panel *, s32);
void func_00054b84(Panel *, s32);

static __inline__ PanelContent *install_choices(Panel *panel, s32 key, PanelSlot *parameters)
{
    u16 index;
    u16 count;
    u16 *choices = (u16 *)parameters->field04;
    PanelContent *content;
    index = 0;
    count = 0;
    for (; index < 14; index++) {
        if (choices[index] == 0xFFFF) break;
        count++;
    }
    panel->content = resource_alloc(sizeof(*content));
    bzero(panel->content, sizeof(*content));
    content = panel->content;
    content->field5F3 = 0x17;
    content->field5FE = 2;
    content->key = key;
    content->field5F0 = 0;
    content->field5F6 = count;
    panel->field25 = 1;
    content->field5F4 = count < 4 ? count : 4;
    content->field5F5 = count;
    return content;
}

static __inline__ void install_resources(u8 alternate)
{
    void **resources;
    *(void ***)((u8 *)g_cutscene_scene_manager + 0x14) = resource_alloc(3 * sizeof(void *));
    resources = *(void ***)((u8 *)g_cutscene_scene_manager + 0x14);
    if (!alternate)
        resources[0] = resource_load_decompressed(0x01DEE82C);
    else
        resources[0] = resource_load_decompressed(0x01DF7BF8);
    resources[2] = resource_load_decompressed(0x01DC873E);
    resources[1] = resource_load_decompressed(0x01DCB92C);
}

void func_002A6150(s32 slot_index, s32 preset)
{
    PanelContent *content;
    PanelSlot *slot;
    Panel *panel = 0;
    if (preset == 3) {
        slot = g_cutscene_scene_manager->panel_slots[slot_index];
        if (slot) {
            Panel *node;
            u8 found = 0;
            Panel *wanted = slot->panel;
            for (node = g_panel_list->link04; node; node = node->link04) {
                if (node == wanted) { found = 1; break; }
            }
            if (found) panel_destroy(slot->panel);
        }
    }
    cutscene_panel_free_slot(slot_index);
    {
        PanelSlot *allocated = resource_alloc(sizeof(*slot));
        g_cutscene_scene_manager->panel_slots[slot_index] = allocated;
        slot = allocated;
    }
    bzero(slot, sizeof(*slot));
    switch (preset) {
    case 0: case 1: case 2:
        panel = func_00051eb0(0x100, 0, func_00052484, 100, 100, 110, 110, 70, 80, 250, 120);
        func_002A47C0(panel, (preset + 0x100) | 0x10000);
        break;
    case 3:
        panel = func_00051eb0(0x1000, 0, func_00054b84, 100, 100, 110, 110, 70, 80, 250, 120);
        func_002A47C0(panel, (preset + 0x1000) | 0x20000);
        panel->content->field5F1 = 0;
        panel->field23 = 0;
        panel->field22 = 0;
        panel->field24 = -2;
        break;
    case 25: case 26: case 27: case 28: case 29: case 30:
        panel = func_00051eb0(0x1000, 0, func_002A51F0, 110, 210, 210, 210, 110, 100, 210, 210);
        func_002A4F78(panel, preset + 0x20000);
        break;
    case 31:
        install_resources(0);
        panel = func_00051eb0(0x100, 0,func_002A5CFC, 70, 206, 250, 206, 70, 130, 250, 206);
        slot->field04 = resource_alloc(0x38);
        bzero(slot->field04, 0x38);
        func_002A4B44(slot->field04);
        install_choices(panel, 0x100, slot);
        break;
    case 32:
        panel = func_00051eb0(0x1000, 0,func_002A52B0, 100, 176, 220, 176, 100, 100, 220, 176);
        func_002A4F78(panel, preset + 0x20000);
        break;
    case 33: {
        s32 sub = 1;
        s32 height = 34;
        if (*(s16 *)(g_cutscene_dispatch_state+0x834) >= 281 || *(s16 *)(g_cutscene_dispatch_state+0x836) >= 191) {
            sub = 0; height = 51;
        }
        panel = func_00051eb0(0x100, 0,func_00052484, 160, 120, 160, 120, 39, 80, 281,height+84);
        content = func_002A47C0(panel, sub | 0x112);
        content->key = (content->key & 0xFF00) + 33;
        break;
    }
    case 34:
        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);
        slot->field04 = resource_alloc(0x38);
        bzero(slot->field04, 0x38);
        {
            u16 *choices = slot->field04;
            choices[0] = D_8019715E;
            if (choices[0] & 0x200) install_resources(1);
            else install_resources(0);
            choices[1] = 0xFFFF;
            choices[14] = 0;
        }
        install_choices(panel, 0x100,slot);
        break;
    case 35: case 36:
        panel = func_00051eb0(0x100, 0,func_002A5CFC, 100, 155, 220, 155, 100, 130, 220, 155);
        slot->field04 = resource_alloc(0x38);
        bzero(slot->field04, 0x38);
        {
            u16 *choices = slot->field04;
            choices[0] = D_8019715E;
            if (choices[0] & 0x200) install_resources(1);
            else install_resources(0);
            choices[1] = 0xFFFF;
            choices[14] = 0;
        }
        install_choices(panel, 0x100,slot);
        break;
    }
    slot->panel = panel;
    content = panel->content;
    if (content) slot->key = content->key;
}
