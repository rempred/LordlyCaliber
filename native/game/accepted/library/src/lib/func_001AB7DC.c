#include "game/scenario_1a9290.h"
#include "common/bcopy.h"
#include "game/cutscene_panels.h"

extern u8 D_8021DF60[];
extern void *resource_alloc(unsigned int size);
extern void memset_00023780(void *buffer, s32 size);
extern void func_000564b4(u8 *buffer, s32 mode, s32 item);

void func_001AB7DC(Panel *window, s32 item)
{
    u8 buffer[0x500];
    PanelContent *data;
    u8 *cursor;
    s32 count;
    s32 consumed;
    s32 item_half = item & 0xFFFF;

    window->content = resource_alloc(0x604);
    memset_00023780(buffer, 0x500);
    if (item_half != 0) {
        func_000564b4(buffer, 3, item_half);
    } else {
        bcopy(D_8021DF60, buffer, 0x500);
    }
    data = window->content;
    data->key = item;
    bcopy(buffer, data, 0x500);
    cursor = data->text;
    count = 1;
    consumed = 0;
    data->rows[0] = cursor;
    data->field5F7 = 0;
    do {
        u16 first = cursor[0];
        u8 second = cursor[1];
        if ((first < 0x81U) ||
            (((first >= 0xA0U) && (first < 0xE0U)) | (first >= 0xFDU))) {
            if ((first == 0x40) & (second == 0x6E)) {
                cursor[0] = 0;
                cursor += 2;
                data->rows[count] = cursor;
                count++;
                consumed += 2;
                if (count >= 48) {
                    consumed = 0x500;
                }
            } else {
                cursor++;
                consumed++;
            }
        } else if ((first == 0x81) & (second == 0x97)) {
            cursor[0] = 0;
            cursor += 2;
            data->rows[count] = cursor;
            count++;
            consumed += 2;
            if (count >= 48) {
                consumed = 0x500;
            }
        } else {
            cursor += 2;
            consumed += 2;
        }
    } while (consumed < 0x500);
    data->field5F0 = 0xFF;
    data->field5F4 = 2;
    data->field5F5 = count;
    data->field5F1 = 0;
    data->field5F2 = 0;
    data->field5F6 = 0xF;
}
