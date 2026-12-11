#include "game/class_sprite.h"
#include "game/character_record.h"
#include "game/cutscene_sprite_subject.h"

extern int event_flag_test(s16 flag);

void func_0028CFD8(u8 first, u8 second) {
    s32 slot;

    for (slot = 0; slot < 50; slot++) {
        PanelSpriteSubject *record = (PanelSpriteSubject *)g_cutscene_panel_position_state->subjects[slot];
        if (record && !record->sprite) {
            u16 original = record->subject.field2C;
            s32 classId = original;
            u8 variant;
            if (classId == 0xDC) {
                classId = 0x6D;
            }
            if (classId == 0xDD) {
                classId = 0x63;
            }
            if (original == 0x51 && g_player_character_records[1].record.primary_class_id == 0x53) {
                classId = 0x53;
            }
            variant = record->subject.pad00[6];
            if (classId == 0x86) {
                variant = event_flag_test(13);
            }
            if (classId == 0x71) {
                variant = event_flag_test(14);
            }
            record->sprite = class_load_sprite(classId, variant, &record->pixels);
        }
    }
}
