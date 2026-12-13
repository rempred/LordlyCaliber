/* Modified-game Army class selection, based on func_000C91A0's observed
 * four-row navigation and button precedence. The export supplies the layout.
 */
#include "class_menu_config.h"
void lc_menu_sound(int);
void lc_menu_update(void);
void lc_menu_equipment(void);
extern volatile u16 lc_input_buttons;
extern volatile u16 lc_repeat_buttons;
#define OWNER CLASS_WORK
#if LC_DISABLED_FLAG == 128
#define CLASS_MASK 127
#else
#define CLASS_MASK 255
#endif

int army_org_handle_class_grid_input(void)
{
    ClassWorkspace *data = OWNER;
    u32 original = data->menu.cursor;
    u32 selected = original;
    u16 buttons = lc_input_buttons;
    u16 repeat;
    u32 count;
    int result = 0;
    if (buttons & 0x1000)
        result = 3;
    else if (buttons & 0x8000)
        result = 1;
    else if (buttons & 0x4000) {
        lc_menu_sound(1);
        result = 2;
    } else {
        repeat = lc_repeat_buttons;
        if (repeat & 0x800) {
            if (selected & 3)
                --selected;
        } else if (repeat & 0x400) {
            if ((selected & 3) != 3)
                ++selected;
        } else if (repeat & 0x200) {
            if (selected >= 4)
                selected -= 4;
        } else if (repeat & 0x100) {
            count = data->menu.count;
            if (count && (selected >> 2) < ((count - 1) >> 2))
                selected += 4;
        }
        data->menu.cursor = selected;
    }
    data = OWNER;
    selected = data->menu.cursor;
    if (original == selected)
        return result;
    count = data->menu.count;
    if (!count) {
        data->menu.cursor = 0;
        return result;
    }
    if (selected >= count) {
        selected = count - 1;
        data->menu.cursor = selected;
    }
    data->menu.selected = data->choices.values[selected] & CLASS_MASK;
    lc_menu_update();
    data = OWNER;
    if (data->menu.mode & 0x200)
        lc_menu_equipment();
    return result;
}
