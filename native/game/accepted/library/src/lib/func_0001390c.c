#include "common/mus_bank.h"

extern const double D_800AE4A8;
void func_00013e3c(void *table, void *base, s32 count);
void osWritebackDCacheAll(void);

static inline void relocate_wave(int index, MusWave *wave, u32 bank_base, MusBank *bank, u32 wave_base)
{
    if (wave->flags == 0) {
        u32 old_address = wave->base_u;

        if ((old_address & 0xFF000000u) != 0xFF000000u) {
            old_address += wave_base;
            wave->base_u = old_address;
        }
        bank->waves[index]->flags = 1;
        {
            MusWave *record = bank->waves[index];
            if (record->loop) {
                record->loop += bank_base;
            }
        }
        {
            MusWave *record = bank->waves[index];
            if (record->type == 0) {
                record->book += bank_base;
            }
        }
    }
}

void func_0001390c(MusBank *bank, u8 *waves)
{
    /* Space reserved below the saved registers in the 48-byte frame. */
    u8 frame_space[8];
    s32 index;
    MusBank *header;
    u32 bank_base;
    u8 *wave_base;

    (void)frame_space;
    bank_base = (u32)bank;
    wave_base = waves;
    header = bank;
    {
        u32 mask = 0x80000000U;
        s32 flags = header->flags;

        if (flags >= 0) {
            header->flags = mask | flags;
            func_00013e3c(&header->basenote, header, 3);
            func_00013e3c(header->waves, header, header->count);

            for (index = 0; index < header->count; index++) {
                float *detune = (float *)(header->detune + index * sizeof(float));
                u32 fraction = *(u8 *)detune;
                s32 signed_fraction;
                float signed_value;

                if (fraction & 0x80) {
                    signed_fraction = (s32)(fraction & 0xff) - 256;
                } else {
                    signed_fraction = fraction & 0xff;
                }
                signed_value = (float)signed_fraction;
                *detune = signed_value / D_800AE4A8;
                {
                    u8 key = header->basenote[index] - 48;
                    if (key & 0x80) {
                        signed_value = (key & 0xff) - 256;
                    } else {
                        signed_value = key & 0xff;
                    }
                    *detune += signed_value;
                }

                relocate_wave(index, header->waves[index], bank_base, header, (u32)wave_base);
            }
            osWritebackDCacheAll();
        }
    }
}
