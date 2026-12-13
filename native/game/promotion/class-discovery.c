/* Modified-game C for US Rev 0 z64 0xC3DAC..0xC3F50.
 * Reconstructed from the original owner, not an accepted matching-C claim.
 * Named-class aliases fall back to the character's secondary class. The two
 * original roster walks intentionally have different final actor indices.
 */
#include "class_menu_config.h"
extern int lc_class_eligible(unsigned char actor, unsigned char target);

void func_000c3dac(void)
{
    u8 *flags = lc_discovery_flags;
    unsigned int index, target, primary;
    for (index = 1; index < PLAYER_CHARACTER_TABLE_COUNT; ++index) {
        CharacterRecord *actor = &g_player_character_records[index].record;
        primary = actor->primary_class_id;
        target = primary < LC_RECORD_COUNT ? lc_named_class_map[primary] : 0;
        if (target == 0) target = actor->secondary_class_id;
        if (primary != 0 && target < LC_CLASS_COUNT)
            flags[target >> 3] |= 1U << (target & 7);
    }
    /* Keep the retail terminal-row calls. Expanded layouts supply their own
     * bounded scan count; it must never exceed the discovery allocation or
     * the one-byte target-ID range.
     */
    for (target = 0; target < LC_DISCOVERY_SCAN_COUNT; ++target) {
        if (flags[target >> 3] & (1U << (target & 7))) continue;
        for (index = 1; index < 99; ++index) {
            if ((u8)lc_class_eligible(index, target)) {
                flags[target >> 3] |= 1U << (target & 7);
            }
        }
    }
}
