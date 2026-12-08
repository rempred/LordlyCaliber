#include "common/types.h"
#include "game/effect_adapters_e08.h"
#include "game/effect_presentation_p04.h"
#include "game/effect_runtime_e03.h"

typedef struct ListState {
    u8 *volatile source;
    u8 *list;
    s16 selector;
    s16 index;
} ListState;

extern u8 *D_80220F68;
extern u8 *volatile p01_list_input_80220F6C;
extern s16 p01_selector_80220F70;
typedef struct InputRecord { u8 bytes[16]; } InputRecord;
extern InputRecord g_battle_action_table[];

u8 func_002014C4(u32 value);
void func_0020BDCC(s16 value, s32 argument);

#define LIST_STATE(p) ((ListState *)(p))

int func_0025DFE0(u32 message, void *payload)
{
    switch ((u16)message) {
    case 0x101:
        func_00262B68();
        break;
    case 0x100:
        LIST_STATE(payload)->source = D_80220F68;
        /* Preserve the read after the preceding state pointer store. */
        LIST_STATE(payload)->list = p01_list_input_80220F6C;
        LIST_STATE(payload)->selector = p01_selector_80220F70;
        LIST_STATE(payload)->index = 0;
        if ((s16)func_0024BCA0(LIST_STATE(payload)->list[0])) {
            LIST_STATE(payload)->index++;
        }
        func_00262830(0x1000);
        break;
    case 0x1000: {
        u8 index = func_002014C4((u8)LIST_STATE(payload)->selector);
        func_00262C64(15, g_battle_action_table[index].bytes[2] == 5 ? 0x1002 : 0x1001);
        break;
    }
    case 0x1001: {
        s16 next;
        s16 index;

        switch (LIST_STATE(payload)->selector) {
        case 0x61:
        case 0x66:
            next = 0x1003;
            break;
        case 0x79: {
            u8 value = LIST_STATE(payload)->list[LIST_STATE(payload)->index];
            if (value == 0xFF) {
                func_0020BDCC(value, -1);
            }
        }
        /* Fall through to the terminal message. */
        default:
            next = 0x1005;
            break;
        }
        for (index = LIST_STATE(payload)->index; LIST_STATE(payload)->list[index] != 0xFF; index++) {
            func_0020BDCC(LIST_STATE(payload)->list[index], 0);
        }
        func_00262C64(5, next);
        break;
    }
    case 0x1002: {
        u8 value = LIST_STATE(payload)->list[LIST_STATE(payload)->index];
        s16 next = 0x1002;
        if (value != 0xFF) {
            func_0020BDCC(value, 0);
        }
        if (LIST_STATE(payload)->list[++LIST_STATE(payload)->index] == 0xFF) {
            next = LIST_STATE(payload)->selector == 0x6B ? 0x1003 : 0x1005;
        }
        func_00262C64(5, next);
        break;
    }
    case 0x1003:
        func_0020BDCC(LIST_STATE(payload)->source[0], 0);
        func_00262C64(5, 0x1005);
        break;
    case 0x1005:
        func_002628E4(0x101);
        break;
    }
    return 0;
}
