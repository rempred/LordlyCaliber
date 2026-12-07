#include "game/loader_2447a0_entries.h"
#include "game/character_record.h"

typedef struct {
    u8 kind, option;
    u16 index;
} Loader244Request;

extern Loader244Request D_8018F320;
extern u8 D_801971F0[][25];
extern u16 D_800C4C26, D_8018F1A2;
extern void memcpy_aligned(void *destination, const void *source, s32 size);
extern s32 func_00249A14(s32 index, s32 option, u8 apply);
extern u16 func_00249D98(u16 classId);
extern void func_00041674(void);
extern void memset_00023780(void *destination, s32 size);
extern void func_00048294(void);
extern s32 func_00048024(void);
extern void func_000466f4(void);

static inline s32 count_squads(void)
{
    s32 index, count;
    count = 0;
    for (index = 0; index < 30; index++) {
        count += (D_801971F0[index][1] & 0x81) == 1;
    }
    return count;
}

static inline s32 count_characters(void)
{
    s32 index, count;
    index = 1;
    count = 0;
    for (; index < 100; index++) {
        count += D_80193BC0[index].record.primary_class_id != 0;
    }
    return count;
}

void func_0024A1E0(void)
{
    CharacterRecord56 saved;
    s32 count;
    if (D_8018F320.kind == 1) {
        if (D_8018F320.index == 400) {
            memcpy_aligned(&saved, &D_80193BC0[1], sizeof(saved));
            D_80193BC0[1].record.primary_class_id = 0;
        }
        func_00249A14(D_8018F320.index, D_8018F320.option, 1);
        if (D_8018F320.index == 400) {
            memcpy_aligned(D_80193BC0[1].record.name, saved.record.name, sizeof(saved.record.name));
            D_80193BC0[1].record.element = saved.record.element;
        }
    } else if (D_8018F320.kind == 4) {
        func_00249D98(D_8018F320.index);
    } else {
        func_00249A14(D_8018F320.index, D_8018F320.option, 0);
    }
    func_00041674();
    memset_00023780(&D_8018F320, sizeof(D_8018F320));
    count = count_squads();
    if (count >= 30) {
        D_800C4C26 = 0x8006;
        return;
    }
    count = count_characters();
    if (count >= 95) {
        D_800C4C26 = 0x8006;
    } else {
        func_00048294();
        func_00048024();
        func_000466f4();
        D_800C4C26 = D_8018F1A2;
    }
}
