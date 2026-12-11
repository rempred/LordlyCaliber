#include "game/battle_clash.h"
#include "game/character_record.h"

int func_0020BF7C(void);
int func_0020BF8C(void);
#define STAGE (*(u8 *)0x801936A7)
#define SQUAD_LEADER(i) (((u8 *)0x801971F2)[(i) * 25])
#define CLASS(i) (((CharacterRecord *)0x80195560)[i].primary_class_id)

int battle_is_special_encounter(void)
{
    int class_id = CLASS(SQUAD_LEADER(g_battle_side1_source.squad_index));
    if (func_0020BF7C() || func_0020BF8C())
        return 0;
    if (class_id == 0x87)
        return 1;
    if (g_battle_side1_source.squad_index == 31) {
        switch (STAGE) {
        case 0x27:
        case 0x2D:
        case 0x2E:
        case 0x2F:
        case 0x34:
        case 0x3C:
            return 1;
        }
    }
    if (STAGE == 0x3B && (unsigned)(*(u8 *)0x801976E8 - 30) < 5)
        return 1;
    return *(u8 *)0x801976E8 == 30;
}
