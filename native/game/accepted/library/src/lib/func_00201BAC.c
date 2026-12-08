#include "common/bcopy.h"
#include "game/resource_arena.h"

extern u32 resource_read_header_size(u32 key);
extern void *resource_dma_read(void *data, u32 key);
extern void *resource_alloc(u32 size);
extern void *resource_free(void *resource);

extern u8 *D_801D06AC;
extern u8 *D_801D0690;
extern u8 *D_801D0698;
extern u8 *D_801D0680;
extern u8 *D_801D0684;
extern u8 *D_801D0688;
extern u8 *D_801D0738;
extern u8 *D_801D06F4;
extern u8 *D_801D0694;
extern u8 *D_801D068C;
extern u8 *D_801D069C;
extern u8 *D_801D06A0;
extern u8 *D_801D06A4;
extern u8 *D_801D06A8;
extern u8 *D_801D073C;
extern u8 *D_801D0830;

void func_00201BAC(void)
{
    u8 *source;
    u8 *base;
    u32 offset;
    u8 *table0;
    u8 *table1;
    u8 *table2;
    u8 *table3;
    u8 *table4;
    u8 *table5;
    u8 *table6;
    u8 *table7;
    u8 *table8;
    u8 *table9;
    u8 *table10;
    u8 *table11;
    u8 *table12;
    u8 *table13;
    u8 *table14;

    source = resource_alloc_tree_scan(resource_read_header_size(0x315736));
    resource_dma_read(source, 0x315736);
    D_801D06AC = resource_alloc(((u16 *)source)[15]);
    memcpy(source, D_801D06AC, ((u16 *)source)[15]);
    base = D_801D06AC;
    offset = ((u16 *)base)[0];
    table0 = base + offset;
    offset = ((u16 *)base)[1];
    table1 = base + offset;
    offset = ((u16 *)base)[2];
    table2 = base + offset;
    offset = ((u16 *)base)[3];
    table3 = base + offset;
    offset = ((u16 *)base)[4];
    table4 = base + offset;
    offset = ((u16 *)base)[5];
    table5 = base + offset;
    offset = ((u16 *)base)[6];
    table6 = base + offset;
    offset = ((u16 *)base)[7];
    table7 = base + offset;
    offset = ((u16 *)base)[8];
    table8 = base + offset;
    offset = ((u16 *)base)[9];
    table9 = base + offset;
    offset = ((u16 *)base)[10];
    table10 = base + offset;
    offset = ((u16 *)base)[11];
    table11 = base + offset;
    offset = ((u16 *)base)[12];
    table12 = base + offset;
    offset = ((u16 *)base)[13];
    table13 = base + offset;
    offset = ((u16 *)base)[14];
    table14 = base + offset;
    D_801D0690 = table0;
    D_801D0698 = table1;
    D_801D0680 = table2;
    D_801D0684 = table3;
    D_801D0688 = table4;
    D_801D0738 = table5;
    D_801D06F4 = table6;
    D_801D0694 = table7;
    D_801D068C = table8;
    D_801D069C = table9;
    D_801D06A0 = table10;
    D_801D06A4 = table11;
    D_801D06A8 = table12;
    D_801D073C = table13;
    D_801D0830 = table14;
    resource_free(source);
}
