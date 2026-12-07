#include "game/cutscene_panels.h"
void *resource_alloc(u32 size);
void bzero(void *address, s32 size);

PanelContent *func_002A5120(Panel *panel, s32 key, PanelSlot *parameters)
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
