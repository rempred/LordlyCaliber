#include "game/cold_boot_task.h"
#include "game/character_record.h"

typedef struct {
    s32 (*draw)(u8 *);
    float matrix[4][4];
    s16 field_44, field_46, field_48;
    u32 color;
    s16 extent;
} StatBar;

typedef struct {
    u8 reserved[0x378];
    StatBar bars[7];
    u8 reserved_5C4[0x54];
    CharacterRecord record;
} BootContext;

extern BootContext *D_801EFE48;
extern u32 D_801EFE70[];
s32 func_0023FBD8(u8 *);
void guMtxIdentF(float matrix[4][4]);

void func_0023FDCC(BootActor *actor)
{
    BootContext *context = D_801EFE48;
    CharacterRecord *record = &context->record;
    u16 value;

    record->primary_class_id = actor->primary_class;
    record->secondary_class_id = actor->secondary_class;
    func_8016F11C(record, 8);
    actor->stats[0] = record->max_hp;
    actor->stats[1] = record->strength;
    value = record->vitality;
    actor->stats[2] = value;
    actor->stats[3] = record->intelligence;
    actor->stats[4] = record->mentality;
    actor->stats[5] = record->agility;
    actor->stats[6] = record->dexterity;

    {
        s32 index;
        s32 row_offset;
        u16 *stat;
        for (stat = actor->stats, index = 0, row_offset = 0; index < 7; index++, stat++, row_offset--) {
            StatBar *bar = &D_801EFE48->bars[index];
            bar->field_44 = 0;
            bar->field_46 = 2;
            bar->field_48 = 2;
            bar->color = D_801EFE70[index];
            bar->extent = (*stat / 150.0f) * 60.0f;
            guMtxIdentF(bar->matrix);
            value = 10;
            bar->matrix[3][0] = 105.0f;
            bar->draw = func_0023FBD8;
            bar->matrix[3][1] = 75 + 8 * row_offset;
            bar->matrix[3][2] = -value;
        }
    }
}
