/*
 * Build summaries for save slots 0 and 1 and load the panel graphics.
 * Initialize the prompt state and restore the cursor from D_80187031.
 */
typedef unsigned char u8;
typedef signed int s32;
typedef unsigned int u32;
void *resource_load_decompressed(u32 handle);
extern void *D_801D7D40;
extern void *D_801D7D44;
extern void *D_801D7D48;
extern s32 D_801D7D4C;
extern s32 D_801D7D50;
extern s32 D_801D7D54;
extern s32 D_801D7D58;
extern u8 D_80187031;
void *boot_resource_probe_dispatch_result_build(s32 k);
void boot_resource_probe_dispatch_apply(s32 k);
void story_event_reset_context(void);
void func_0024AE88(void) {
    D_801D7D40 = boot_resource_probe_dispatch_result_build(0);
    D_801D7D44 = boot_resource_probe_dispatch_result_build(1);
    D_801D7D48 = resource_load_decompressed(0x1DD2486);
    boot_resource_probe_dispatch_apply(0xE);
    D_801D7D50 = 0;
    D_801D7D54 = 0;
    D_801D7D58 = 0;
    D_801D7D4C = D_80187031;
    story_event_reset_context();
}
