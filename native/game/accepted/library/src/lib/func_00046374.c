#include "game/army_records.h"

void func_00046374(s32 squad, s32 i, u8 value) {
    g_squad_records[squad].members[i] = value;
}
