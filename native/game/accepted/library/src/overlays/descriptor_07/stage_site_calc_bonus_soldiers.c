#include "game/stage_map_events.h"
#include "common/types.h"
#include "game/stage_site.h"

extern s32 D_801F1070;
extern const double D_801EE7F0;

u8 stage_site_calc_bonus_soldiers(void)
{
    s32 site;
    s32 total = 0;

    for (site = 0; site < D_801F1070; site++) {
        if (g_stage_site_records[site].flags & 2) {
            float base, fraction;
            s32 rate, amount;

            base = g_stage_site_records[site].base;
            rate = g_stage_site_records[site].rate;
            if (rate == 0xFF) {
                fraction = 50.0f;
            } else {
                fraction = rate & 0x7F;
            }
            fraction = base * (fraction / 100.0f);
            amount = (s32)(fraction * D_801EE7F0);
            if (amount == 0) {
                amount = 1;
            }
            total += amount;
        }
    }
    return total;
}
