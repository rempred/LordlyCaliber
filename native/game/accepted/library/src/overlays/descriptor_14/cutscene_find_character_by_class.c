typedef unsigned char u8;
typedef signed int s32;
typedef struct {
    u8 record_bytes[0x34];
} ScenarioRosterRow;
typedef struct {
    u8 record_bytes[0x38];
} ArmyRosterRow;
extern ScenarioRosterRow D_80195560_copy[];
extern ArmyRosterRow D_80193BC0_copy[];
extern char *g_unique_character_names[];
/* Find a persistent character by primary class ID, with the fixed name table as fallback. */
void *cutscene_find_character_by_class(s32 primary_class_id) {
    s32 character_index;
    for (character_index = 0; character_index < 100; character_index++) {
        if (D_80195560_copy[character_index].record_bytes[0x11] == primary_class_id) {
            return &D_80195560_copy[character_index];
        }
    }
    for (character_index = 0; character_index < 100; character_index++) {
        if (D_80193BC0_copy[character_index].record_bytes[0x11] == primary_class_id) {
            return &D_80193BC0_copy[character_index];
        }
    }
    if (primary_class_id >= 0x54) {
        return g_unique_character_names[primary_class_id];
    }
    return ((void *)0);
}
