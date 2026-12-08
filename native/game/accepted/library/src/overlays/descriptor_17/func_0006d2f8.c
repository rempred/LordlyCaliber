#include "common/types.h"
#include "game/sound_channel.h"

extern SoundChannel g_bgm_sound_channel;
extern s32 D_8019C928, D_80186FF0;
extern u8 D_80197AFC, D_801951A0, D_80196A9A, D_80196AEC;
extern u16 D_800C4C26;

void D_800EA6C8(SoundChannel *channel);
void func_000428fc(void);
void func_00048268(void);
void func_00048294(void);
s32 D_8017223C(s32 request);
void func_000466f4(void);
void func_00049574(u8 mode);

void func_0006d2f8(void)
{
    switch (D_8019C928) {
    case 0:
        D_800EA6C8(&g_bgm_sound_channel);
        D_8019C928++;
        break;
    case 1:
        D_80197AFC = 9;
        D_801951A0 = 9;
        D_80196A9A = 50;
        D_80196AEC &= 0xF7;
        func_000428fc();
        D_80186FF0 = 0;
        func_00048268();
        func_00048294();
        D_8017223C(1);
        func_000466f4();
        func_00049574(1);
        D_800C4C26 = 2;
        D_8019C928++;
        break;
    }
}
