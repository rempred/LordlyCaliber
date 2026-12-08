#include "game/character_record.h"
#include "game/class_field_lookups.h"

/* Return the name from the class selected by the character's two class IDs. */
const u8 *class_get_name(s32 primary_class_id, s32 secondary_class_id)
{
    /* Bias by one record (0x80187BCC) so name_ptr sits at a nonzero offset (+0x48),
     * preventing KMC from hoisting the base address into a separate register. */
    CharacterClassRecord *classes = (CharacterClassRecord *)(0x80187C14 - sizeof(CharacterClassRecord));
    int primary_class = primary_class_id & 0xFF;
    int alternate_class = secondary_class_id & 0xFF;

    if (classes[primary_class + 1].related_class_id == alternate_class) {
        return classes[primary_class + 1].name_ptr;
    }

    return classes[alternate_class + 1].name_ptr;
}
