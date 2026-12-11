typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
typedef unsigned int u32;

typedef u32 (*EquipmentFunction)(s32, s32);

extern int func_0016B6FC(int);
extern EquipmentFunction g_army_org_default_equipment_getters[];

void func_000bc684(void)
{
    EquipmentFunction *functions;
    u8 classIndex;
    int index;
    int value;

    index = 0;
    functions = g_army_org_default_equipment_getters;
    classIndex = (*(u8 **)0x80196AF8)[0x5E9];
    do {
        value = (*functions)(classIndex, classIndex) & 0xFFFF;
        if (value != 0) {
            value = func_0016B6FC(value);
        } else {
            value = 0xFFFF;
        }
        functions++;
        *(u16 *)(*(u8 **)0x80196AF8 + 0x1BEE + (index * 2)) = value;
        index++;
    } while (index < 4);
}
