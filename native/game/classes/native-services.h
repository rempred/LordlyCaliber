#ifndef LORDLY_NATIVE_SERVICES_H
#define LORDLY_NATIVE_SERVICES_H
/* Shift-proof indirection table for slab:cold-boot-loader-00040e80 services
 * called by pre-linker LC05CLAS modules. Initialized with retail addresses
 * during class-runtime compilation and patched with ShiftableLinker's final
 * linked VRAM addresses immediately after linkPatches().
 */
enum {
    LC_NSVC_EVENT_FLAG_TEST = 0,       /* event_flag_test (0x8016fef4) */
    LC_NSVC_EVENT_FLAG_SET = 1,        /* event_flag_set (0x8016fe78) */
    LC_NSVC_FIND_EQUIP_INDEX = 2,      /* inventory_find_equipment_index (0x8016b6fc) */
    LC_NSVC_EQUIP_GET_RANK = 3,        /* equipment_get_rank (0x8016f614) */
    LC_NSVC_FUNC_00040FF4 = 4,         /* func_00040FF4 (0x8016b0f4) */
    LC_NSVC_ITEM_GET_TARGET_MODE = 5,  /* item_get_target_mode (0x8016f540) */
    LC_NSVC_SAVE_ENCODE_ROSTER = 6,    /* save_encode_player_roster (0x8016cf64) */
    LC_NSVC_SAVE_RESET_PROBE = 7,      /* save_reset_probe_bits (0x8016cd90) */
    LC_NSVC_SAVE_LOAD_PROBE = 8,       /* save_load_probe_bits (0x8016cdcc) */
    LC_NSVC_SAVE_STORE_PROBE = 9,      /* save_store_probe_bits (0x8016cdf4) */
    LC_NSVC_STORY_FLAG_GET = 10,       /* event_flag_test_word_argument (0x801702f8) */
    LC_NSVC_STORY_FLAG_SET = 11,       /* event_flag_set_indexed (0x8017049c) */
    LC_NSVC_INV_RECOUNT_EQUIPPED = 12, /* inventory_recount_equipped (0x8016b774) */
    LC_NSVC_NAME_ENCODE = 13,          /* func_00050918 (0x8017aa18) */
    LC_NSVC_NAME_DECODE = 14,          /* func_000509f4 (0x8017aaf4) */
    LC_NSVC_SCENARIO_KEY_PTR = 15,     /* D_8018F481 (0x8018f481, u8 * data) */
    LC_NSVC_MOVEMENT_FLAG = 16,        /* func_0005c110 (0x80186210) */
    LC_NSVC_CHAR_APPLY_LEVEL_UP = 17,  /* character_apply_level_up (0x8016eba4) */
    LC_NSVC_COUNT = 20
};
extern unsigned int lc_native_services[LC_NSVC_COUNT];
#endif
