#include "game/boot_display_frame_buffers.h"
#include "game/boot_mode_message_fields.h"
#include "game/cutscene_panels.h"
#include "game/sound_channel.h"

typedef struct { u8 bytes[16]; s16 tail; } BootSettings;
typedef struct { u8 unk00[12]; void *fb; } FrameMsg;

extern u8 __ob64_r0790_rom_start[], __ob64_r0790_vram_start[];
extern u8 __ob64_r0810_s0_rom_end[], __ob64_r0810_s0_vram_end[];
extern u8 __ob64_r0810_s1_rom_start[], __ob64_r0810_s1_vram_start[];
extern u8 __ob64_r1288_rom_end[], __ob64_r1288_vram_end[];
extern u8 D_800EB0B0[], D_800EB8F0[];
extern const s16 D_80186310[][2][4];
extern u8 D_80190F10[], D_80197B70[], D_80197168[], D_80243DB0[];
extern SoundChannel g_bgm_sound_channel;
extern BootFrameBuffers D_800A81C0[];
extern BootSettings D_800ABD80, D_800E9C08;
typedef struct {
    u16 button;
    s8 stick_x;
    s8 stick_y;
    u8 errno;
} OSContPad;
extern OSContPad D_800AEE78[4];
extern u8 *D_800C47F0[];
extern void *D_800A8204[3];
extern u8 D_800A81F0, D_800AEF98, D_800AEF99, D_800AEF9A, D_800AEFA0;
extern u8 D_800C4800, D_800C4808, D_800C4CE4, D_800E7A0C, D_800E810C, D_800E82C4;
extern s32 D_800A81F4;
extern u32 D_800AEFA4, D_800C4BCC;
extern u16 D_800E79B0, D_800E8214;
extern u8 g_resource_state_byte_0[], g_resource_state_byte_3;
extern void *g_resource_state_pointer;
extern u32 g_resource_state_word;

int func_0001c830(u32 frequency);
void func_0001a5b0(void);
void bzero(void *, int);
u8 func_0001a060(void);
u8 func_0001a660(void);
void func_0001aa60(void (*callback)(u32));
void func_00002C4C(u32 message);
void func_0001a440(void);
void os_inval_icache(void *start, s32 bytes);
void os_inval_dcache(void *start, s32 bytes);
void func_0002de50(u32 rom_address, u8 *destination, u32 bytes);
void func_0003f27c(void);
void func_0003f1b0(void);
void func_000118c4(s32 channel, s32 volume);
void func_0003fca4(void);
void boot_bitstream_cursor_helpers(void);
void func_00019eb0(void **buffers, u32 count);
void func_00019dd0(void *callback);
void boot_mode_message_accumulator_update(FrameMsg *msg);
void boot_flag_table_reset(void);
void resource_arena_init(void *start, u32 size);
void func_0002DEEC(void);
void func_00009780(void);
void func_00002B10(void);
void boot_table_mask_reconcile(void);
void func_0004ef60(void);
void func_0003fe70(void);
void func_00049510(void);
void set_dl_cursor(int value);
void func_00051cc0(void);
void func_0005ac70(void);
void calendar_init_default_state(void);
u8 *boot_resource_probe_init(void);
void boot_resource_probe_dispatch_apply(s32 id);
void boot_state_global_reset(void);
u8 boot_status_flag_clear(void);
void func_00019fc0(void);
void boot_mode_message_select(s32 mode);
void func_00042c50(s8 value);
u8 boot_status_flag_set(void);
void boot_state_dispatch_loop_init(void);
void func_00019e30(u32 retraces);
s32 func_00004358(void);
void func_00011d08(u32 flags, s32 speed);
s32 func_00011dd4(u32 flags);

/*
 * KMC otherwise keeps the segment starts in saved registers across calls.
 * This empty loop separates the address calculations and emits no code.
 */
static inline void boot_address_barrier(void)
{
    int repeat = 0;

    while (repeat) {
    }
}

void early_boot_resource_loader(void *argument)
{
    u8 *text;
    void *data;
    u8 *rom_start;
    u8 *resource_bytes;
    u8 *bss_start, *bss_end;
    s32 index;

    func_0001c830(0x7D00);
    func_0001a5b0();
    bzero(__ob64_r0790_vram_start, 0x80400000U - (u32)__ob64_r0790_vram_start);
    func_0001a060();
    D_800E82C4 = func_0001a660();
    for (index = 3; index >= 0; --index) {
        D_800C47F0[index] = (u8 *)&D_800AEE78[index];
    }
    D_800AEF9A = 0;
    func_0001aa60(func_00002C4C);
    func_0001a440();
    os_inval_icache(__ob64_r0790_vram_start, (u32)D_800EB0B0 - (u32)__ob64_r0790_vram_start);
    os_inval_dcache(&g_bgm_sound_channel, (u32)D_800EB8F0 - (u32)&g_bgm_sound_channel);
    boot_address_barrier();
    func_0002de50((u32)__ob64_r0790_rom_start, __ob64_r0790_vram_start, (u32)__ob64_r0810_s0_rom_end - (u32)__ob64_r0790_rom_start);
    if (__ob64_r0810_s0_vram_end != __ob64_r0810_s1_vram_start) {
        bzero(__ob64_r0810_s0_vram_end, (u32)__ob64_r0810_s1_vram_start - (u32)__ob64_r0810_s0_vram_end);
    }
    func_0003f27c();
    boot_address_barrier();
    func_0003f1b0();
    func_000118c4(1, 0x67FF);
    func_000118c4(2, 0x7FFF);
    D_800AEF98 = 0;
    text = __ob64_r0810_s1_vram_start;
    data = (void *)D_80186310;
    rom_start = __ob64_r0810_s1_rom_start;
    bss_start = D_80190F10;
    for (;;) {
        bss_end = D_80197B70;
        func_0003fca4();
        resource_bytes = g_resource_state_byte_0;
        boot_bitstream_cursor_helpers();
        os_inval_icache(text, (u32)D_80186310 - (u32)text);
        os_inval_dcache(data, (u32)__ob64_r1288_vram_end - (u32)data);
        func_0002de50((u32)rom_start, __ob64_r0810_s1_vram_start, (u32)__ob64_r1288_rom_end - (u32)rom_start);
        if (bss_start != bss_end) {
            bzero(bss_start, (u32)D_80197B70 - (u32)bss_start);
        }
        bzero(bss_start, (u32)D_80197B70 - (u32)bss_start);
        func_00019eb0(D_800A8204, 3);
        func_00019dd0((void *)boot_mode_message_accumulator_update);
        bzero(D_800A81C0, 0x30U);
        D_800A81F0 = 0;
        g_resource_state_byte_0[0] = 0;
        g_resource_state_byte_0[1] = 0;
        g_resource_state_byte_0[2] = 0;
        g_resource_state_byte_3 = 0;
        D_800E7A0C = 1;
        D_800C4808 = 0;
        D_800E810C = 0;
        D_800C4CE4 = 1;
        D_800AEFA0 = 0;
        D_800A81F4 = 0;
        D_800AEFA4 = D_800C4BCC;
        if (D_800AEF98 != 3) {
            D_800E9C08 = D_800ABD80;
        }
        D_800AEF98 = 0;
        D_800AEF99 = 0;
        boot_flag_table_reset();
        resource_arena_init(D_80243DB0, 0x80400000U - (u32)D_80243DB0);
        func_0002DEEC();
        func_00009780();
        func_00002B10();
        boot_table_mask_reconcile();
        if (D_800E79B0 & 0x1000) {
            D_800E8214 = 24;
        } else {
            D_800E8214 = 9;
        }
        func_0004ef60();
        func_0003fe70();
        func_00049510();
        func_00003564(0, 8, 2, 0x40, 0x40, 0x100, 0x1000);
        g_resource_state_pointer = 0;
        g_resource_state_word = 0;
        g_resource_state_byte_3 = 0;
        resource_bytes[2] = 0;
        resource_bytes[1] = 0;
        resource_bytes[0] = 0;
        set_dl_cursor((int)&g_display_list_cursor);
        g_panel_list = 0;
        func_00051cc0();
        func_0005ac70();
        calendar_init_default_state();
        bzero(D_80197168, 0x10U);
        boot_resource_probe_init();
        boot_resource_probe_dispatch_apply(0xE);
        boot_state_global_reset();
        if (D_800C4800 != 0) {
            for (;;) {}
        }
        boot_status_flag_clear();
        func_00019fc0();
        boot_mode_message_select(2);
        func_00042c50(0);
        func_00019fc0();
        boot_status_flag_set();
        boot_state_dispatch_loop_init();
        boot_status_flag_clear();
        func_00019fc0();
        func_00019e30(5);
        boot_mode_message_select(2);
        func_00042c50(0);
        func_00019fc0();
        do {
            func_00019e30(1);
        } while (func_00004358() != 0);
        boot_bitstream_cursor_helpers();
        func_00011d08(3, 8);
        while (func_00011dd4(3) != 0) {
            func_00019e30(1);
        }
    }
}

