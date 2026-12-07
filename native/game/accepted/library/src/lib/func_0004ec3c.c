typedef unsigned short u16;
typedef unsigned int u32;
extern void boot_resource_global_handle_release(void);
extern void func_0004f1bc(void);
extern void func_00051e10(void);
extern void *resource_alloc(u32 bytes);
extern void func_0004ef60(void);
extern void boot_resource_global_handle_slot_record_prepare(void);
extern void func_00051cc0(void);
extern u16 *D_8018FC08[2];
extern void *D_8018FC00[2];
extern u16 *volatile D_8018FC04;
extern u16 *D_8018FC0C;

void func_0004ec3c(void)
{
    u16 *first, *second;
    u32 offset;
    boot_resource_global_handle_release();
    func_0004f1bc();
    func_00051e10();
    D_8018FC08[0] = resource_alloc(0x96040);
    second = resource_alloc(0x96040);
    D_8018FC0C = second;
    first = D_8018FC08[0];
    /* Both the allocation and its aligned address are written to each active slot. */
    D_8018FC04 = second;
    *(void *volatile *)&D_8018FC00[0] = first;
    offset = (u32)first & 63;
    *(void *volatile *)&D_8018FC00[0] = first + ((64 - offset) / 2);
    offset = (u32)second & 63;
    D_8018FC04 = second + ((64 - offset) / 2);
    func_0004ef60();
    boot_resource_global_handle_slot_record_prepare();
    func_00051cc0();
}
