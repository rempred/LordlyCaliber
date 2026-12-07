#include "game/ovl14_names.h"
extern u8 D_801976DC;
extern u8 D_801971F2[][0x19];
extern s8 D_8022AC40[];

s8 *func_00283C8C(void)
{
    int memberIndex = D_801971F2[D_801976DC][0];
    u8 classId = D_80193BC0[memberIndex][0x11];
    int index;

    if (classId == 0) {
        return 0;
    }
    memset_00023780(D_8022AC40, 0x40);
    strcpy_0002c950(D_8022AC40, D_80193BC0[memberIndex]);
    for (index = 0; D_8022A921[index][0] != 0xFF; index++) {
        if (D_8022A921[index][0] == classId) {
            strcat_0002ca20(D_8022AC40, D_8022A8C8[index]);
            break;
        }
    }
    return D_8022AC40;
}
