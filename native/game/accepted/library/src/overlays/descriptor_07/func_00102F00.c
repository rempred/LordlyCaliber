typedef signed int s32;
void *func_000016C4(void *ptr);
extern void *D_801F0B90;
extern void *D_801F36C0;
extern void *D_801F3614;
void stage_map_free_framebuffer_copy(void);
void func_00113C60(void);
void D_80079618(unsigned int, ...);
void D_8020E9E0(void);
void D_8017BED4(void);
void stage_map_free_squad_display(void);
void stage_map_release_timed_indicator(void);
void func_00132CBC(void);
void func_00102F00(void) {
    stage_map_free_framebuffer_copy();
    func_00113C60();
    func_000016C4(D_801F0B90);
    func_000016C4(D_801F36C0);
    func_000016C4(D_801F3614);
    D_80079618(0x218E9B4, -0x11);
    D_80079618(0x2093576, -0x11);
    D_80079618(0x21AF9F8, -0x11);
    D_8020E9E0();
    D_8017BED4();
    stage_map_free_squad_display();
    stage_map_release_timed_indicator();
    func_00132CBC();
}
