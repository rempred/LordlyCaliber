/* Invalidate the destination before synchronous DMA. Read the header via
 * KSEG1, so cached data left by another title cannot satisfy this test. */
#include "common/types.h"
#include "game/selection_display_rows.h"
#include "game/character_record.h"

extern void osInvalICache(void *, s32);
extern void osInvalDCache(void *, s32);
extern void func_0002de50(u32 rom, void *destination, u32 bytes);
extern u8 lc_module[];

#ifdef LC_CHAOS
void lc_load_chaos(void);
#endif

#if defined(LC_CONTINUATION) || !defined(LC_CHAOS)
#ifdef LC_CONTINUATION
void lc_load_chaos(void)
#else
static inline void load_module(void)
#endif
{
    osInvalDCache(lc_module, LC_BYTES);
    func_0002de50(LC_ROM, lc_module, LC_BYTES);
    osInvalICache(lc_module, LC_BYTES);
}
#endif

#ifndef LC_CONTINUATION
static inline void ensure_loaded(void)
{
    const volatile u32 *header = (const volatile u32 *)((u32)lc_module | 0x20000000U);
    if (header[0] == LC_SIGNATURE && header[1] == LC_VERSION) return;
#ifdef LC_CHAOS
    lc_load_chaos();
#else
    load_module();
#endif
}

#ifdef LC_CHAOS
struct Task;
extern void lc_chaos_draw(struct Task *, int);
void lc_chaos_submit(struct Task *task, int bytes)
{
    ensure_loaded();
    lc_chaos_draw(task, bytes);
}
#elif defined(LC_LUCK)
extern void lc_luck_draw(const CharacterRecord *);
void lc_luck_submit(const CharacterRecord *record)
{
    ensure_loaded();
    lc_luck_draw(record);
}
#else
extern void lc_alignment_draw(const SelectionDisplayRow *, u32, u32);
void lc_alignment_submit(const SelectionDisplayRow *rows, u32 count, u32 first)
{
    ensure_loaded();
    lc_alignment_draw(rows, count, first);
}
#endif
#endif
