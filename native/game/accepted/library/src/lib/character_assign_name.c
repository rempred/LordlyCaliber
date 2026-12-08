#include "game/character_record.h"
#include "game/record_name_selection.h"

typedef struct { u32 key[3]; } NameResourceKeys;

extern NameResourceKeys g_random_name_resource_keys;
extern const u8 *g_unique_character_names[];

extern void *resource_load_decompressed(u32 key);
extern s32 rand(void);
extern void bzero(void *destination, s32 size);
extern u8 *lib_strcpy(u8 *destination, const u8 *source);
extern s32 lib_strcmp(const u8 *first, const u8 *second);
extern void *resource_free(void *resource);

/* Assign a character name and check randomly chosen names for collisions. */
void character_assign_name(s32 table_mode, u8 record_index)
{
    CharacterRecord *character;
    s32 primary_class_id;
    s32 attempts_left;
    u32 table_selector;
    u32 keys[3];

    if ((u8)table_mode == 0) {
        character = &g_player_character_records[record_index].record;
    } else {
        character = &g_scenario_character_records[record_index];
    }

    primary_class_id = character->primary_class_id;
    if (((u8)primary_class_id < 0x51) || ((u32)(primary_class_id - 0x72) < 3)) {
        attempts_left = 0x20;
        /* Keep the byte mode as a word outside the retry loop. KMC otherwise
         * leaves the mode-one constant inside the conditional second scan. */
        table_selector = (u8)table_mode;
        do {
            u8 *name_table;
            u8 *chosen_name;
            s32 names_to_skip;
            s32 duplicate_name;
            s32 other_index;
            u32 *name_resource_key;

            name_resource_key = &keys[character->gender];
            *(NameResourceKeys *)keys = g_random_name_resource_keys;
            name_table = resource_load_decompressed(*name_resource_key);
            names_to_skip = rand() % 256;
            chosen_name = name_table;
            while (names_to_skip != 0) {
                while (*chosen_name++ != 0) {
                }
                names_to_skip--;
            }

            bzero(character->name, 0x11);
            lib_strcpy(character->name, chosen_name);
            resource_free(name_table);
            attempts_left--;

            duplicate_name = 0;
            for (other_index = 1; other_index < 100; other_index++) {
                if ((table_selector == 0) && (record_index != other_index) &&
                    (g_player_character_records[other_index].record.primary_class_id != 0) &&
                    (lib_strcmp(character->name, g_player_character_records[other_index].record.name) == 0)) {
                    duplicate_name++;
                    break;
                }
            }
            if (duplicate_name == 0) {
                for (other_index = 1; other_index < 100; other_index++) {
                    if ((table_selector == 1) && (record_index != other_index) &&
                        (g_scenario_character_records[other_index].primary_class_id != 0) &&
                        (lib_strcmp(character->name, g_scenario_character_records[other_index].name) == 0)) {
                        duplicate_name++;
                        break;
                    }
                }
            }
            attempts_left &= -(duplicate_name != 0);
        } while (attempts_left != 0);
    } else {
        lib_strcpy(character->name, g_unique_character_names[(u8)primary_class_id]);
    }
}
