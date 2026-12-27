/* Class data is loaded once at the top of 4 MiB RDRAM before the first
 * main-heap initialization. Every later heap reset clamps Arena 0 below
 * lc_class_data_start so gameplay (0x80243DB0..ceiling) and ovl_15
 * (0x801BA710..ceiling) each remain one unbroken contiguous arena.
 */
#include "class_runtime_config.h"
#include "common/types.h"
extern u8 lc_class_data_start[], lc_reclaimed_classes[];
extern u8 lc_old_appearances[], lc_old_names[];
void lc_original_heap_init(u32, u32);
void lc_original_pool_add(u32, u32);
void lc_original_secondary_reset(void);
void lc_dma_read(u32, void *, u32);
#ifndef LC_DMA_INVALIDATES_ICACHE
void lc_inval_icache(void *, u32);
#endif
#ifdef LC_USER_EXT
void lc_load_user_ext(void);
#endif

static void add_reclaimed_storage(void)
{
#if LC_RECLAIM_SIZE != 0
    lc_original_pool_add((u32)lc_reclaimed_classes, LC_RECLAIM_SIZE);
#endif
    lc_original_pool_add((u32)lc_old_appearances, 0x3D0);
    lc_original_pool_add((u32)lc_old_names, 0x4B0);
}

void lc_heap_reset(u32 start, u32 size)
{
    u32 limit = (u32)lc_class_data_start;
    if (start >= limit)
        size = 0;
    else if (size > limit - start)
        size = limit - start;
    lc_original_heap_init(start, size);
    add_reclaimed_storage();
}

void lc_secondary_reset(void)
{
    lc_original_secondary_reset();
    add_reclaimed_storage();
}

void lc_boot_classes(u32 start, u32 size)
{
    lc_dma_read(LC_ROM_DATA, lc_class_data_start, LC_RESERVED_BYTES);
#ifndef LC_DMA_INVALIDATES_ICACHE
    lc_inval_icache(lc_class_data_start, LC_RESERVED_BYTES);
#endif
#ifdef LC_USER_EXT
    lc_load_user_ext();
#endif
    lc_heap_reset(start, size);
}
