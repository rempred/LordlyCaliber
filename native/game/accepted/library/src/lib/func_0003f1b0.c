#include "common/mus_bank.h"

extern u8 D_002B8BA0[], D_002BF250[], D_00423FF0[], D_00429CD0[];
extern u8 D_004E3140[], D_004F0FB0[];
extern u8 wave_bank_002BF250[], wave_bank_00429CD0[];
extern MusBank D_80164770, D_80104710;
extern MusFxBank D_8010A760;

void func_0001a380(u32 rom_address, u8 *destination, u32 bytes);
void func_000121b4(MusBank *bank, u8 *wave_bank);
void func_0001242c(void *state, int value);

void func_0003f1b0(void)
{
    func_0001a380((u32)D_002B8BA0, (u8 *)&D_80164770, (u32)D_002BF250 - (u32)D_002B8BA0);
    func_0001a380((u32)D_00423FF0, (u8 *)&D_80104710, (u32)D_00429CD0 - (u32)D_00423FF0);
    func_0001a380((u32)D_004E3140, (u8 *)&D_8010A760, (u32)D_004F0FB0 - (u32)D_004E3140);
    func_000121b4(&D_80164770, wave_bank_002BF250);
    func_000121b4(&D_80104710, wave_bank_00429CD0);
    func_0001237c(&D_8010A760);
    func_0001242c(&D_8010A760, (s32)&D_80104710);
}
