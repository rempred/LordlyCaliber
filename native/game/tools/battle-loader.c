/* The battle overlay needs synchronous PI completion before entering code in
 * Expansion Pak memory. Inspect the resident identity through uncached KSEG1. */
#include "common/types.h"
extern u8 lc_module[];
extern void osInvalDCache(void *, int);
extern void osInvalICache(void *, int);

#ifdef LC_CONTINUATION
void lc_battle_dma(void)
#else
#ifdef LC_HIGH_ATTACK
extern void lc_battle_dma(void);
#endif
void lc_load_battle_module(void)
#endif
{
    volatile u32 *pi = (volatile u32 *)0xa4600000;
#ifndef LC_CONTINUATION
    const volatile u32 *header = (const volatile u32 *)((u32)lc_module | 0x20000000u);
    if (header[0] == LC_MAGIC && header[1] == LC_VERSION) return;
#endif
#ifdef LC_HIGH_ATTACK
    lc_battle_dma();
#else
    osInvalICache(lc_module, LC_BYTES);
    osInvalDCache(lc_module, LC_BYTES);
    while (pi[4] & 3) {}
    pi[0] = (u32)lc_module & 0x1fffffffu;
    pi[1] = 0x10000000u + LC_ROM;
    pi[3] = LC_BYTES - 1;
    while (pi[4] & 3) {}
#endif
}
