typedef unsigned char u8;
typedef signed int s32;
typedef struct {
    s32 unk00;
    s32 request;
    s32 command;
    s32 fade;
    u8 unk10[0x14];
    s32 handle;
    s32 unk28;
    s32 saved[3];
    s32 unk38;
    s32 param;
    u8 unk40[0xC];
    s32 pending;
} SoundChannel;
extern SoundChannel g_bgm_sound_channel[];
void func_00011d08(unsigned int flags, int speed);
void func_0003fca4(void) {
    g_bgm_sound_channel[0].saved[0] = 0;
    g_bgm_sound_channel[1].saved[0] = 0;
    g_bgm_sound_channel[2].saved[0] = 0;
    g_bgm_sound_channel[3].saved[0] = 0;
    g_bgm_sound_channel[4].saved[0] = 0;
    g_bgm_sound_channel[5].saved[0] = 0;
    g_bgm_sound_channel[6].saved[0] = 0;
    func_00011d08(3U, 0);
}
