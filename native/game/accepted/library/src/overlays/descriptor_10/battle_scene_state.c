/*
 * Battle scene lifetime, action timing and battle panels.
 *
 * battle_scene_init allocates g_battle_scene_context, places g_battle_command_stream inside it
 * and builds the roster. The scene holds resource caches, child lists, panel timers and a
 * pointer to optional saved player data. battle_scene_teardown tests the same flags before
 * restoring that data.
 *
 * For action timing, keep the wait step of 2 in battle_pose_advance_script aligned with the
 * marker and duration divisions in func_001F197C. Mode bit 0 offsets a selector by 50. Live
 * playback and duration measurement handle jumps and returns differently.
 *
 * To change which of the six attack options appear, check D_801CE900, the availability bits in
 * D_801939CC and both battle_get_enabled_attack_option and enabled_option. To change display
 * time, edit both 45 values in battle_show_attack_name_panel or the 30 in battle_show_message.
 * Cache lifetimes are separate.
 */

#include "game/sound_channel.h"
#include "common/bcopy.h"
#include "common/ob64_runtime_strings.h"
#include "common/syncprintf.h"
#include "common/types.h"
#include "game/battle_callbacks.h"
#include "game/battle_child_sprite.h"
#include "game/battle_clash.h"
#include "game/battle_image_strip.h"
#include "game/battle_panel_record.h"
#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/battle_roster_types.h"
#include "game/battle_scene.h"
#include "game/battle_scene_steps.h"
#include "game/battle_scene_units.h"
#include "game/boot_memory_copy.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw.h"
#include "game/combat_draw_commands.h"
#include "game/combat_evaluator.h"
#include "game/combat_pose_record.h"
#include "game/combat_selector.h"
#include "game/combat_state.h"
#include "game/cutscene_panels.h"
#include "game/equipment_data.h"
#include "game/formation_panel.h"
#include "game/image_1f_view.h"
#include "game/ovl14_scene.h"
#include "game/panel_constructor.h"
#include "game/panel_list_aliases.h"
#include "game/scene_projection.h"
#include "game/battle_attack_option.h"

/* The first cache stores pointer, lifetime, ID. The second stores pointer, key, lifetime. */
typedef struct {
    void *data;
    s32 ttl;
    s32 id;
} Slot1F;

/*
 * A child embeds live script state at +0x44. The parent supplies class words at +0x48 and
 * +0x4C.
 */
typedef struct {
    unsigned char prefix[0x44];
    Func001F1218State state;
} ChildRecord;

typedef struct {
    ChildRecord *children[3];
    unsigned char unk0C[0xC];
    ChildRecord *extra18;
    ChildRecord *extra1C;
    unsigned char unk20[0x28];
    int field48;
    int field4C;
} ParentRecord;

typedef struct {
    u8 unk000[0x600];
    u32 status;
} LabelUnit1F;

typedef struct {
    float red, green, blue;
    u8 amount;
} DrawBlend;

typedef void (*Draw1F)(u8 *o);

struct DrawImage {
    u8 field00, field01, field02, format;
    u16 width, height;
};

typedef union DrawMatrix {
    u32 words[16];
    double alignment;
} DrawMatrix;

/* The decoder bounds the indexed trailing bytes of this interior view. */
typedef struct DrawPose {
    u8 unknown00[0xC];
    s16 offset_x, offset_y, offset_z;
    u8 items[1];
} DrawPose;

struct DrawObject {
    u8 unknown00[0x18];
    int field18;
    short field1C, field1E, field20, field22, field24, field26;
    short field28, field2A, field2C, field2E, field30, field32, field34;
    u8 field36, field37, field38, field39, field3A, field3B, field3C, field3D;
    u8 unknown3E[2];
    void *actor;
    u8 unknown44[0xA];
    short field4E, field50, field52, field54;
};

typedef struct Light1F8 {
    f32 pos[3];
    f32 dir[3];
    f32 scale[3];
    u8 rgba[4];
    s32 on;
    u8 unk2C[4];
} Light1F8;

extern u8 D_800EB1F0[];
extern SoundChannel D_800EB240;
extern SoundChannel D_800EB290;
extern const u16 D_801CF3F0;
extern const u16 D_801CF3F2;
extern const u16 D_801CF3F4[];
extern const u16 D_801CEF10;
extern const u16 D_801CEF14;
extern const u16 D_801CEF12;
float D_801CE8EC = 0.0f;
float D_801CE8F0 = 0.0f;
float D_801CE8F4 = 0.0f;
u8 D_801CE8F8 = 2;
s32 D_801CE8FC = 64;

/* The first option has three referenced labels. KMC aligns the next
 * array to four bytes, so both initial records are emitted in parts. */
BattleOptionTable D_801CE900 = { { 0, 7 } };
u8 D_801CE902 = 62;
static u8 s_801CE903 = 0;
s16 D_801CE904[] = { 5 };
static u8 s_801CE906 = 1;
static u8 s_801CE907 = 15;
static u8 s_801CE908[] = { 70, 0 };
static s16 s_801CE90A = 6;
static Opt1F s_801CE90C[] = {
    { { 2, 23, 78, 0 }, 7 },
    { { 3, 31, 86, 0 }, 8 },
    { { 4, 38, 156, 0 }, 9 },
    { { 5, 46, 98, 0 }, 10 },
};
static u32 s_801CE924[3] = { 0 };
static CombatDrawCommand D_801CE930[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000F00, 0x00000000 },
    { 0xE2001E01, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CE980[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000F00, 0x00000000 },
    { 0xE3000C00, 0x00080000 },
    { 0xFC611603, 0x1FFCFFF8 },
    { 0xE200001C, 0x0C184240 },
    { 0xE3001201, 0x00002000 },
    { 0xE2001E01, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CE9E0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xD9000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000C00, 0x00080000 },
    { 0xFC6196C3, 0xFF2FFFFF },
    { 0xE200001C, 0x00504240 },
    { 0xE3001201, 0x00002000 },
    { 0xE2001E01, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CEA38[] = {
    { 0xFC62FFFF, 0x1FFCF238 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CEA48[] = {
    { 0xFC62FFFF, 0x2FFD7238 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CEA58[] = {
    { 0xFC1197FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CEA68[] = {
    { 0xFC2197FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CEA78[] = {
    { 0xFC21A3FF, 0xFF0FFE3F },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CEA88[] = {
    { 0xFC62FE03, 0x1F0CF3FD },
    { 0xDF000000, 0x00000000 },
};
static CombatDrawCommand D_801CEA98[] = {
    { 0xFC62FE03, 0x2F0D73FD },
    { 0xDF000000, 0x00000000 },
};
u8 D_801CEAA8 = 0;
u8 D_801CEAA9 = 0;
u8 D_801CEAAA = 0;
u8 D_801CEAAB = 0;
u8 D_801CEAAC = 255;
u8 D_801CEAAD = 255;
u8 D_801CEAAE = 255;
s32 D_801CEAB0 = 0;
s32 D_801CEAB4 = 1;
u8 D_801CEAB8[][4] = {
    { 1, 2, 3, 4 }, { 1, 2, 3, 4 }, { 7, 8, 7, 8 }, { 25, 26, 25, 26 },
    { 13, 14, 13, 14 }, { 17, 18, 17, 18 }, { 11, 12, 11, 12 }, { 19, 20, 19, 20 },
    { 5, 6, 5, 6 }, { 5, 6, 5, 6 }, { 10, 10, 10, 10 }, { 29, 29, 29, 29 },
    { 15, 16, 15, 16 }, { 9, 9, 9, 9 }, { 1, 1, 1, 1 }, { 23, 23, 23, 23 },
    { 24, 24, 24, 24 }, { 24, 24, 24, 24 }, { 1, 1, 1, 1 }, { 23, 23, 23, 23 },
    { 23, 23, 23, 23 }, { 23, 23, 23, 23 },
};
CombatDrawCommand D_801CEB10[] = {
    { 0xFC11A7FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801CEB20[] = {
    { 0xFC1197FF, 0xFFFFFE38 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801CEB30[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE200001C, 0x0C184240 },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801CEBA0[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE200001C, 0x0F0A4000 },
    { 0xFC119623, 0xFF2FFFFF },
    { 0xE3001801, 0x000000C0 },
    { 0xE3000D01, 0x00000000 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3000F00, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
CombatDrawCommand D_801CEC18[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00100000 },
    { 0xE7000000, 0x00000000 },
    { 0xD7000002, 0x80008000 },
    { 0xE200001C, 0x0C184240 },
    { 0xFC11FFFF, 0xFFFFF438 },
    { 0xE3001201, 0x00002000 },
    { 0xE3000C00, 0x00080000 },
    { 0xE3000F00, 0x00000000 },
    { 0xD9C0F9FA, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static u32 s_801CEC78[2] = { 0 };
u8 D_801CEC80[] = {
    5, 5, 5, 6, 6, 6, 7, 7, 7, 8, 8, 8,
    1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4,
};
CombatDrawCommand D_801CEC98[] = {
    { 0xE7000000, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000A01, 0x00000000 },
    { 0xE7000000, 0x00000000 },
    { 0xE3000C00, 0x00000000 },
    { 0xFCFFFFFF, 0xFFFCF279 },
    { 0xE200001C, 0x00553048 },
    { 0xE2001E01, 0x00000000 },
    { 0xE3001201, 0x00000000 },
    { 0xDF000000, 0x00000000 },
};
static u32 s_801CECE8[2] = { 0 };
u8 D_801CECF0[][2] = {
    { 1, 1 }, { 2, 18 }, { 3, 4 }, { 4, 5 }, { 5, 1 }, { 6, 9 }, { 7, 9 }, { 8, 9 },
    { 1, 1 }, { 2, 18 }, { 3, 4 }, { 4, 5 }, { 5, 1 }, { 6, 9 }, { 7, 9 }, { 8, 9 },
    { 1, 1 }, { 2, 2 }, { 3, 4 }, { 4, 5 }, { 5, 1 }, { 6, 9 }, { 7, 9 }, { 8, 9 },
    { 1, 1 }, { 2, 18 }, { 3, 4 }, { 4, 5 }, { 5, 1 }, { 6, 9 }, { 7, 9 }, { 8, 9 },
    { 1, 1 }, { 2, 2 }, { 3, 4 }, { 4, 5 }, { 6, 9 }, { 7, 9 }, { 8, 9 }, { 1, 1 },
    { 2, 2 }, { 3, 20 }, { 4, 5 }, { 5, 1 }, { 6, 9 }, { 7, 9 }, { 8, 9 }, { 1, 11 },
    { 1, 11 }, { 1, 11 }, { 1, 11 }, { 1, 1 }, { 2, 2 }, { 3, 4 }, { 4, 5 }, { 5, 1 },
    { 6, 4 }, { 7, 11 }, { 1, 1 }, { 2, 2 }, { 3, 4 }, { 4, 21 }, { 5, 1 }, { 6, 4 },
    { 7, 11 }, { 1, 1 }, { 2, 18 }, { 3, 20 }, { 4, 5 }, { 5, 1 }, { 6, 4 }, { 7, 11 },
    { 1, 1 }, { 2, 2 }, { 3, 4 }, { 4, 5 }, { 5, 1 }, { 6, 4 }, { 7, 11 }, { 1, 1 },
    { 2, 2 }, { 3, 20 }, { 4, 5 }, { 5, 1 }, { 6, 4 }, { 7, 11 }, { 1, 17 }, { 2, 18 },
    { 3, 4 }, { 4, 5 }, { 5, 1 }, { 6, 4 }, { 7, 11 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
};
static u16 s_801CEDB0[] = {
    0, 1, 1, 1, 6, 18, 1, 1, 1, 12,
    1, 10, 1, 6, 1, 1, 2, 2, 2, 2,
    2, 2, 2, 5, 5, 5, 5, 5, 5, 1,
    1, 1, 1, 1, 1, 1, 1, 0,
};
s32 D_801CEDFC[] = { -9, -9, -9, 9, 9, 0 };

extern u8 D_80193BD4[];
extern u8 D_80195574[];
extern s16 D_801D071C;
extern s16 D_801D0820;
extern u8 D_801D0828[];
extern s16 D_80220E70;
extern s16 D_80220E72;
extern s16 D_80220E74;
extern f32 D_801D06F0;
extern f32 D_801D0718;
extern f32 D_801D0740;
extern f32 D_801D0764;
extern f32 D_801D0768;
extern f32 D_801D0814;
extern s32 D_801D0838;
extern s32 D_801D0734;
extern s32 D_801D070C;
extern float D_801D0720;
extern float D_801D0730;
extern float D_801D072C;
extern float D_801D083C;
extern float D_801D0704;
extern float D_801D0700;
static const double D_801D0098;
static const double D_801D00A0;
static const double D_801D00A8;
static const double D_801D00B0;
static const double D_801D00B8;
static const double D_801D00C0;
static const double D_801D00C8;

extern const double D_801CFDA0;
extern const double D_801CFDA8;
extern const float D_801CE8CC;
extern const float D_801CE8D0;
extern const float D_801CE8D4;
extern const float D_801CE8D8;
extern const float D_801CE8DC;
extern const float D_801CE8E0;
extern const float D_801CE8E4;
extern const float D_801CE8E8;
extern float D_801D06FC;
extern float D_801D0710;
extern const double D_801CFDB0;
extern const double D_801CFDB8;
extern const double D_801CFE00;
extern const double D_801CFE08;
extern const double D_801CFE10;
extern u8 D_80197207[];
extern u8 D_801939CC;
extern u16 D_800E8700;
extern const CombatDrawCommand D_80186BD0[];
extern u8 *D_801D0830;
extern u8 D_800E9C0A[];
extern char D_801CE890[];
extern u8 D_801CE8A8[];
extern u8 D_80196AED;
extern u8 D_801976DA;
extern u8 D_801976D9;
extern u16 D_80193BD8[];
extern u8 D_80193BF3[];
extern char D_801CFDFC[];
extern int D_801CE8C4;
extern DrawMatrix *D_801969B0;
extern Light1F8 D_801D0774[2];
extern f32 D_801D0778;
extern f32 D_801D077C;
extern f32 D_801D0780;
extern f32 D_801D0784;
extern f32 D_801D0788;
extern f32 D_801D078C;
extern f32 D_801D0790;
extern f32 D_801D0794;
extern u8 *D_801D06F4;
extern CombatDrawVertex *D_80197178;

void func_00208DC8(void *ch, s32 id);
void *resource_load_decompressed(u32 id);
void *resource_free(void *ptr);
void *func_0002CD70(void *destination, int value, unsigned int count);
extern int rand(void);
extern int battle_actor_has_flag_10(void *object);
extern u8 class_get_body_code(int, int);
extern u32 func_00204F34(int, int, int, int, u32, u32, u8 *, u8 *, u8 *);
extern u32 func_002050AC(u32, u32, u32, u8 *, u8 *, u8 *);
extern void func_0020C4B8(int, int, int, int *, int *);
s32 battle_scene_get_pose_point_x(s32 index);
s32 battle_scene_get_pose_point_y(s32 index);
s32 battle_scene_get_pose_point_z(s32 index);
extern float __builtin_sqrtf(float);
extern float func_0002d3e0(float, float);
void battle_roster_build_scene_actors(int selector);
void func_000523b4(int);
void func_0004ef34(void *, int, int);
void func_00052ae8(Panel *, PanelContent *);
void panel_draw_selection_cursor(s32 x, s32 y);
int event_flag_test(s16 flag);
void *resource_alloc(u32 bytes);
int strcmp_0002c9e0(const unsigned char *left, const unsigned char *right);
int battle_get_attack_label_index(u32);
void func_001F913C(Size1F *, int, int);
s32 strlen(const s8 *s);
int sprintf(char *buf, const char *fmt, ...);
s32 battle_get_clash_flag_08(void);
s32 battle_get_session_flags(void);
void battle_art_load_scene_tables(void);
void func_00205220(void);
void func_00204F24(void);
void func_002057A0(void);
void func_00205760(s32 selector);
void func_001FFA8C(void);
void func_001FFAD0(void);
void func_00200480(void);
void func_0025FBE0(void);
void battle_effect_init_pool(void);
void func_00201108(void);
void battle_dispatch_state_selector(s32 selector);
void *battle_roster_lookup_actor(unsigned int);
u8 battle_formation_row_to_rank(int);
void func_0020FC7C(BattleRosterRecord *);
void func_00205778(int);
void func_00207A70(void);
void func_0020F3D4(void);
void battle_art_free_scene_tables(void);
void func_0025FC48(void);
void func_001FF108(void);
void func_00205228(void);
void func_00204F2C(void);
void func_002057DC(void);
void battle_effect_free_pool(void);
u16 func_0004f3c8(signed char *a);
void guScale(void *matrix, float x, float y, float z);
void func_000210c0(void *, float, float, float, float, float, float, float, float, float);
void func_000228d0(void *, unsigned short *, float, float, float, float, float);
void func_000225d0(void *, float, float, float, float, float, float, float);
void func_00023018(void *, float, float, float);
void guTranslate(void *matrix, float x, float y, float z);
extern void func_00022e90(float [4][4], float, float, float);
extern u8 class_get_unit_size(int, int);
extern void func_0025FD90(short, short *, short *);
extern int func_00205230(int, int);
extern int func_00205484(int, int, int, int, int, u32, CombatPoseIndexedRecord *);
extern void *func_00206BE0(int, int, CombatPoseIndexedRecord *, int, int, int, u8 *);
extern u16 battle_actor_find_weapon(void *);
extern void guMtxF2L(float [4][4], DrawMatrix *);
extern u8 func_00205794(void);
extern int func_00201D8C(u32);
extern void *func_00206888(int, CombatPoseIndexedRecord *, u32, u8 *);
extern float func_0002d3b0(float);

void battle_draw_centered_message(Panel *panel, s32 i);

/* === Menu sound requests === */

/* Request sound 0 on the menu channel. */
void battle_request_menu_sound_0(void) {
    func_00208DC8(D_800EB1F0, 0);
}

/* Request sound 1 on the menu channel. */
void battle_request_menu_sound_1(void) {
    func_00208DC8(D_800EB1F0, 1);
}

/* Request sound 2 on the menu channel, used for successful cursor steps. */
void battle_request_menu_sound_2(void) {
    func_00208DC8(D_800EB1F0, 2);
}

/* === Scene resource and attack label caches === */

/*
 * Return a resource by ID. Refresh a hit to 15 cache ticks or load into the first free slot. A
 * full cache returns null on a miss. ID zero marks a free entry and can match in the first
 * scan.
 */
void *battle_scene_get_cached_resource(s32 id) {
    Slot1F *slot = (Slot1F *)g_battle_scene_context;
    u32 index;
    for (index = 0; index < 16; index++) {
        if (slot[index].id == id) {
            slot[index].ttl = 15;
            return slot[index].data;
        }
    }
    for (index = 0; index < 16; index++) {
        if ((slot = (Slot1F *)g_battle_scene_context + index)->id == 0) {
            slot->id = id;
            slot->ttl = 15;
            return (slot = (Slot1F *)g_battle_scene_context + index)->data = resource_load_decompressed(id);
        }
    }
    return 0;
}

/*
 * Age both sets of 16 slots once. Decrement only occupied slots, free their buffers on reaching
 * zero and clear their lookup fields.
 */
void battle_scene_tick_resource_caches(void) {
    Slot1F *slot;
    u32 index;
    for (index = 0; index < 16; index++) {
        if ((slot = (Slot1F *)g_battle_scene_context + index)->id != 0) {
            if (--slot->ttl == 0) {
                resource_free(slot->data);
                {
                    Slot1F *released = (Slot1F *)g_battle_scene_context + index;
                    released->data = 0;
                    released->id = 0;
                }
            }
        }
    }
    /*
     * The label cache begins at +0xC0. A nonnull pointer marks occupancy. In this view id holds
     * the countdown and ttl holds the label key.
     */
    for (index = 0; index < 16; index++) {
        if ((slot = (Slot1F *)g_battle_scene_context + index + 16)->data != 0) {
            if (--slot->id == 0) {
                resource_free(slot->data);
                {
                    Slot1F *released = (Slot1F *)g_battle_scene_context + index + 16;
                    released->data = 0;
                    released->ttl = 0;
                }
            }
        }
    }
}

/*
 * Return the cached 90 by 15 strip for a label key or build it in the first free slot. Both
 * paths set the lifetime to 15 ticks. A full label cache returns null on a miss. Decoding
 * assumes the source resource is available.
 */
u8 *battle_scene_get_cached_attack_label(u32 key)
{
    /* Volatile access prevents KMC from hoisting the 0xC0 field offset into
     * the scan base. Read the found pointer before refreshing its counter.
     */
    volatile BattleSceneContext *scan = g_battle_scene_context;
    BattleSceneContext *slot;
    u32 i, selected, row, x;
    u8 *found;
    u8 *source, *output, *sourceRow, *destination;

    for (i = 0; i < 16; scan = (BattleSceneContext *)((u8 *)scan + 12)) {
        i++;
        if (scan->field_00C0 != 0 && scan->field_00C4 == key) {
            found = scan->field_00C0;
            scan->field_00C8 = 15;
            return found;
        }
    }
    /* Keep the same shift/add address expression at lookup and publication;
     * using a multiply changes KMC's address-operand order at lookup.
     */
    for (selected = 0; selected < 16; selected++) {
        if (((BattleSceneContext *)((u8 *)g_battle_scene_context +
                                    ((selected << 3) + (selected << 2))))->field_00C0 == 0) {
            /*
             * Resource 0x391270 stores consecutive strips. Skip the eight byte header in each
             * image.
             */
            source = battle_scene_get_cached_resource(0x00391270);
            output = resource_alloc(func_00201E08(0, 90, 15) + 8);
            output[0] = 0x36;
            output[1] = 0x34;
            output[2] = 2;
            *(u16 *)(output + 4) = 90;
            output[3] = 0;
            *(u16 *)(output + 6) = 15;
            for (row = 0; row < 15; row++) {
                /* Unsigned arithmetic retains the low 32-bit products for
                 * every key. The two helpers remain calls on every row.
                 */
                /*
                 * The first source row for key k is 15 * k. Format 4 and format 0 have separate
                 * strides.
                 */
                sourceRow = source + (func_00201E38(4, 90) * (row + key * 15) + 8);
                destination = output + (func_00201E38(0, 90) * row + 8);
                /* Split each source byte into four two bit values, one per output nibble. */
                for (x = 0; x < 90; x += 4) {
                    *destination++ = ((*sourceRow >> 2) & 0x30) | ((*sourceRow >> 4) & 3);
                    *destination++ = ((*sourceRow << 2) & 0x30) | (*sourceRow & 3);
                    sourceRow++;
                }
            }
            slot = (BattleSceneContext *)((u8 *)g_battle_scene_context +
                                          ((selected << 3) + (selected << 2)));
            slot->field_00C0 = output;
            slot->field_00C4 = key;
            slot->field_00C8 = 15;
            return slot->field_00C0;
        }
    }
    return 0;
}

/* === Pose selection and state reset === */

/*
 * Set selector a directly and start the command index at -1. Clear the wait, XYZ offsets and
 * both stack depths. Initialize all 16 values to 255 and deltas to zero. The current pose at
 * +0x0A survives until a pose command replaces it.
 */
void battle_pose_reset_state(Panel1F *p, s32 a) {
    p->h4 = a;
    p->h6 = -1;
    p->h8 = 0;
    p->h10 = 0;
    p->hE = 0;
    p->hC = 0;
    p->b46 = 0;
    p->b47 = 0;
    func_0002CD70(p->marks, 0xFF, 0x10);
    bzero(p->zero, 0x10);
}

/* Keeping the unsigned remainder in this inline result gives the caller the
 * original selector lifetime. Returning the combined word instead changes
 * the entry copy and predicate register with the pinned compiler. */
/* Combine three unsigned random draws and return a selector from 0 through 4. */
static __inline__ u32 random_selector_value(void)
{
    u32 first, second, third;
    first = rand();
    second = rand();
    third = rand();
    first <<= 18;
    first &= 0x0C000000u;
    second <<= 15;
    first |= second;
    first |= third;
    return first % 5u;
}

/*
 * Ignore requests ending in byte 0xFF. For a full selector of zero, mode bit 1 chooses a random
 * value below 5. Mode bit 0 then adds 50 to any accepted selector. Reset the command state
 * while keeping the current pose.
 */
void func_001F0E64(Func001F0E64Record *record, u32 incomingSelector)
{
    u32 selector = incomingSelector;

    /* Only the sentinel test narrows the incoming selector. */
    if ((unsigned char)selector == 0xFF) return;
    if (selector == 0 && (record->field_48 & 2)) {
        selector = random_selector_value();
    }
    /* Mode 3 turns a zero request into one of 50 through 54. Store only the low halfword. */
    if (record->field_48 & 1) selector += 50;
    /* Keep the pose at +0x0A while clearing wait, offsets and stack depths. */
    record->field_04 = selector;
    /* The interpreter increments before fetching, so -1 starts at command zero. */
    record->field_06 = -1;
    record->field_08 = 0;
    record->field_10 = 0;
    record->field_0E = 0;
    record->field_0C = 0;
    record->field_46 = 0;
    record->field_47 = 0;
    func_0002CD70(record->field_12, 0xFF, 16);
    bzero(record->field_22, 16);
}

/* === Scene lists and child motion === */

/* Compare two records by their first unsigned byte and return the signed difference. */
int battle_compare_first_byte(const void *left, const void *right)
{
    const unsigned char *a = left;
    const unsigned char *b = right;

    return a[0] - b[0];
}

/*
 * Append a primary pointer at scene +0x52C0 and increase the count at +0x56C0. There is room
 * for 256 pointers and no capacity check.
 */
void battle_scene_append_primary_node(void *record) {
    BattleSceneContext *state = g_battle_scene_context;
    int count = state->field_56C0;

    state->field_56C0 = count + 1;
    ((void **)state->field_52C0)[count] = record;
}

/*
 * Remove the first matching primary pointer, shift later entries down and null the old tail. An
 * absent record leaves the list unchanged.
 */
void func_001F0F90(void *record)
{
    u32 index;

    for (index = 0; index < (u32)g_battle_scene_context->field_56C0; index++) {
        if (((void **)g_battle_scene_context->field_52C0)[index] == record) {
            for (; index < (u32)g_battle_scene_context->field_56C0 - 1; index++) {
                ((void **)g_battle_scene_context->field_52C0)[index] =
                    ((void **)g_battle_scene_context->field_52C0)[index + 1];
            }
            ((void **)g_battle_scene_context->field_52C0)[--g_battle_scene_context->field_56C0] = 0;
            return;
        }
    }
}

typedef struct {
    u8 pad_0000[0x51E4];
    void *nodes[54];
    s32 count;
} SecondaryNodeList;

#define SECONDARY_LIST ((SecondaryNodeList *)g_battle_scene_context)

/*
 * Append a secondary pointer at +0x51E4. The count at +0x52BC follows 54 pointer slots. The
 * caller must leave room for the append.
 */
void battle_scene_append_secondary_node(void *record) {
    SecondaryNodeList *list = SECONDARY_LIST;
    int count = list->count;

    list->count = count + 1;
    list->nodes[count] = record;
}

/*
 * Remove the first matching secondary pointer if present. Compact the list and clear the
 * vacated tail without releasing the child.
 */
void battle_scene_remove_secondary_node(void *v) {
    s32 i;

    for (i = 0; i < SECONDARY_LIST->count; i++) {
        if (SECONDARY_LIST->nodes[i] == v) {
            bcopy(&SECONDARY_LIST->nodes[i + 1], &SECONDARY_LIST->nodes[i],
                  (SECONDARY_LIST->count - i - 1) * 4);
            SECONDARY_LIST->count--;
            SECONDARY_LIST->nodes[SECONDARY_LIST->count] = 0;
            return;
        }
    }
}

/*
 * Add the XZ steps to the accumulated float offsets, then write origin plus offset to the
 * child. Truncate each sum to an integer before narrowing to s16. Y stays unchanged.
 */
void battle_advance_child_xz_motion(void *child_data, void *motion_data) {
    ChildView *child = child_data;
    /* Pairs of floats at +8, +0x10 and +0x18 hold origin, running displacement and step. */
    float *origin = (float *)motion_data + 2;
    float *offset = origin + 2;
    float *step = offset + 2;

    offset[0] += step[0];
    offset[1] += step[1];
    child->pos[0] = (s16)(s32)(origin[0] + offset[0]);
    child->pos[2] = (s16)(s32)(origin[1] + offset[1]);
}

/*
 * Advance up to three primary poses using the actor's class pair, side and flag 10. Advance the
 * two extra children with both flags zero. Skip absent children.
 */
void battle_actor_advance_child_poses(void *object)
{
    ParentRecord *parent;
    ChildRecord **cursor;
    unsigned int index;
    int flag;
    ChildRecord *child;

    parent = object;
    index = 0;
    cursor = parent->children;
    do {
        if (*cursor != 0) {
            flag = battle_actor_is_side_one(parent);
            battle_pose_advance_script(&(*cursor)->state,
                         parent->field48, parent->field4C,
                         flag, battle_actor_has_flag_10(parent));
        }
        index++;
        cursor++;
    } while (index < 3);

    /* The status children at actor +0x18 and +0x1C use their own handle scripts. */
    child = parent->extra18;
    if (child != 0) {
        battle_pose_advance_script(&child->state,
                     parent->field48, parent->field4C, 0, 0);
    }
    child = parent->extra1C;
    if (child != 0) {
        battle_pose_advance_script(&child->state,
                     parent->field48, parent->field4C, 0, 0);
    }
}

/* === Live pose script playback === */

/*
 * Advance one update of state. A positive signed wait defers command fetching. Otherwise keep
 * decoding until a command sets a positive wait. Apply all 16 signed deltas and subtract 2 from
 * the wait even on a call that fetched nothing. A script must eventually yield a positive
 * delay.
 */
void battle_pose_advance_script(Func001F1218State *state, int primary_class, int secondary_class, int side_one, int has_flag_10)
{
    u8 byte0, byte1, byte2;
    int position;
    int code;
    u32 randomFirst;
    u32 randomPart;
    s16 selection;
    int index;
    int value;
    int classValue;
    int sum;
    ChildView *positionChild;
    void *recipient;
    ChildView *child;
    ChildOwner *parent;
    unsigned int i;
    u8 *cursor;

    if (state->field08 <= 0) {
        do {
            u16 next = (u16)state->field06 + 1;
            state->field06 = next;
            /*
             * Primary class 0x100 and either extra child use a handle directory. Other children
             * use the class pair with flag 10 before side_one.
             */
            if (primary_class == 0x100) {
                code = func_002050AC(state->field00, state->field04, (s16)next,
                                    &byte0, &byte1, &byte2);
            } else {
                child = state->field4C;
                parent = child->owner;
                if (parent->first == child ||
                    parent->second == child) {
                    code = func_002050AC(state->field00, state->field04, (s16)next,
                                        &byte0, &byte1, &byte2);
                } else {
                    code = func_00204F34(primary_class, secondary_class, has_flag_10, side_one,
                                        state->field04, state->field06,
                                        &byte0, &byte1, &byte2);
                }
            }
            /* Dispatch only the low opcode byte. Operands arrive in byte0, byte1 and byte2. */
            switch (code & 0xFF) {
            /*
             * Use an eight bit pose and a delay. A zero delay continues decoding immediately.
             */
            case 1: {
                int first = byte0;
                int second = byte1;
                state->field0A = first;
                state->field08 = second;
                break;
            }
            /* The wide pose is byte0 + 256 * byte1. The third byte supplies the delay. */
            case 21: {
                int first = byte0 + (byte1 << 8);
                int second = byte2;
                state->field0A = first;
                state->field08 = second;
                break;
            }
            /* Wait without changing the pose. */
            case 3:
                state->field08 = byte0;
                break;
            /*
             * Return to a saved selector and command, or start a fresh mode dependent selector
             * if the call stack is empty.
             */
            case 0:
                if (state->field46) {
                    --state->field46;
                    state->field04 = state->field32[state->field46];
                    state->field06 = state->field36[state->field46];
                } else {
                    /*
                     * Repeat the zero request rules from func_001F0E64, including the bank
                     * offset.
                     */
                    selection = 0;
                    if (state->field48 & 2) {
                        randomFirst = rand();
                        randomPart = rand();
                        selection = (((randomFirst << 18) & 0x0C000000) |
                                (randomPart << 15) | (u32)rand()) % 5;
                    }
                    if (state->field48 & 1) selection += 50;
                    state->field04 = selection;
                    state->field06 = -1;
                    state->field08 = 0;
                    state->field10 = 0;
                    state->field0E = 0;
                    state->field0C = 0;
                    state->field46 = 0;
                    state->field47 = 0;
                    func_0002CD70(state->field12, 255, 16);
                    bzero(state->field22, 16);
                }
                break;
            /* Requests 17 and 19 index the sound table directly with 256 * byte0 + byte1. */
            case 17:
                func_00208DC8(&D_800EB240,
                             ((const u16 *)(u32)&D_801CF3F0)[(byte0 << 8) + byte1]);
                break;
            case 19:
                func_00208DC8(&D_800EB290,
                             ((const u16 *)(u32)&D_801CF3F0)[(byte0 << 8) + byte1]);
                break;
            /*
             * Requests 18 and 20 use projected X on the match and default channels
             * respectively.
             */
            case 18:
            case 20:
                positionChild = state->field4C;
                if (positionChild) {
                    func_0020C4B8(positionChild->pos[0],
                                 positionChild->pos[1],
                                 positionChild->pos[2], &position, 0);
                    /*
                     * Selectors 29 and 30 replace the sound index by secondary class first,
                     * then body code.
                     */
                    if ((u32)((u16)state->field04 - 29) < 2) {
                        byte0 = 0;
                        if (secondary_class == 0x33) byte1 = 6;
                        else if (secondary_class == 0x2F) byte1 = 11;
                        else if ((u32)(secondary_class - 0x4E) < 3) byte1 = 10;
                        else if ((u32)(secondary_class - 0x38) < 13) byte1 = 8;
                        else {
                            switch (class_get_body_code(primary_class & 255, secondary_class & 255) & 255) {
                            case 0:
                            case 1:
                            case 4:
                                /*
                                 * For body codes 0, 1 and 4, use the owner's gender byte at
                                 * character +0x14. The side's squad index selects a 56 byte
                                 * player or 52 byte scenario stride.
                                 */
                                if (battle_actor_is_side_zero(((ChildView *)state->field4C)->owner))
                                    classValue = g_battle_side0_source.squad_index < 30;
                                else classValue = g_battle_side1_source.squad_index < 30;
                                if (classValue)
                                    classValue = D_80193BD4[((BattleRosterRecord *)((ChildView *)state->field4C)->owner)->member_index * 56];
                                else
                                    classValue = D_80195574[((BattleRosterRecord *)((ChildView *)state->field4C)->owner)->member_index * 52];
                                if (classValue == 0) byte1 = 4;
                                else byte1 = 5;
                                break;
                            case 2:
                                byte1 = 9;
                                break;
                            default:
                                byte1 = 7;
                                break;
                            }
                        }
                    }
                    index = (byte0 << 8) + byte1;
                    /*
                     * IDs 0x24E through 0x2F8 have three X regions split at 106 and 213. Other
                     * IDs use two regions split at 160.
                     */
                    if ((u32)(index - 0x24E) < 0xAB) {
                        recipient = (code & 255) == 18 ? &D_800EB240 : &D_800EB290;
                        if (position >= 213) value = ((const u16 *)(u32)&D_801CF3F0)[index];
                        else if (position < 106) value = D_801CF3F4[index];
                        else value = ((const u16 *)(u32)&D_801CF3F2)[index];
                    } else {
                        recipient = (code & 255) == 18 ? &D_800EB240 : &D_800EB290;
                        if (position < 160) value = ((const u16 *)(u32)&D_801CEF10)[index * 2];
                        else value = ((const u16 *)(u32)&D_801CEF12)[index * 2];
                    }
                } else {
                    /*
                     * Without a position child, use the first entry of the pair
                     * unconditionally.
                     */
                    index = (byte0 << 8) + byte1;
                    recipient = (code & 255) == 18 ? &D_800EB240 : &D_800EB290;
                    /* Use the second pair as the anchor to keep KMC from merging the two loads. */
                    value = ((const u16 (*)[2])((u32)&D_801CEF14 - sizeof(u16[2])))[index][0];
                }
                func_00208DC8(recipient, value);
                break;
            /* Subtract signed displacements from Z and Y. */
            case 2: {
                u8 first = byte0;
                u8 second = byte1;
                state->field10 -= (s8)first;
                state->field0E -= (s8)second;
                break;
            }
            /* This form subtracts from Z but adds to Y and X. All three operands are signed. */
            case 12: {
                u8 first = byte0;
                u8 second = byte1;
                u8 third = byte2;
                state->field10 -= (s8)first;
                state->field0E += (s8)second;
                state->field0C += (s8)third;
                break;
            }
            /*
             * Set a value at +0x12 or a delta at +0x22. Index 0xFF fills all 16 entries. Other
             * indices are used directly.
             */
            case 13:
                if (byte0 == 255) func_0002CD70(state->field12, byte1, 16);
                else state->field12[byte0] = byte1;
                break;
            case 16:
                if (byte0 == 255) func_0002CD70(state->field22, byte1, 16);
                else state->field22[byte0] = byte1;
                break;
            /*
             * Push selector and index as bytes on the four entry call stack, then fall through
             * to the selector switch. Neither stack has a depth guard.
             */
            case 15:
                state->field32[state->field46] = state->field04;
                state->field36[state->field46] = state->field06;
                ++state->field46;
            /* Switch at index -1 without resetting offsets, per part values or loop depth. */
            case 5: {
                int first = byte0;
                state->field06 = -1;
                state->field04 = first;
                break;
            }
            /*
             * Repeat a jump to byte0 a total of byte1 times. A new site with count zero
             * continues sequentially. On revisiting the top site, pop when its remaining count
             * reaches zero.
             */
            case 14:
                cursor = (u8 *)state + state->field47;
                /*
                 * cursor uses the depth, so +0x39, +0x3D and +0x41 read the last pushed
                 * selector, command and count at depth minus one.
                 */
                if (state->field47 && cursor[0x39] == state->field04 &&
                    cursor[0x3D] == state->field06) {
                    if (--cursor[0x41] == 0) {
                        --state->field47;
                        break;
                    }
                } else {
                    if (!byte1) break;
                    state->field3A[state->field47] = state->field04;
                    state->field3E[state->field47] = state->field06;
                    state->field42[state->field47] = byte1;
                    ++state->field47;
                }
            /*
             * An active loop falls through to this jump. The next fetch adds one to the index.
             */
            case 4:
                state->field06 = byte0 - 1;
                break;
            }
        } while (state->field08 <= 0);
    }
    /* Update even on waiting calls. Saturate each value plus its signed delta to [0, 255]. */
    i = 0;
    do {
        cursor = (u8 *)state + i;
        sum = cursor[0x12] + (s8)cursor[0x22];
        if (sum < 0) cursor[0x12] = 0;
        else if (sum >= 256) cursor[0x12] = 255;
        else cursor[0x12] = sum;
        ++i;
    } while (i < 16);
    /* A newly read wait of 3 leaves 1 now and -1 after the next call. */
    state->field08 -= 2;
}

/* === Pose duration and timing markers === */

/*
 * Measure the actor's class script by mutating state. Stop at a signed selector divisible by
 * 50. Return the sum of the delays divided by two with integer truncation. Optional out
 * receives command 11 marker times followed by -1. battle_evaluate_playback_length passes a
 * copy to preserve the live state.
 */
int func_001F197C(void *object, Func001F197CState *state, int *out)
{
    u8 byte0, byte1, byte2;
    int count;
    int total;
    int mode;
    u8 *cursor;

    count = 0;
    total = 0;
    if (out) *out = 0;
    /* Selectors 0 and 50 already satisfy the stop condition. No commands run for them. */
    if ((s16)((s16)state->field04 % 50) != 0) {
        do {
            ++state->field06;
            mode = battle_actor_has_flag_10(object);
            switch (func_00204F34(((BattleRosterRecord *)object)->primary_class_id.word,
                                  ((BattleRosterRecord *)object)->secondary_class_id.word, mode,
                                  battle_actor_is_side_one(object), (s16)state->field04,
                                  state->field06, &byte0, &byte1, &byte2) & 255) {
            /*
             * Accumulate raw waits across poses and delays. Two odd delays can contribute a
             * full extra unit compared with dividing them separately.
             */
            case 1:
                total += byte1;
                state->field0A = byte0;
                break;
            case 21:
                total += byte2;
                state->field0A = byte0 + (byte1 << 8);
                break;
            /*
             * A live jump would revisit a command. Measurement ends instead by selecting zero.
             */
            case 4:
                state->field04 = 0;
                state->field06 = -1;
                break;
            /*
             * A measured switch resets offsets, depths, values and deltas. Live case 5 only
             * changes the selector and command index.
             */
            case 5: {
                u8 first = byte0;
                state->field06 = -1;
                state->field08 = 0;
                state->field10 = 0;
                state->field0E = 0;
                state->field0C = 0;
                state->field46 = 0;
                state->field47 = 0;
                state->field04 = first;
                func_0002CD70(state->field12, 255, 16);
                bzero(state->field22, 16);
                break;
            }
            case 3:
                total += byte0;
                break;
            /* Record elapsed time so far without consuming any delay. The caller sizes out. */
            case 11:
                if (out) {
                    out[count] = total / 2;
                    ++count;
                }
                break;
            case 0:
                if (state->field46) {
                    --state->field46;
                    /*
                     * Both fields read the saved selector at +0x32 here. Playback restores the
                     * index from +0x36 instead.
                     */
                    state->field04 = state->field32[state->field46];
                    state->field06 = state->field32[state->field46];
                } else {
                    state->field06 = -1;
                    /*
                     * With no pending call, truncate to a multiple of the 50 selector bank
                     * width.
                     */
                    state->field04 = (s16)((s16)state->field04 / 50) * 50;
                }
                break;
            /* A call saves both bytes and switches without the reset performed by case 5. */
            case 15: {
                u8 first;
                state->field32[state->field46] = state->field04;
                state->field36[state->field46] = state->field06;
                ++state->field46;
                first = byte0;
                state->field06 = -1;
                state->field04 = first;
                break;
            }
            /* Counted loops still revisit their target, unlike the unconditional jump above. */
            case 14:
                cursor = (u8 *)state + state->field47;
                if (state->field47 && cursor[0x39] == (s16)state->field04 &&
                    cursor[0x3D] == state->field06) {
                    if (--cursor[0x41] == 0) {
                        --state->field47;
                        break;
                    }
                } else {
                    if (!byte1) break;
                    state->field3A[state->field47] = state->field04;
                    state->field3E[state->field47] = state->field06;
                    state->field42[state->field47] = byte1;
                    ++state->field47;
                }
                state->field06 = byte0 - 1;
                break;
            }
        } while ((s16)((s16)state->field04 % 50) != 0);
    }
    if (out) {
        /* Even without markers a supplied output needs two entries for 0 and -1. */
        if (count == 0) {
            *out = 0;
            count = 1;
        }
        out[count] = -1;
    }
    return total / 2;
}

/* === Environment and roster preparation === */

/* Copy environment XYZ to both reference points and set their weights to 255 and 0. */
void func_001F1D5C(void) {
    s32 v;
    D_801D0838 = battle_scene_get_pose_point_x(D_801CEAB0);
    D_801D0734 = battle_scene_get_pose_point_y(D_801CEAB0);
    v = battle_scene_get_pose_point_z(D_801CEAB0);
    D_801D0768 = D_801D06F0 = D_801D0838;
    D_801D0718 = D_801D0740 = D_801D0734;
    D_801D070C = v;
    D_801D0814 = D_801D0764 = v;
    D_801D071C = 0xFF;
    D_801D0820 = 0;
}

/* Recompute the two view angles from the current endpoints and zero the third angle. */
void func_001F1E18(void)
{
    float dx = D_801D0720 - D_801D0730;
    float dy = D_801D072C - D_801D083C;
    float dz = D_801D0704 - D_801D0700;

    D_801CE8F4 = 0.0f;
    D_801CE8EC = func_0002d3e0(__builtin_sqrtf(dy * dy + dx * dx), dz) * 180.0f / D_801CFDA0 + D_801CFDA8;
    D_801CE8F0 = func_0002d3e0(dx, dz) * 180.0f / D_801CFDA0;
}

/* Restore view defaults, reference points, weights and the environment's child alpha. */
void func_001F1F20(void)
{
    float dx, dy, dz;
    s32 position;
    D_801CE8F4 = 0.0f;
    D_801D0720 = D_801CE8CC;
    D_801D072C = D_801CE8D0;
    D_801D0704 = D_801CE8D4;
    D_801D0730 = D_801CE8D8;
    D_801D083C = D_801CE8DC;
    D_801D0700 = D_801CE8E0;
    D_801D06FC = D_801CE8E4;
    D_801D0710 = D_801CE8E8;
    dx = D_801D0720 - D_801D0730;
    dy = D_801D072C - D_801D083C;
    dz = D_801D0704 - D_801D0700;
    D_801CE8EC = func_0002d3e0(__builtin_sqrtf(dy * dy + dx * dx), dz) * 180.0f / D_801CFDB0 + D_801CFDB8;
    D_801CE8F0 = func_0002d3e0(dx, dz) * 180.0f / D_801CFDB0;
    D_801D0838 = battle_scene_get_pose_point_x(D_801CEAB0);
    D_801D0734 = battle_scene_get_pose_point_y(D_801CEAB0);
    position = battle_scene_get_pose_point_z(D_801CEAB0);
    D_801D0768 = D_801D06F0 = D_801D0838;
    D_801D0718 = D_801D0740 = D_801D0734;
    D_801D070C = position;
    D_801D0814 = D_801D0764 = position;
    D_801D071C = 0xFF;
    D_801D0820 = 0;
    D_801CE8FC = battle_scene_get_secondary_child_alpha(D_801CEAB0);
}

/*
 * Prepare an existing scene without allocating a new context. Cache the side zero tactic, reset
 * the view and three stream words, then pass selector to the roster builder. Nonzero permits
 * zero HP character rows.
 */
void battle_scene_prepare_roster(int selector)
{
    BattleSceneContext *scene = g_battle_scene_context;
    BattleCommandStream *state;

    /* Read the squad tactic at +0x17 with stride 25 and widen it into scene +0x1C0. */
    *(int *)&scene->field_01B4[0xC] = D_80197207[g_battle_side0_source.squad_index * 25];
    func_001F1F20();

    state = g_battle_command_stream;
    state->word_00 = 0;
    state->elapsed = 0;
    state->time = 0;
    battle_roster_build_scene_actors(selector);
}

/* === Attack option availability and cursor === */

/*
 * Return option i only if its event flag and availability bit i are both set. Otherwise return
 * null. Callers supply a table index from 0 through 5.
 */
inline Opt1F *battle_get_enabled_attack_option(s32 i) {
    /*
     * battle_build_command_stream tests the option index here but clears the bit named by
     * descriptor byte 0. Keep those indices aligned when editing the table.
     */
    if (event_flag_test(D_801CE900.options[i].flag) && ((D_801939CC >> i) & 1)) {
        return &D_801CE900.options[i];
    }
    return 0;
}

/* Count the six options that pass both checks. The result is the visible list length. */
inline s32 battle_count_enabled_attack_options(void) {
    s32 n = 0;
    u32 i;
    for (i = 0; i < 6; i++) {
        n += battle_get_enabled_attack_option(i) != 0;
    }
    return n;
}

/* Draw enabled names in table order and place the cursor by visible row. */
void battle_draw_attack_option_list(Panel *panel, s32 slot) {
    PanelContent unit;
    u32 i;
    s32 x;
    s32 y;
    Opt1F *option;
    func_000523b4(((s16 *)&panel->field18)[slot]);
    x = panel->field2C + 0x16;
    y = panel->field30 + 5;
    for (i = 0; i < 6; i++) {
        option = battle_get_enabled_attack_option(i);
        if (option != 0) {
            /*
             * Descriptor byte 2 selects the attack name. Skipped entries use no vertical space.
             */
            func_0004ef34(attack_get_name((unsigned char)(D_801CE900.options[i].unk0[2])), x, y);
            y += 0xE;
        }
    }
    /* field22 counts displayed rows, so the cursor advances 14 units per enabled entry. */
    panel_draw_selection_cursor(panel->field2C, (s8)panel->field22 * 0xE + panel->field30 + 8);
    bzero(&unit, sizeof(unit));
    unit.key = 0x20000;
    func_00052ae8(panel, &unit);
}

/*
 * Repeat the event and mask test for panel sizing. Keep this in sync with
 * battle_get_enabled_attack_option so the count matches the drawn rows.
 */
static inline Opt1F *enabled_option(s32 index)
{
    if (event_flag_test(D_801CE900.options[index].flag) && ((D_801939CC >> index) & 1))
        return &D_801CE900.options[index];
    return 0;
}

/*
 * Create and return a panel for the enabled options with the cursor at row zero. Pass the
 * caller's bounds through, add flag 0x1000 to kind and allocate cleared content.
 */
Panel *battle_create_attack_option_panel(int kind, int x0, int y0, int x1, int y1)
{
    unsigned int index;
    int count = 0;
    int left;
    Panel *panel;

    for (index = 0; index < 6; index++)
        count += enabled_option(index) != 0;
    /* For n options the top is (240 - 14 * n) / 2. Add ten units below the n rows. */
    left = 99;
    panel = func_00051eb0(kind | 0x1000, 8, battle_draw_attack_option_list, x0, y0, x1, y1,
                          left, (240 - count * 14) / 2, 220, (240 - count * 14) / 2 + count * 14 + 10);
    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(panel->content, sizeof(PanelContent));
    panel->field22 = 0;
    return panel;
}

/*
 * Move the cursor at +0x22 within the visible list without wrapping. Test 0x800 first and 0x400
 * second. Each successful step requests sound 2, so both inputs can move the cursor twice in
 * one call.
 */
void battle_move_attack_option_cursor(u8 *o) {
    s32 n = battle_count_enabled_attack_options();
    if (D_800E8700 & 0x800) {
        if ((s8)o[0x22] > 0) {
            o[0x22]--;
            func_00208DC8(D_800EB1F0, 2);
        }
    }
    if (D_800E8700 & 0x400) {
        if ((s8)o[0x22] + 1 < n) {
            o[0x22]++;
            func_00208DC8(D_800EB1F0, 2);
        }
    }
}

/* === Attack labels and battle messages === */

/* Draw the attack label selected by name and color it by effective element. */
void func_001F265C(Panel *panel, int slot)
{
    int x = panel->field2C, y = panel->field30;
    int attack;
    u8 palette;
    Size1F *frame;
    /*
     * The first equal name among IDs 1 through 158 wins. A miss leaves ID 159 for the label
     * lookup and uses palette 8. Matched attacks use four empty equipment slots.
     */
    for (attack = 1; attack < 159; attack++) {
        if (strcmp_0002c9e0((const unsigned char *)g_attack_table[attack].name,
                          (const unsigned char *)panel->content->rows[0]) == 0) break;
    }
    palette = attack < 159 ? attack_get_effective_element((u8)attack, 0, 0, 0, 0) : 8;
    /* KMC barrier: preserves palette vs attack register allocation. */
    do {
        /*
         * Elements 0 through 7 keep their indices. Fold 9 and 13 to 1, 10 and 14 to 2, 11 to 3
         * and 12 to 4. All others use 8.
         */
        switch (palette) {
        case 0: case 1: case 2: case 3:
        case 4: case 5: case 6: case 7:
            break;
        case 11: palette = 3; break;
        case 12: palette = 4; break;
        case 9: case 13: palette = 1; break;
        case 10: case 14: palette = 2; break;
        default: palette = 8; break;
        }
    } while (0);
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_80186BD0);
    frame = battle_scene_get_cached_resource(0x3950C4);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xED000000, 0x004FC3BC);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
    COMBAT_DRAW_PAIR(0xE2001E01, 0);
    func_001F8DDC(frame, 0, 0, 7, frame->h, x - 7, y - 4);
    func_001F8DDC(frame, 17, 0, 8, frame->h, x + 90, y - 4);
    COMBAT_DRAW_PAIR(0xFD180000 | ((func_00201E9C(frame->unk0[3], frame->w) - 1) & 0xFFF),
                     (u32)(frame + 1));
    COMBAT_DRAW_PAIR(0xF5180400, 0x07000030);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF4020000, 0x0703C000 | COMBAT_DRAW_FIELD((frame->h - 1) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5180400, 0x30);
    COMBAT_DRAW_PAIR(0xF2020000, 0x3C000 | COMBAT_DRAW_FIELD((frame->h - 1) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD((x + 90) * 4, 12, 12) |
                     COMBAT_DRAW_FIELD(((y - 4) + frame->h) * 4, 0, 12),
                     COMBAT_DRAW_FIELD(x * 4, 12, 12) | COMBAT_DRAW_FIELD((y - 4) * 4, 0, 12));
    COMBAT_DRAW_PAIR(0xE1000000, 0x01000000);
    COMBAT_DRAW_PAIR(0xF1000000, 0x04000400);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
    COMBAT_DRAW_PAIR(0xE2001E01, 1);
    x = panel->field2C;
    y = panel->field30;
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    /* Each palette starts eight bytes after the previous one. */
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801D0830 + palette * 8));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001F913C((Size1F *)battle_scene_get_cached_attack_label(battle_get_attack_label_index(attack)), x, y + 1);
}

/*
 * If D_800E9C0A[5] is nonzero, replace only the requested attack name panel and copy text into
 * its content. A nonzero right selects the panel at (202, 210), zero selects (28, 131). Both
 * timers start at 45.
 */
void battle_show_attack_name_panel(void *text, s32 right) {
    if (D_800E9C0A[5] != 0) {
        if (right != 0) {
            signed char *buffer;
            Panel *panel;
            BattleSceneContext *scene;
            /*
             * Offsets within field_56C4 for this side are +0 for text, +0x80 for time and +0x84
             * for the panel pointer.
             */
            if (*(Panel **)&g_battle_scene_context->field_56C4[0x84] != 0) {
                panel_destroy(*(Panel **)&g_battle_scene_context->field_56C4[0x84]);
            }
            strcpy_0002c950(&g_battle_scene_context->field_56C4[0x0], text);
            buffer = (s8 *)&g_battle_scene_context->field_56C4[0x0];
            panel = panel_create(0x100, 11, func_001F265C, 202, 210, 296, 228);
            panel->content = resource_alloc(sizeof(PanelContent));
            bcopy(buffer, panel->content->text, strlen(buffer) + 1);
            panel->content->rows[0] = panel->content->text;
            panel->content->field5F0 = 4;
            panel->content->field5F5 = 1;
            panel->content->field5F1 = 0;
            panel->content->field5FC = 0;
            panel->content->field5FD = 0;
            panel->content->field5F2 = 0;
            panel->content->field5F3 = 8;
            panel->content->field5F4 = 1;
            panel->content->field5F6 = 15;
            panel->content->field5FE = 2;
            panel->content->field5F7 = 0;
            scene = g_battle_scene_context;
            panel->field18 = 0xFF;
            *(Panel **)&scene->field_56C4[0x84] = panel;
            scene->field_56C4[0x80] = 45;
            return;
        }
        {
        signed char *buffer;
        Panel *panel;
        BattleSceneContext *scene;
        /* The other panel has its own text at +0x40, timer at +0x81 and pointer at +0x88. */
        if (*(Panel **)&g_battle_scene_context->field_56C4[0x88] != 0) {
            panel_destroy(*(Panel **)&g_battle_scene_context->field_56C4[0x88]);
        }
        strcpy_0002c950(&g_battle_scene_context->field_56C4[0x40], text);
        buffer = (s8 *)&g_battle_scene_context->field_56C4[0x40];
        panel = panel_create(0x100, 11, func_001F265C, 28, 131, 122, 149);
        panel->content = resource_alloc(sizeof(PanelContent));
        bcopy(buffer, panel->content->text, strlen(buffer) + 1);
        panel->content->rows[0] = panel->content->text;
        panel->content->field5F0 = 4;
        panel->content->field5F5 = 1;
        panel->content->field5F1 = 0;
        panel->content->field5FC = 0;
        panel->content->field5FD = 0;
        panel->content->field5F2 = 0;
        panel->content->field5F3 = 8;
        panel->content->field5F4 = 1;
        panel->content->field5F6 = 15;
        panel->content->field5FE = 2;
        panel->content->field5F7 = 0;
        scene = g_battle_scene_context;
        panel->field18 = 0xFF;
        *(Panel **)&scene->field_56C4[0x88] = panel;
        scene->field_56C4[0x81] = 45;
        }
    }
}

/*
 * Replace the shared message panel and copy text into it. Use Y = 20 for zero and Y = 200 for
 * any other side value. Its 30 count timer is independent of both attack names.
 */
void battle_show_message(signed char *text, s32 side) {
    s32 y = 20;
    signed char *buffer;
    Panel *panel;
    BattleSceneContext *scene;
    if (side != 0) {
        y = 200;
    }
    if (g_battle_scene_context->message_panel != 0) {
        panel_destroy(g_battle_scene_context->message_panel);
    }
    strcpy_0002c950(&g_battle_scene_context->field_56C4[0x8C], (const u8 *)text);
    buffer = (s8 *)&g_battle_scene_context->field_56C4[0x8C];
    panel = panel_create(0x100, 8, battle_draw_centered_message, 25, y, 295, y + 18);
    panel->content = resource_alloc(sizeof(PanelContent));
    bcopy(buffer, panel->content->text, strlen(buffer) + 1);
    panel->content->rows[0] = panel->content->text;
    panel->content->field5F0 = 4;
    panel->content->field5F5 = 1;
    panel->content->field5F1 = 0;
    panel->content->field5FC = 0;
    panel->content->field5FD = 0;
    panel->content->field5F2 = 0;
    panel->content->field5F3 = 8;
    panel->content->field5F4 = 1;
    panel->content->field5F6 = 15;
    panel->content->field5FE = 2;
    panel->content->field5F7 = 0;
    scene = g_battle_scene_context;
    panel->field18 = 0xFF;
    scene->message_panel = panel;
    /* The update decrements a nonzero timer and destroys the panel on a later zero check. */
    scene->field_56C4[0x10C] = 30;
}

/* Show the class-change message with the actor's persistent name. */
void battle_show_class_change_message(BattleRosterRecord *actor, BattleRosterRecord *replacement_actor) {
    signed char message[64];
    u8 *character_name;
    s32 uses_army_roster;
    /*
     * Select the original member's name by side and squad source. Squads below 30 use the
     * army's extended character rows.
     */
    if (battle_actor_is_side_zero(actor)) {
        s32 squad_source_index = g_battle_side0_source.squad_index;
        uses_army_roster = squad_source_index < 30;
    } else {
        s32 squad_source_index = g_battle_side1_source.squad_index;
        uses_army_roster = squad_source_index < 30;
    }
    if (uses_army_roster) {
        character_name = g_player_character_records[actor->member_index].record.name;
    } else {
        character_name = g_scenario_character_records[actor->member_index].name;
    }
    /*
     * Use the replacement's low class bytes for the class name. The original actor's side zero
     * test places that message at Y = 200.
     */
    sprintf((char *)message, D_801CE890, character_name, class_get_name(replacement_actor->primary_class_id.bytes.low, replacement_actor->secondary_class_id.bytes.low));
    battle_show_message(message, battle_actor_is_side_zero(actor));
}

/* Show the fixed text D_801CE8A8 using a as the attack panel's right side selector. */
void func_001F3078(s32 a) {
    battle_show_attack_name_panel(D_801CE8A8, a);
}

/* === Scene startup and saved player data === */

/*
 * Choose the environment, load shared art and create a cleared scene with an embedded command
 * stream. Save selected player data for the flagged paths, initialize the roster and effects,
 * then dispatch state selector 2.
 */
void battle_scene_init(s32 unused)
{
    u8 *snapshot;
    s32 character_byte_offset;
    s32 index;
    u16 *halfword_cursor;
    BattleSceneContext *owner;
    BattleCommandStream *state;

    D_801CEAB0 = D_80196AED;
    /*
     * Clash mask 0x08 sets hour 0x18, terrain 1 and environment 0x31. A nonzero session
     * halfword alone forces only terrain 1.
     */
    if (battle_get_clash_flag_08() != 0) {
        D_801976DA = 0x18;
        D_801976D9 = 1;
        D_801CEAB0 = 0x31;
    }
    if (battle_get_session_flags() != 0) {
        D_801976D9 = 1;
    }

    battle_art_load_scene_tables();
    g_battle_scene_context = resource_alloc(sizeof(*g_battle_scene_context));
    bzero(g_battle_scene_context, sizeof(*g_battle_scene_context));
    /*
     * The stream aliases scene +0x57E0. Setting +0x6084 allows petrified character templates
     * through the roster builder's status check.
     */
    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;
    g_battle_scene_context->field_6084 = 1;

    /*
     * Keep this condition paired with teardown. The 0x298 bytes cover the full player soldier
     * pool, 100 HP halfwords and 100 status bytes. Experience and alignment lie outside this
     * snapshot.
     */
    if ((battle_get_clash_flag_08() != 0) || (battle_get_session_flags() != 0)) {
        snapshot = resource_alloc(0x298);
        /*
         * memcpy_aligned takes its destination first. The pool occupies bytes 0 through 0x16B.
         */
        memcpy_aligned(snapshot, &g_player_soldier_pool, 0x16C);
        index = 0;
        character_byte_offset = 0;
        halfword_cursor = (u16 *)snapshot;
        do {
            u8 *row = snapshot + index;

            index++;
            /*
             * HP starts at byte 0x16C and status at 0x234. Each iteration advances one 0x38
             * byte player row but only two bytes in the saved HP array.
             */
            halfword_cursor[0xB6] =
                *(u16 *)((u8 *)D_80193BD8 + character_byte_offset);
            row[0x234] =
                D_80193BF3[character_byte_offset];
            character_byte_offset += 0x38;
            halfword_cursor++;
        } while (index < 100);
        g_battle_scene_context->field_607C = (s32)snapshot;
    }

    func_00205220();
    func_00204F24();
    func_002057A0();
    func_00205760(2);
    func_001FFA8C();
    func_001FFAD0();
    func_001FB32C();

    owner = g_battle_scene_context;
    /* Reading through the descriptor here keeps KMC from holding the side
     * pointer across the calls before the formation setup. */
    *(s32 *)&owner->field_01B4[0xC] = D_80197207[g_battle_clash_descriptor.side0.squad_index * 25];
    func_001F1F20();

    state = g_battle_command_stream;
    state->word_00 = 0;
    state->elapsed = 0;
    state->time = 0;
    /* Selector zero requires current HP for ordinary characters as well as soldiers. */
    battle_roster_build_scene_actors(0);
    func_00200480();
    func_0025FBE0();
    battle_effect_init_pool();
    func_00201108();
    /* Initialize each side's formation data at its own offset within the stream. */
    func_00209774(0, &g_battle_command_stream->field_82F, g_battle_side0_source.squad_index);
    func_00209774(1, g_battle_command_stream->field_848, g_battle_side1_source.squad_index);
    battle_dispatch_state_selector(2);
}

/* === Action reset and scene teardown === */

/*
 * Apply the same sentinel, random selection and bank rules as func_001F0E64. Reset the command
 * state of an existing child without replacing its current pose index.
 */
static inline void set_selector(Func001F0E64Record *record, u32 incomingSelector)
{
    u32 selector = incomingSelector;

    /* Only the sentinel test narrows the incoming selector. */
    if ((unsigned char)selector == 0xFF) return;
    if (selector == 0 && (record->field_48 & 2)) {
        selector = random_selector_value();
    }
    if (record->field_48 & 1) selector += 50;
    /* The command index starts at -1. The current pose at +0x0A stays intact. */
    record->field_04 = selector;
    record->field_06 = -1;
    record->field_08 = 0;
    record->field_10 = 0;
    record->field_0E = 0;
    record->field_0C = 0;
    record->field_46 = 0;
    record->field_47 = 0;
    func_0002CD70(record->field_12, 0xFF, 16);
    bzero(record->field_22, 16);
}

/*
 * Restart actor actions, status poses and effects, then update the children once. The argument
 * is unused. Only missing rows and bit 0 skip the first pass. Bits 1 and 12 alone do not
 * prevent this reset.
 */
void battle_scene_reset_actor_actions(int unused)
{
    int slot, index;
    unsigned int i;
    D_801CE8C4 = 0;
    func_00023940(D_801CFDFC);
    for (slot = 0; slot < 20; slot++) {
        BattleRosterRecord *actor = battle_roster_lookup_actor(slot);
        if (battle_actor_is_absent_or_has_flag_0(actor)) continue;
        for (i = 0; i < 3; i++) {
            u8 *child = actor->primary_children[i];
            if (child)
                set_selector((Func001F0E64Record *)(child + 0x44), 0);
        }
        /*
         * Restore the byte count for the actor's current rank. This assignment omits the class
         * 33 peer bonus and the special zero limit used during roster construction.
         */
        actor->actions_used = 0;
        actor->action_limit = (u8)class_get_row_attack_count(actor->primary_class_id.bytes.low,
            actor->secondary_class_id.bytes.low, battle_formation_row_to_rank(actor->formation_row));
    }
    /* Reapply status priority across all slots, including slots skipped in the first pass. */
    for (index = 0; index < 20; index++)
        func_0020FC7C(battle_roster_lookup_actor(index));
    func_00200480();
    battle_effect_init_pool();
    func_00205760(2);
    func_0025FBE0();
    func_00205778(1);
    func_00207A70();
    func_0020F3D4();
}

/*
 * Release the first 16 resource pointers and ten pointers starting at scene +0x180. Clear only
 * the first 0xC0 bytes. The label cache at +0xC0 is separate from both groups.
 */
void battle_scene_release_cached_resources(void)
{
    u32 index;
    s32 offset;

    index = 0;
    offset = 0;
    do {
        resource_free(*(void **)((u8 *)g_battle_scene_context + offset));
        index++;
        offset += 0xC;
    } while (index < 0x10);

    index = 0;
    do {
        /* field_00CC + 0xB4 is immediately after the 16 label records of 12 bytes each. */
        resource_free(((void **)&g_battle_scene_context->field_00CC[0xB4])[index]);
        index++;
    } while (index < 0xA);

    bzero(g_battle_scene_context, 0xC0);
}

/*
 * If a scene exists, restore the saved pool and player fields when the current flags require
 * it. Release the shared tables, scene resources, panels, effect pool and context, then clear
 * the scene pointer.
 */
void battle_scene_teardown(void)
{
    u8 *snapshot;
    s32 index;
    s32 character_byte_offset;
    u16 *halfword_cursor;
    u8 value;
    u32 cleanup_index;
    s32 cleanup_offset;
    Panel *pointer;

    if (g_battle_scene_context != 0) {
        /*
         * This retests the live flags. It assumes the snapshot decision still matches startup.
         */
        if ((battle_get_clash_flag_08() != 0) || (battle_get_session_flags() != 0)) {
            snapshot = (u8 *)g_battle_scene_context->field_607C;
            memcpy_aligned(&g_player_soldier_pool, snapshot, 0x16C);

            index = 0;
            halfword_cursor = (u16 *)snapshot;
            /* Restore the per-character HP and status saved after the special-pool data. */
            character_byte_offset = 0;
            do {
                *(u16 *)((u8 *)D_80193BD8 + character_byte_offset) =
                    halfword_cursor[0xB6];
                value = *(u8 *)((u32)snapshot + index + 0x234);
                halfword_cursor++;
                index++;
                D_80193BF3[character_byte_offset] = value;
                character_byte_offset += 0x38;
            } while (index < 100);

            resource_free((void *)g_battle_scene_context->field_607C);
            g_battle_scene_context->field_607C = 0;
        }

        cleanup_index = 0;
        battle_art_free_scene_tables();
        cleanup_offset = 0;
        func_0025FC48();
        func_001FF108();

        do {
            resource_free(*(void **)((u8 *)g_battle_scene_context + cleanup_offset));
            cleanup_index++;
            cleanup_offset += 0xC;
        } while (cleanup_index < 0x10);

        cleanup_index = 0;
        do {
            resource_free(((void **)&g_battle_scene_context->field_00CC[0xB4])[cleanup_index]);
            cleanup_index++;
        } while (cleanup_index < 0xA);

        bzero(g_battle_scene_context, 0xC0);

        /* Destroy the two independent attack panels and the shared message panel if present. */
        pointer = *(Panel **)&g_battle_scene_context->field_56C4[0x84];
        if (pointer != 0) {
            panel_destroy(pointer);
        }
        pointer = *(Panel **)&g_battle_scene_context->field_56C4[0x88];
        if (pointer != 0) {
            panel_destroy(pointer);
        }
        pointer = (Panel *)g_battle_scene_context->message_panel;
        if (pointer != 0) {
            panel_destroy(pointer);
        }

        func_00205228();
        func_00204F2C();
        func_002057DC();
        battle_effect_free_pool();
        /*
         * The command stream points inside this allocation. Its global pointer is left
         * unchanged.
         */
        resource_free(g_battle_scene_context);
        g_battle_scene_context = 0;
    }
}

/* === Scene drawing and color helpers === */

/* Center the first text row in 270 units using (270 - width) / 2. */
void battle_draw_centered_message(Panel *panel, s32 slot) {
    u16 width = func_0004f3c8((s8 *)panel->content->rows[0]);
    s32 x = (270 - width) / 2;

    func_000523b4(((s16 *)&panel->field18)[slot]);
    func_0004ef34((s8 *)panel->content->rows[0], panel->field2C + x, panel->field30 + 1);
}

/* Visit all 256 primary slots and switch projection around mode 3 callbacks. */
void func_001F3790(void) {
    u32 i;
    for (i = 0; i < 0x100; i++) {
        u8 *o = ((u8 **)g_battle_scene_context->field_52C0)[i];
        if (o != 0) {
            if ((*(Draw1F *)((u8 *)(o) + (0))) != 0) {
                if (o[0x14] == 3) {
                    u16 norm;
                    CombatDrawCommand *g;
                    Draw1F fn;
                    { CombatDrawCommand *_g = g_display_list_cursor++; _g->first = ((unsigned int)(((unsigned int)(0xE7) & ((0x01 << (8)) - 1)) << (24))); _g->second = 0; };
                    func_000225d0(D_801969B0, -160.0f, 160.0f, -120.0f, 120.0f, 1.0f, 2000.0f, 1.0f);
                    /* The interior symbols keep KMC from carrying the light base around the loop. */
                    guTranslate(D_801969B0 + 1, D_801D0774[0].pos[0], D_801D0778, D_801D077C);
                    guScale(D_801969B0 + 2, D_801D078C, D_801D0790, D_801D0794);
                    func_00023018(D_801969B0 + 3, D_801D0780, D_801D0784, D_801D0788);
                    g_display_list_cursor[0].first = 0xDA380007;
                    g_display_list_cursor[0].second = (u32)&D_801969B0[0];
                    g_display_list_cursor[1].first = 0xDA380002;
                    g_display_list_cursor[1].second = (u32)&D_801969B0[1];
                    g_display_list_cursor[2].first = 0xDA380001;
                    g_display_list_cursor[2].second = (u32)&D_801969B0[2];
                    g_display_list_cursor[3].first = 0xDA380001;
                    g_display_list_cursor[3].second = (u32)&D_801969B0[3];
                    fn = (*(Draw1F *)((u8 *)(o) + (0)));
                    g_display_list_cursor++;
                    D_801969B0++;
                    g_display_list_cursor++;
                    D_801969B0++;
                    g_display_list_cursor++;
                    D_801969B0++;
                    g_display_list_cursor++;
                    D_801969B0++;
                    fn(o);
                    g = g_display_list_cursor++;
                    g->first = 0xD8380002;
                    g->second = 0x40;
                    func_000228d0(D_801969B0, &norm, D_801D0710, 4.0f / 3.0f, 1.0f, 4000.0f, 1.0f);
                    func_000210c0(D_801969B0 + 1, D_801D0720, D_801D072C, D_801D0704,
                             D_801D0730, D_801D083C, D_801D0700, 0.0f, 1.0f, 0.0f);
                    g = g_display_list_cursor++;
                    g->first = 0xDB0E0000;
                    g->second = norm;
                    g = g_display_list_cursor++;
                    g->first = 0xDA380007;
                    g->second = (u32)D_801969B0++;
                    g = g_display_list_cursor++;
                    g->first = 0xDA380005;
                    g->second = (u32)D_801969B0++;
                } else {
                    (*(Draw1F *)((u8 *)(o) + (0)))(o);
                }
            }
        }
    }
}

/* Blend two environment RGB triples using X + Z + 190 clamped to [0, 380]. */
void func_001F3AE8(s16 *position, float *red, float *green, float *blue)
{
    int first_component = position[0x1C / sizeof(s16)];
    int second_component = position[0x20 / sizeof(s16)];
    float height = second_component + first_component + 190;
    u8 *colors = D_801D06F4 + D_801CEAB0 * 6;
    float distance;

    if (height < 0.0f) height = 0.0f;
    else if (380.0f < height) height = 380.0f;
    distance = 380.0f - height;
    *red = distance * (colors[3] - (float)colors[0]) / 380.0f + colors[0];
    *green = distance * (colors[4] - (float)colors[1]) / 380.0f + colors[1];
    *blue = distance * (colors[5] - (float)colors[2]) / 380.0f + colors[2];
}

/* The first load word is staged before the preceding sync zero store. */
/* Combine the prepared line and tile fields into one command word. */
static __inline__ u32 merge_tile_line(u32 line, u32 tile) { line |= tile; return line; }

/* Set the tile 7 bits in the supplied end coordinate word. */
static __inline__ u32 tile7_end(u32 end) { end |= 0x07000000u; return end; }

/* Pack the low 12 bits of (width - 1) * scale at bit 12. */
static __inline__ u32 load_width_field(u32 width, int scale) { width--; width *= scale; width &= 0xFFF; width <<= 12; return width; }

/* Round width up to units of eight and pack nine bits at bit 9. */
static __inline__ u32 line_field(u32 width) { width += 7; width >>= 3; width &= 0x1FF; width <<= 9; return width; }

#define MATRIX_CURSOR D_801969B0
#define VERTEX_CURSOR D_80197178
#define PAIR COMBAT_DRAW_PAIR
#define ZERO_FORMAT_TILE_PAIR(a, b) { \
    CombatDrawCommand *offsetCommand = g_display_list_cursor++; \
    offsetCommand->first = (a); \
    offsetCommand->second = (b); \
}
#define WIDTH(p) func_00201E9C((p)->format, (p)->width)

/* KMC 2.7.2 counts these once-only scopes when weighting register references.
 * The selected five existing WIDTH producers retain the companion address in
 * the retail register without changing the calls or their values. Placement is
 * significant: scoping the zero-format tile-width producer changes scheduling. */
#define COMPANION_WIDTH(p) ({ u32 widthValue; do { widthValue = WIDTH(p); } while (0); widthValue; })

/* Draw visible pose parts in strips with optional companion imagery and XY offsets. */
int func_001F3C00(void *input, int setup, int mode,
                  DrawImage *optional, int xOffset, int yOffset)
{
    CombatPoseIndexedRecord decoded;
    float matrix[4][4];
    short interpolated[4];
    short interpolation[9];
    DrawBlend blend;
    int index;
    DrawObject *object;
    BattleRosterRecord *actor;
    DrawPose *pose;
    int poseId, firstId, secondId;
    int red, green, blue, factor;
    int variant;
    CombatDrawCommand *stateA, *stateB, *currentState;
    int remaining, left, top, flags, accumulated;
    u8 *image;
    DrawImage *header, *companion;
    int leftVertex, leftU, rightVertex, rightU, tileBytes;
    int bit10, bit8, alpha, stride, capacity, right;
    u8 saved;
    short u0, u1;
    int strip, row, colorMask;
    int nextAccumulated, nextNormalRow, nextRemaining;

    object = (DrawObject *)input;
    actor = object->actor;
    poseId = object->field4E;
    firstId = actor->primary_class_id.word;
    secondId = actor->secondary_class_id.word;
    pose = (DrawPose *)((u8 *)object + 0x44);
    variant = battle_actor_find_weapon(actor);
    currentState = 0;
    factor = actor->unknown98[0x13] * object->field34 / 255;
    if (factor == 0) return 0;
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    PAIR(0xE3000A01, 0x00100000);
    PAIR(0xE7000000, 0);
    if (setup) {
        func_00022e90(matrix, D_801CE8EC, D_801CE8F0, D_801CE8F4);
    } else {
        func_00022e90(matrix, 0.0f, 0.0f, 0.0f);
    }
    matrix[3][0] = object->field1C + object->field22 + pose->offset_x;
    matrix[3][1] = object->field1E + object->field24 + pose->offset_y;
    matrix[3][2] = object->field20 + object->field26 + pose->offset_z;
    guMtxF2L(matrix, MATRIX_CURSOR);
    PAIR(0xDA380000, (u32)MATRIX_CURSOR++);
    PAIR(0xDE000000, (u32)D_801CE930);
    if (object->field37) {
        interpolation[0] = object->field37;
        interpolation[1] = object->field38;
        interpolation[2] = object->field39;
        interpolation[3] = object->field3A;
        interpolation[5] = object->field3B;
        interpolation[6] = object->field3C;
        interpolation[7] = object->field3D;
        /* The group-2 interpolation interface leaves its unused slots unwritten. */
        func_0025FD90(object->field36, interpolation, interpolated);
        red = interpolated[0]; green = interpolated[1]; blue = interpolated[2];
    } else {
        red = D_80220E70;
        green = D_80220E72;
        blue = D_80220E74;
    }
    if (firstId == 0x100) colorMask = D_801D0828[4] & 0x40;
    else colorMask = D_801D0828[4] & 0x20;
    if (colorMask) {
        red = red * D_801D0828[0] / 255;
        green = green * D_801D0828[1] / 255;
        blue = blue * D_801D0828[2] / 255;
        factor = factor * D_801D0828[3] / 255;
    }
    blend.red = blend.green = blend.blue = 0.0f;
    PAIR(0xE200001C, 0x0C184240);
    if (optional) {
        int counter = g_battle_scene_context->field_6080;
        int width = WIDTH(optional);
        int end = WIDTH(optional) - 1;
        int maskWidth = func_00201D8C(optional->width);
        func_001FD56C((u8 *)optional + 8, 0x180, 0, optional->field02,
                       optional->format, width, optional->height, 0, 0, end,
                       optional->height - 1, 0, 0, 0, maskWidth,
                       func_00201D8C(optional->height), 0, 0);
        PAIR(0xF2000000 | COMBAT_DRAW_FIELD((-counter) % (optional->width * 4), 12, 12) |
             COMBAT_DRAW_FIELD((-counter) % (optional->height * 4), 0, 12),
             COMBAT_DRAW_FIELD(optional->width * 4 - counter % (optional->width * 4), 12, 12) |
             COMBAT_DRAW_FIELD(optional->height * 4 - counter % (optional->height * 4), 0, 12));
    }
    if (*(s32 *)&actor->unknown98[8]) {
        stateA = D_801CEA38;
        stateB = D_801CEA48;
        PAIR(0xFB000000, ((u32)(u8)object->field2E << 24) |
             ((u32)(u8)object->field30 << 16) | ((u32)(u8)object->field32 << 8) | (u8)object->field34);
    } else if ((mode == 0) & (optional == 0)) {
        stateA = D_801CEA58;
        stateB = D_801CEA68;
    } else if ((mode == 0) & (optional != 0)) {
        stateA = D_801CEA78;
        stateB = stateA;
    } else {
        float z, inverseZ, finalBlue;
        int zX, redOffset, greenOffset;
        u8 *colors;
        redOffset = red + object->field2E;
        greenOffset = green + object->field30;
        red = redOffset;
        green = greenOffset;
        blue += object->field32;
        zX = object->field1C;
        colors = D_801D06F4 + D_801CEAB0 * 6;
        z = object->field20 + zX + 190;
        if (z < 0.0f) z = 0.0f;
        else if (z > 380.0f) z = 380.0f;
        inverseZ = 380.0f - z;
        blend.red = inverseZ * ((float)colors[3] - (float)colors[0]) / 380.0f + (float)colors[0];
        blend.green = inverseZ * ((float)colors[4] - (float)colors[1]) / 380.0f + (float)colors[1];
        finalBlue = inverseZ * ((float)colors[5] - (float)colors[2]) / 380.0f + (float)colors[2];
        {
            float first = blend.red;
            PAIR(0xFB000000, (blend.blue = finalBlue, ((u32)first << 24) |
                 (((u32)blend.green & 255) << 16) | (((u32)blend.blue & 255) << 8) | 1));
        }
        PAIR(0xE200001C, 0x0C184240);
        stateA = D_801CEA88;
        stateB = D_801CEA98;
    }
    index = 0;
    while (1) {
        companion = 0;
        if (pose->items[index] != 0) {
        if (firstId == 0x100) {
            saved = func_00205794();
            if (!func_00205608(actor->body_resource_key, poseId, index, &decoded.record)) break;
            if (optional) {
                func_00205778(2);
                image = func_00206888(actor->body_resource_key, &decoded, actor->secondary_class_id.word, &blend.amount);
                func_00205760(saved & 255);
            } else {
                image = func_00206888(actor->body_resource_key, &decoded, actor->secondary_class_id.word, &blend.amount);
            }
        } else if (((ChildOwner *)actor)->first == (void *)object || ((ChildOwner *)actor)->second == (void *)object) {
            if (!func_00205608(object->field18, poseId, index, &decoded.record)) break;
            image = func_00206888(object->field18, &decoded, 0, &blend.amount);
        } else {
            bit10 = battle_actor_has_flag_10(actor);
            if (!func_00205484(firstId, secondId, bit10, battle_actor_is_side_one(actor), poseId, index, &decoded)) break;
            bit8 = battle_actor_is_side_one(actor);
            image = func_00206340(firstId, secondId, &decoded, bit8, battle_actor_has_flag_10(actor), variant, &blend.amount);
        }
        if (!image) { while (1) {} }
        alpha = factor * pose->items[index] / 255;
        if (!*(s32 *)&actor->unknown98[8]) {
            int nextRed, nextGreen, nextBlue;
            float currentRed, currentGreen, currentBlue;
            currentRed = blend.red;
            currentGreen = blend.green;
            currentBlue = blend.blue;
            if (!blend.amount) blend.amount = 1;
            nextRed = (float)(red * blend.amount) / (currentRed + (float)blend.amount);
            nextGreen = (float)(green * blend.amount) / (currentGreen + (float)blend.amount);
            nextBlue = (float)(blue * blend.amount) / (currentBlue + (float)blend.amount);
            /* In-range results retain the preceding component. */
            if (nextRed < 0) red = 0; else if (nextRed >= 256) red = 255;
            if (nextGreen < 0) green = 0; else if (nextGreen >= 256) green = 255;
            if (nextBlue < 0) blue = 0; else if (nextBlue >= 256) blue = 255;
        } else if (((image[2] == 4) & (mode == 0)) && (func_00205794() & 1)) {
            red = 255; green = 200; blue = 130;
        }
        PAIR(0xFA000000, ((u32)red << 24) | (((u32)green & 255) << 16) | (((u32)blue & 255) << 8) | (alpha & 255));
        header = (DrawImage *)image;
        stride = func_00201E38(header->format, header->width);
        if (((u16 *)header)[1] == 2) {
            /* Stage the actual height, byte extent, and resulting image address. */
            {
                int imageHeight = header->height;
                int payloadBytes = stride * imageHeight;
                companion = (DrawImage *)(image + 8 + payloadBytes);
            }
            capacity = 4096 / (int)(stride + func_00201E38(companion->format, companion->width));
            if (currentState != stateB) {
                currentState = stateB;
                PAIR(0xDE000000, (u32)currentState);
            }
        } else if (optional) {
            func_00201E08(optional->format, optional->width, optional->height);
            capacity = 2048 / stride;
            if (currentState != stateB) {
                currentState = stateB;
                PAIR(0xDE000000, (u32)currentState);
            }
        } else {
            capacity = 4096 / stride;
            if (currentState != stateA) {
                currentState = stateA;
                PAIR(0xDE000000, (u32)currentState);
            }
        }
        remaining = header->height;
        left = decoded.record.field_04 + xOffset;
        right = decoded.record.field_0C + decoded.record.field_04 + xOffset;
        top = yOffset - decoded.record.field_08;
        if (object->unknown00[0x15] & 1) {
            left = -right;
            right = -(decoded.record.field_04 + xOffset);
        }
        flags = object->unknown00[0x15] ^ (decoded.record.field_14 & 3);
        if (flags & 1) { u0 = decoded.record.field_0C - 1; u1 = 0; }
        else { u0 = 0; u1 = decoded.record.field_0C - 1; }
        if (class_get_unit_size(actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low) == 2) {
            decoded.record.field_18 *= D_801CFE00;
            decoded.record.field_1C *= D_801CFE00;
        }
        accumulated = 0;
        guScale(MATRIX_CURSOR, decoded.record.field_18, decoded.record.field_1C, 1.0f);
        strip = capacity;
        PAIR(0xDA380000, (u32)MATRIX_CURSOR++);
        if (remaining < strip) strip = remaining;
        row = 0;
        if (flags & 2) row = remaining - strip;
        leftVertex = (short)left;
        leftU = (short)u0;
        rightVertex = (short)(right - 1);
        rightU = (short)u1;
        tileBytes = capacity * stride;
next_row:
        {
            CombatDrawCommand *sizeCommand;
            u32 sizeWidth, sizeEnd;
            if (!(flags & 2)) {
                int y = top - accumulated;
                int nextY, bottomY;
                func_002103EC(VERTEX_CURSOR, leftVertex, (short)y, leftU, (short)row);
                func_002103EC(VERTEX_CURSOR + 1, rightVertex, (short)y, rightU, (short)row);
                nextY = y + 1;
                bottomY = (short)(nextY - strip);
                func_002103EC(VERTEX_CURSOR + 2, leftVertex, bottomY, leftU, (short)(row + strip - 1));
                func_002103EC(VERTEX_CURSOR + 3, rightVertex, bottomY, rightU, (short)(row + strip - 1));
            } else {
                int y = top - accumulated;
                int nextY, bottomY;
                func_002103EC(VERTEX_CURSOR, leftVertex, (short)y, leftU, (short)(row + strip - 1));
                func_002103EC(VERTEX_CURSOR + 1, rightVertex, (short)y, rightU, (short)(row + strip - 1));
                nextY = y + 1;
                bottomY = (short)(nextY - strip);
                func_002103EC(VERTEX_CURSOR + 2, leftVertex, bottomY, leftU, (short)row);
                func_002103EC(VERTEX_CURSOR + 3, rightVertex, bottomY, rightU, (short)row);
            }
            PAIR(0x01004008, (u32)VERTEX_CURSOR);
            VERTEX_CURSOR += 4;
            if ((companion == 0) & (optional == 0)) {
                int width = WIDTH(header);
                func_001FCB28(image + 8, header->field02, header->format, width, strip,
                               0, row, WIDTH(header) - 1, row + strip - 1, 0, 0, 0, 0, 0, 0, 0);
            } else {
                if (optional) {
                    u16 optionalEndBits;
                    PAIR(0xFD180000 | COMBAT_DRAW_FIELD(WIDTH(header) - 1, 0, 12), (u32)(image + 8));
                    PAIR(0xF5180000 | line_field(WIDTH(header) * 2), 0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 | COMBAT_DRAW_FIELD(row * 4, 0, 12),
                         0x07000000 | COMBAT_DRAW_FIELD((WIDTH(header) - 1) * 4, 12, 12) |
                             (optionalEndBits = COMBAT_DRAW_FIELD((row + strip - 1) * 4, 0, 12)));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5180000 | line_field(WIDTH(header) * 2), 0x01000000);
                    sizeCommand = g_display_list_cursor;
                    g_display_list_cursor = sizeCommand + 1;
                    sizeCommand->first = 0xF2000000 | COMBAT_DRAW_FIELD(row * 4, 0, 12);
                    sizeWidth = COMBAT_DRAW_FIELD((WIDTH(header) - 1) * 4, 12, 12);
                    sizeEnd = 0x01000000 | optionalEndBits;
                } else {
                    int rowField, endField, tileOffset;
                    /* This cache holds only the masked 12-bit end coordinate. */
                    u16 primaryEnd;
                    CombatDrawCommand *companionCommand;
                    CombatDrawCommand *companionSizeCommand;
                    u32 companionTile, companionSizeWord;
                    if (companion->format == 0) {
                        CombatDrawCommand *loadSync;
                        PAIR(0xFD880000 | COMBAT_DRAW_FIELD((COMPANION_WIDTH(companion) >> 1) - 1, 0, 12),
                             (u32)((u8 *)companion + 8));
                        ZERO_FORMAT_TILE_PAIR(COMBAT_DRAW_FIELD(((WIDTH(companion) >> 1) + 7) >> 3, 9, 9) | ({
                            u32 tileWord;
                            tileOffset = tileBytes / 8 & 511;
                            tileWord = 0xF5880000u;
                            loadSync = g_display_list_cursor;
                            tileWord = tileOffset | tileWord;
                            tileWord;
                        }), 0x07000000);
                        g_display_list_cursor = loadSync + 1;
                        loadSync->first = 0xE6000000;
                        /* KMC barrier: preserves rowField scheduling inside tile load packet. */
                        PAIR(({
                            u32 firstWord = 0xF4000000 | ({
                                do { rowField = row * 4 & 0xFFF; } while (0);
                                rowField;
                            });
                            loadSync->second = 0;
                            firstWord;
                        }), load_width_field(COMPANION_WIDTH(companion), 2) |
                            tile7_end((endField = (row + strip - 1) * 4 & 0xFFF)));
                        companionCommand = g_display_list_cursor;
                        g_display_list_cursor = companionCommand + 1;
                        companionCommand->first = 0xE7000000;
                        companionCommand->second = 0;
                        ++g_display_list_cursor;
                        {
                            u32 renderLineWord, renderTileBase;
                            companionTile = COMPANION_WIDTH(companion);
                            companionTile = ((companionTile >> 1) + 7) >> 3;
                            companionTile &= 511;
                            renderLineWord = companionTile << 9;
                            /* This stage preserves KMC scheduling of the tile-base reload. */
                            renderTileBase = tileBytes / 8 & 511;
                            companionTile = 0xF5800000u;
                            companionSizeCommand = g_display_list_cursor;
                            companionTile = renderTileBase | companionTile;
                            companionTile = merge_tile_line(renderLineWord, companionTile);
                        }
                    } else {
                        CombatDrawCommand *defaultSync;
                        PAIR(0xFD880000 | COMBAT_DRAW_FIELD(COMPANION_WIDTH(companion) - 1, 0, 12),
                             (u32)((u8 *)companion + 8));
                        PAIR(COMBAT_DRAW_FIELD((WIDTH(companion) + 7) >> 3, 9, 9) |
                                 (tileOffset = (tileBytes / 8 & 511) | 0xF5880000),
                             0x07000000);
                        defaultSync = g_display_list_cursor++;
                        defaultSync->first = 0xE6000000;
                        /* KMC barrier: preserves rowField scheduling inside tile load packet. */
                        PAIR(({
                            u32 firstWord = 0xF4000000 | ({
                                do { rowField = row * 4 & 0xFFF; } while (0);
                                rowField;
                            });
                            defaultSync->second = 0;
                            firstWord;
                        }), load_width_field(COMPANION_WIDTH(companion), 4) |
                            tile7_end((endField = (row + strip - 1) * 4 & 0xFFF)));
                        companionCommand = g_display_list_cursor;
                        g_display_list_cursor = companionCommand + 1;
                        companionCommand->first = 0xE7000000;
                        companionCommand->second = 0;
                        ++g_display_list_cursor;
                        companionTile = WIDTH(companion);
                        companionTile = ((companionTile + 7) >> 3) & 511;
                        companionTile <<= 9;
                        tileOffset = (tileBytes / 8 & 511) | 0xF5880000;
                        companionSizeCommand = g_display_list_cursor;
                        /* KMC barrier: preserves companionTile and strip register allocation priority. */
                        do { companionTile |= tileOffset; } while (0);
                    }
                    companionCommand[1].first = companionTile;
                    /* KMC barrier: keeps zero store ahead of command-cursor update. */
                    do { companionCommand[1].second = 0; } while (0);
                    g_display_list_cursor = companionSizeCommand + 1;
                    /* KMC barrier: preserves companionSizeCommand first-word scheduling. */
                    do {
                        companionSizeWord = 0xF2000000u;
                        companionSizeWord |= rowField;
                        companionSizeCommand->first = companionSizeWord;
                    } while (0);
                    rowField = row * 4;
                    companionSizeCommand->second = COMBAT_DRAW_FIELD((WIDTH(companion) - 1) * 4, 12, 12) | endField;
                    PAIR(0xFD100000 | COMBAT_DRAW_FIELD(WIDTH(header) - 1, 0, 12), (u32)(image + 8));
                    rowField &= 0xFFF;
                    PAIR(0xF5100000 | line_field(WIDTH(header) * 2), 0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 | rowField, load_width_field(WIDTH(header), 4) | tile7_end((primaryEnd = (row + strip - 1) * 4 & 0xFFF)));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5100000 | line_field(WIDTH(header) * 2), 0x01000000);
                    sizeCommand = g_display_list_cursor;
                    g_display_list_cursor = sizeCommand + 1;
                    /* The block keeps the primary size word in its scheduled slot. */
                    do { sizeCommand->first = (rowField |= 0xF2000000); } while (0);
                    sizeWidth = COMBAT_DRAW_FIELD((WIDTH(header) - 1) * 4, 12, 12);
                    sizeEnd = primaryEnd | 0x01000000;
                }
                sizeCommand->second = sizeWidth | sizeEnd;
            }
            PAIR(0x06000602, 0x00000406);
            nextAccumulated = accumulated - 1;
            accumulated = nextAccumulated + strip;
            if (!(flags & 2)) {
                nextNormalRow = row - 1;
                row = nextNormalRow + strip;
            } else {
                int next = row + 1;
                next -= strip;
                row = next < 0 ? 0 : next;
            }
            nextRemaining = remaining + 1;
            remaining = nextRemaining - strip;
            if (remaining < 2) goto rows_done;
            if (strip >= remaining) strip = remaining;
            goto next_row;
        }
rows_done:
        PAIR(0xD8380002, 0x40);
        }
        index++;
    }
    PAIR(0xD8380002, 0x40);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    PAIR(0xE3000A01, 0);
    PAIR(0xE7000000, 0);
    return 0;
}

/* Draw format 3 pose strips using the scrolling texture from resource 0x322172. */
static int func_001F5654(void *object)
{
    CombatPoseIndexedRecord decoded;
    float matrix[4][4];
    int index;
    BattleRosterRecord *actor;
    DrawPose *pose;
    int poseId, firstId, secondId, variant;
    u8 factor;
    int top, accumulated;
    u8 *image;
    DrawImage *header;
    int flip;
    int left, leftU, rightVertex, rightU;
    int bit10, bit8, capacity, strip, nextRow;
    int remaining, nextRemaining, nextAccumulated, nextNormalRow;
    int row, u0, u1, right;
    int x0, flags, alpha;
    DrawObject *drawObject;

    actor = ((DrawObject *)object)->actor;
    poseId = ((DrawObject *)object)->field4E;
    firstId = actor->primary_class_id.word;
    secondId = actor->secondary_class_id.word;
    variant = battle_actor_find_weapon(actor);
    factor = actor->unknown98[0x13] * ((DrawObject *)object)->field34 / 255;
    drawObject = object;
    object = (u8 *)object + 0x44;
    pose = (DrawPose *)object;
    if (factor == 0) {
        return 0;
    }
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    PAIR(0xE3000A01, 0x00100000);
    PAIR(0xE7000000, 0);
    func_00022e90(matrix, D_801CE8EC, D_801CE8F0, D_801CE8F4);
    index = 0;
    matrix[3][0] = drawObject->field1C + drawObject->field22 + drawObject->field50;
    matrix[3][1] = drawObject->field1E + drawObject->field24 + drawObject->field52;
    matrix[3][2] = drawObject->field20 + drawObject->field26 + drawObject->field54;
    guMtxF2L(matrix, MATRIX_CURSOR);
    PAIR(0xDA380000, (u32)MATRIX_CURSOR++);
    PAIR(0xDE000000, (u32)D_801CE980);
    PAIR(0xFD900000, (u32)battle_scene_get_cached_resource(0x00322172) + 8);

    PAIR(0xF59001F0, 0x07010040);
    PAIR(0xE6000000, 0);
    PAIR(0xF3000000, 0x0703F800);
    PAIR(0xE7000000, 0);
    PAIR(0xF58003F0, 0x01010040);
    PAIR(0xF2000000, 0x0103C03C);
    PAIR(0xF2000000 | COMBAT_DRAW_FIELD((0u - (g_battle_scene_context->field_6080 & 15)) << 2, 0, 12),
         0x01040000 | COMBAT_DRAW_FIELD((0u - ((g_battle_scene_context->field_6080 & 15) + 16)) << 2, 0, 12));
    while (1) {
        bit10 = battle_actor_has_flag_10(actor);
        if (!func_00205484(firstId, secondId, bit10, battle_actor_is_side_one(actor),
                           poseId, index, &decoded)) {
            break;
        }
        if (pose->items[index] != 0) {
            func_00205778(2);
            bit8 = battle_actor_is_side_one(actor);
            image = (u8 *)func_00206BE0(firstId, secondId, &decoded, bit8,
                                  battle_actor_has_flag_10(actor), variant, 0);
            func_00205760(2);
            header = (DrawImage *)image;
            capacity = 3840 / (int)func_00201E38(header->format, header->width);
            if (header->format != 3) {
                while (1) {}
            }
            alpha = factor * pose->items[index] / 255;
            PAIR(0xFA000000, 0x80FFFF00 | (alpha & 255));
            remaining = header->height;
            x0 = decoded.record.field_04;
            top = -decoded.record.field_08;
            right = decoded.record.field_0C + x0;
            flags = decoded.record.field_14;
            if (flags & 1) {
                u0 = decoded.record.field_0C - 1;
                u1 = 0;
            } else {
                u0 = 0;
                u1 = decoded.record.field_0C - 1;
            }
            if (class_get_unit_size(actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low) == 2) {
                decoded.record.field_18 *= D_801CFE08;
                decoded.record.field_1C *= D_801CFE08;
            }
            accumulated = 0;
            guScale(MATRIX_CURSOR, decoded.record.field_18, decoded.record.field_1C, 1.0f);
            PAIR(0xDA380000, (u32)MATRIX_CURSOR++);
            strip = capacity;
            if (remaining < strip) {
                strip = remaining;
            }
            if (!(flags & 2)) {
                row = 0;
            } else {
                row = remaining - strip;
            }
            flags &= 2;
            flip = flags;
            left = (short)x0;
            leftU = (short)u0;
            rightVertex = (short)(right - 1);
            rightU = (short)u1;
            /* Keep the full row coordinate separate from its narrowed vertex
               value, with one definition in each branch. The compiler's local
               allocation and shared corner-call tail depend on these lifetimes. */
            do {
                if (!flip) {
                    int y = top - accumulated;
                    int bottomY, nextY;
                    func_002103EC(VERTEX_CURSOR, left, (short)y, leftU, (short)row);
                    func_002103EC(VERTEX_CURSOR + 1, rightVertex, (short)y, rightU, (short)row);
                    nextY = y + 1;
                    bottomY = (short)(nextY - strip);

                    func_002103EC(VERTEX_CURSOR + 2, left, bottomY, leftU, (short)(row + strip - 1));
                    func_002103EC(VERTEX_CURSOR + 3, rightVertex, bottomY, rightU, (short)(row + strip - 1));
                } else {
                    int y = top - accumulated;
                    int bottomY, nextY;

                    func_002103EC(VERTEX_CURSOR, left, (short)y, leftU, (short)(row + strip - 1));
                    func_002103EC(VERTEX_CURSOR + 1, rightVertex, (short)y, rightU, (short)(row + strip - 1));
                    nextY = y + 1;
                    bottomY = (short)(nextY - strip);

                    func_002103EC(VERTEX_CURSOR + 2, left, bottomY, leftU, (short)row);
                    func_002103EC(VERTEX_CURSOR + 3, rightVertex, bottomY, rightU, (short)row);
                }

                PAIR(0x01004008, (u32)VERTEX_CURSOR);
                VERTEX_CURSOR += 4;
                PAIR(0xFD180000 | COMBAT_DRAW_FIELD(func_00201E9C(header->format, header->width) - 1, 0, 12),
                     (u32)(image + 8));
                PAIR(0xF5180000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0x07000000);
                PAIR(0xE6000000, 0);
                PAIR(0xF4000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                     0x07000000 | COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                         COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));
                PAIR(0xE7000000, 0);
                PAIR(0xF5180000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0);
                PAIR(0xF2000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                     COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                         COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));
                PAIR(0x06000602, 0x00000406);
                /* Named successors preserve the separate overlap updates;
                   folding strip - 1 across them changes current-toolchain output. */
                nextAccumulated = accumulated - 1;
                accumulated = nextAccumulated + strip;
                if (!flip) {
                    nextNormalRow = row - 1;
                    row = nextNormalRow + strip;
                } else {
                    nextRow = row + 1;
                    nextRow -= strip;
                    row = nextRow < 0 ? 0 : nextRow;
                }
                nextRemaining = remaining + 1;
                remaining = nextRemaining - strip;
                if (remaining < 2) {
                    break;
                }
                if (strip >= remaining) {
                    strip = remaining;
                }
            } while (1);
            PAIR(0xD8380002, 0x40);
        }
        index++;
    }
    PAIR(0xD8380002, 0x40);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    PAIR(0xE3000A01, 0);
    PAIR(0xE7000000, 0);
    return 0;
}

/* The range mask implements the same low-byte field for all inputs. */
#define PACK_RGB_BYTE(input, shift) ({ \
    u32 value = (input); \
    u32 mask = 255u; \
    int within = value <= mask; \
    mask |= -(u32)within; \
    (value << (shift)) & (mask << (shift)); \
})

/* Each destination already truncates the coordinate to its field width. */
#define RANGE_COORDINATE(input, bits) ({ \
    u32 coordinate = (input); \
    u32 fieldMask = (1u << (bits)) - 1u; \
    int within = (coordinate >> (bits)) == 0u; \
    fieldMask |= -(u32)within; \
    coordinate & fieldMask; \
})

/* The u16 half-width already fits this mask. Retaining the equivalent range
 * guard keeps x0 live until KMC combine removes the mask; without it the old
 * allocator reverses x0 and remaining-height registers. */
#define RANGE_COORDINATE_SHIFTED_SUM(input, offset, shift) ({ \
    u32 coordinate = (input); \
    u32 coordinateOffset = (offset); \
    u32 fieldMask = 65535u; \
    int within = (coordinate >> 16) == 0u; \
    fieldMask |= -(u32)within; \
    ((u32)(input) + (coordinateOffset & fieldMask)) << (shift); \
})

/* Draw pose strips with a secondary texture offset by the low byte of amount. */
int func_001F6098(DrawObject *object, DrawImage *secondary, int mode, int amount)
{
    CombatPoseIndexedRecord decoded;
    float matrix[4][4];
    short interpolated[4];
    short interpolation[9];
    DrawBlend blendState;
    int index;
    BattleRosterRecord *actor;
    DrawPose *pose;
    int poseId, firstId, secondId, variant;
    int red, green, blue;
    int factor, secondaryOffset;
    int zX;
    float z, inverseZ;
    float finalBlue;
    float currentRed, currentGreen, currentBlue;
    u8 *colors;
    int top, right, flags, accumulated;
    u8 *image;
    DrawImage *header;
    int left, leftU, rightVertex, rightU;
    int bit10, bit8, capacity, strip, nextRow;
    int remaining, nextRemaining, nextAccumulated, nextNormalRow;
    int row, u0, u1;
    int x0, alpha;
    int halfWidth, renderHalfWidth;

    actor = object->actor;
    poseId = object->field4E;
    firstId = actor->primary_class_id.word;
    secondId = actor->secondary_class_id.word;
    pose = (DrawPose *)((u8 *)object + 0x44);
    variant = battle_actor_find_weapon(actor);
    factor = actor->unknown98[0x13] * object->field34 / 255;
    if (factor == 0) {
        return 0;
    }
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    PAIR(0xE3000A01, 0x00100000);
    PAIR(0xE7000000, 0);
    func_00022e90(matrix, D_801CE8EC, D_801CE8F0, D_801CE8F4);
    matrix[3][0] = object->field1C + object->field22 + object->field50;
    matrix[3][1] = object->field1E + object->field24 + object->field52;
    matrix[3][2] = object->field20 + object->field26 + object->field54;
    guMtxF2L(matrix, MATRIX_CURSOR);
    PAIR(0xDA380000, (u32)MATRIX_CURSOR++);
    PAIR(0xDE000000, (u32)D_801CE980);
    if (mode == 0) {
        PAIR(0xFC629403, 0x1F0CFFFD);
    } else {
        PAIR(0xFC62E203, 0x1F0CAFFD);
    }
    if (object->field37) {
        interpolation[0] = object->field37;
        interpolation[1] = object->field38;
        interpolation[2] = object->field39;
        interpolation[3] = object->field3A;
        interpolation[5] = object->field3B;
        interpolation[6] = object->field3C;
        interpolation[7] = object->field3D;
        /* Group-2 placement interface; the two unused input slots stay unwritten. */
        func_0025FD90(object->field36, interpolation, interpolated);
        red = interpolated[0];
        green = interpolated[1];
        blue = interpolated[2];
    } else {
        red = D_80220E70;
        green = D_80220E72;
        blue = D_80220E74;
    }
    secondaryOffset = (u8)amount;
    secondaryOffset = func_00205230(object->field18, poseId) * secondaryOffset / 256;
    red += object->field2E;
    green += object->field30;
    blendState.red = blendState.green = blendState.blue = 0.0f;
    blue += object->field32;
    zX = object->field1C;
    colors = D_801D06F4 + D_801CEAB0 * 6;
    z = object->field20 + zX + 190;
    if (z < 0.0f) z = 0.0f;
    else if (z > 380.0f) z = 380.0f;
    inverseZ = 380.0f - z;
    blendState.red = inverseZ * ((float)colors[3] - (float)colors[0]) / 380.0f + (float)colors[0];
    blendState.green = inverseZ * ((float)colors[4] - (float)colors[1]) / 380.0f + (float)colors[1];
    finalBlue = inverseZ * ((float)colors[5] - (float)colors[2]) / 380.0f + (float)colors[2];
    {
        float first = blendState.red;
        PAIR(0xFB000000, (blendState.blue = finalBlue, ((u32)(u8)(u32)first << 24) | ((u32)(u8)(u32)blendState.green << 16) |
             ((u32)(u8)(u32)blendState.blue << 8) | 1));
    }
    index = 0;
    while (1) {
        bit10 = battle_actor_has_flag_10(actor);
        if (!func_00205484(firstId, secondId, bit10, battle_actor_is_side_one(actor),
                           poseId, index, &decoded)) {
            break;
        }
        if (pose->items[index] != 0) {
            func_00205778(2);
            bit8 = battle_actor_is_side_one(actor);
            image = (u8 *)func_00206BE0(firstId, secondId, &decoded, bit8,
                                  battle_actor_has_flag_10(actor), variant, &blendState.amount);
            func_00205760(2);
            alpha = factor * pose->items[index] / 255;
            currentRed = blendState.red;
            currentGreen = blendState.green;
            currentBlue = blendState.blue;
            if (blendState.amount == 0) blendState.amount = 1;
            {
                int nextRed = (float)(red * blendState.amount) / (currentRed + (float)blendState.amount);
                int nextGreen = (float)(green * blendState.amount) / (currentGreen + (float)blendState.amount);
                int nextBlue = (float)(blue * blendState.amount) / (currentBlue + (float)blendState.amount);
                /* In-range results retain the preceding component. */
                if (nextRed < 0) red = 0;
                else if (nextRed >= 256) red = 255;
                if (nextGreen < 0) green = 0;
                else if (nextGreen >= 256) green = 255;
                if (nextBlue < 0) blue = 0;
                else if (nextBlue >= 256) blue = 255;
            }
            PAIR(0xFA000000, ((u32)red << 24) | (((u32)green & 255) << 16) |
                 (((u32)blue & 255) << 8) | ((u32)alpha & 255));
            header = (DrawImage *)image;
            capacity = 2048 / (int)func_00201E38(header->format, header->width);
            if (header->format != 3) {
                while (1) {}
            }
            func_00201E38(secondary->format, secondary->width);
            remaining = header->height;
            x0 = decoded.record.field_04;
            top = -decoded.record.field_08;
            right = decoded.record.field_0C + x0;
            flags = decoded.record.field_14;
            if (flags & 1) {
                u0 = decoded.record.field_0C - 1;
                u1 = 0;
            } else {
                u0 = 0;
                u1 = decoded.record.field_0C - 1;
            }
            if (class_get_unit_size(actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low) == 2) {
                decoded.record.field_18 *= D_801CFE10;
                decoded.record.field_1C *= D_801CFE10;
            }
            accumulated = 0;
            guScale(MATRIX_CURSOR, decoded.record.field_18, decoded.record.field_1C, 1.0f);
            PAIR(0xDA380000, (u32)MATRIX_CURSOR++);
            strip = capacity;
            if (remaining < strip) {
                strip = remaining;
            }
            if (!(flags & 2)) {
                row = 0;
            } else {
                row = remaining - strip;
            }
            left = (short)RANGE_COORDINATE(x0, 16);
            {
                int sourceY;
                leftU = (short)u0;
                rightVertex = (short)(right - 1);
                rightU = (short)u1;
                sourceY = -top;
                /* Keep the full row coordinate separate from its narrowed vertex
                   value, with one definition in each branch. The compiler's local
                   allocation and shared corner-call tail depend on these lifetimes. */
                do {
                    if (!(flags & 2)) {
                        int y = top - accumulated;
                        int bottomY, nextY;
                        func_002103EC(VERTEX_CURSOR, left, (short)y, leftU, (short)row);
                        func_002103EC(VERTEX_CURSOR + 1, rightVertex, (short)y, rightU, (short)row);
                        nextY = y + 1;
                        bottomY = (short)(nextY - strip);

                        func_002103EC(VERTEX_CURSOR + 2, left, bottomY, leftU, (short)(row + strip - 1));
                        func_002103EC(VERTEX_CURSOR + 3, rightVertex, bottomY, rightU, (short)(row + strip - 1));
                    } else {
                        int y = top - accumulated;
                        int bottomY, nextY;

                        func_002103EC(VERTEX_CURSOR, left, (short)y, leftU, (short)(row + strip - 1));
                        func_002103EC(VERTEX_CURSOR + 1, rightVertex, (short)y, rightU, (short)(row + strip - 1));
                        nextY = y + 1;
                        bottomY = (short)(nextY - strip);

                        func_002103EC(VERTEX_CURSOR + 2, left, bottomY, leftU, (short)row);
                        func_002103EC(VERTEX_CURSOR + 3, rightVertex, bottomY, rightU, (short)row);
                    }

                    PAIR(0x01004008, (u32)VERTEX_CURSOR);
                    VERTEX_CURSOR += 4;
                    PAIR(0xFD180000 | COMBAT_DRAW_FIELD(func_00201E9C(header->format, header->width) - 1, 0, 12),
                         (u32)(image + 8));
                    PAIR(0xF5180000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                         0x07000000 | COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                             COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5180000 | COMBAT_DRAW_FIELD((header->width * 2 + 7) >> 3, 9, 9), 0);
                    PAIR(0xF2000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                         COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                             COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));
                    PAIR(0xFD880000 |
                             COMBAT_DRAW_FIELD((func_00201E9C(secondary->format, secondary->width) >> 1) - 1, 0, 12),
                         (u32)((u8 *)secondary + 8));
                    PAIR(0xF5880180 |
                             COMBAT_DRAW_FIELD((halfWidth = header->width, ((halfWidth >> 1) + 7) >> 3), 9, 9),
                         0x07000000);
                    PAIR(0xE6000000, 0);
                    PAIR(0xF4000000 |
                             COMBAT_DRAW_FIELD(RANGE_COORDINATE_SHIFTED_SUM(x0, secondary->width >> 1, 1), 12, 12) |
                             COMBAT_DRAW_FIELD((u32)(sourceY + (secondary->height >> 1) +
                                                     secondaryOffset + row) << 2, 0, 12),
                         0x07000000 |
                             COMBAT_DRAW_FIELD((u32)((x0 + (secondary->width >> 1)) +
                                                      header->width - 1) << 1, 12, 12) |
                             COMBAT_DRAW_FIELD((u32)((sourceY + (secondary->height >> 1) +
                                                      secondaryOffset + row) + strip - 1) << 2, 0, 12));
                    PAIR(0xE7000000, 0);
                    PAIR(0xF5800180 |
                             COMBAT_DRAW_FIELD((renderHalfWidth = header->width, ((renderHalfWidth >> 1) + 7) >> 3), 9, 9),
                         0x01000000);
                    PAIR(0xF2000000 | COMBAT_DRAW_FIELD((u32)(x0 + (secondary->width >> 1)) << 2, 12, 12) |
                             COMBAT_DRAW_FIELD((u32)(sourceY + (secondary->height >> 1) +
                                                     secondaryOffset + row) << 2, 0, 12),
                         0x01000000 |
                             COMBAT_DRAW_FIELD((u32)((x0 + (secondary->width >> 1)) +
                                                      header->width - 1) << 2, 12, 12) |
                             COMBAT_DRAW_FIELD((u32)((sourceY + (secondary->height >> 1) +
                                                      secondaryOffset + row) + strip - 1) << 2, 0, 12));
                    PAIR(0xF2000000 | COMBAT_DRAW_FIELD((u32)row << 2, 0, 12),
                         0x01000000 | COMBAT_DRAW_FIELD((u32)(header->width - 1) << 2, 12, 12) |
                             COMBAT_DRAW_FIELD((u32)(row + strip - 1) << 2, 0, 12));
                    PAIR(0x06000602, 0x00000406);
                    /* Named successors preserve the separate overlap updates;
                       folding strip - 1 across them changes current-toolchain output. */
                    nextAccumulated = accumulated - 1;
                    accumulated = nextAccumulated + strip;
                    if (!(flags & 2)) {
                        nextNormalRow = row - 1;
                        row = nextNormalRow + strip;
                    } else {
                        nextRow = row + 1;
                        nextRow -= strip;
                        row = nextRow < 0 ? 0 : nextRow;
                    }
                    nextRemaining = remaining + 1;
                    remaining = nextRemaining - strip;
                    if (remaining < 2) {
                        break;
                    }
                    if (strip >= remaining) {
                        strip = remaining;
                    }
                } while (1);
            }
            PAIR(0xD8380002, 0x40);
        }
        index++;
    }
    PAIR(0xD8380002, 0x40);
    PAIR(0xE7000000, 0);
    PAIR(0xE7000000, 0);
    PAIR(0xE3000A01, 0);
    PAIR(0xE7000000, 0);
    return 0;
}

/* Draw a scene object with optional texture 0x3224BA selected by flag 0x04 at +0x94. */
s32 func_001F70CC(u8 *object) {
    u8 *data = object;
    DrawImage *image;
    if (((u32 *)object)[0x94 / 4] & 4) {
        image = battle_scene_get_cached_resource(0x3224BA);
    } else {
        image = 0;
    }
    func_001F3C00(object, data[0x14] != 3, ((u32 *)data)[0x94 / 4] & 2, image, 0, 0);
    return 1;
}

/* Draw the primary child between its two relative effect passes. */
int func_001F7148(void *input)
{
    ChildView *child = input;
    ChildOwner *owner = child->owner;
    draw_relative(owner->second, child);
    func_001F3C00(input, 1, 1, 0, 0, 0);
    draw_relative(owner->first, child);
    return 0;
}

/* Draw the scrolling texture pass between the two relative effects. */
int func_001F7370(void *input)
{
    ChildView *child = input;
    ChildOwner *owner = child->owner;
    draw_relative(owner->second, child);
    func_001F5654(input);
    draw_relative(owner->first, child);
    return 0;
}

/* At the last indexed pose, draw it and its predecessor, then restore the last index. */
int func_001F7584(void *input)
{
    ChildView *child = input;
    ChildOwner *owner = child->owner;
    ChildPose *record = &child->record;
    int previous, last;
    draw_relative(owner->second, child);
    func_0020C6C4((u8 *)record, &previous, &last);
    if (record->index == last) {
        func_001F6098(input, battle_scene_get_cached_resource(0x32219E), 1, (u8)child->amount);
        record->index = previous;
        func_001F6098(input, battle_scene_get_cached_resource(0x32219E), 0, (u8)child->amount);
        record->index = last;
    } else {
        func_001F3C00(input, 1, 1, 0, 0, 0);
    }
    draw_relative(owner->first, child);
    return 0;
}

/* Below amount 256, draw the previous and last poses with the inverted amount byte. */
int func_001F7828(void *input)
{
    ChildView *child = input;
    ChildOwner *owner = child->owner;
    ChildPose *record = &child->record;
    int previous, last;
    draw_relative(owner->second, child);
    func_0020C6C4((u8 *)record, &previous, &last);
    if (child->amount < 256) {
        record->index = previous;
        func_001F6098(input, battle_scene_get_cached_resource(0x32219E), 0, 255 - (u8)child->amount);
        record->index = last;
        func_001F6098(input, battle_scene_get_cached_resource(0x32219E), 1, 255 - (u8)child->amount);
    } else {
        func_001F3C00(input, 1, 1, 0, 0, 0);
    }
    draw_relative(owner->first, child);
    return 0;
}

#define SIZE_ROW(command, row) do { (row) |= 0xF2000000; (command)->first = (row); } while (0)
#undef WIDTH
#define WIDTH() func_00201E9C(header->format, header->width)

/* Orient secondary strips from the XZ reference and scale their height from 1 to 0.5. */
static int func_001F7ADC(void *input, float referenceX, float scaleInput,
                  float referenceZ, short factorInput)
{
    DrawObject *object = input;
    CombatPoseIndexedRecord decoded;
    float matrix[4][4];
    short factor;
    int index;
    BattleRosterRecord *actor;
    DrawPose *pose;
    int poseId, firstId, secondId, variant;
    u8 orientation;
    int vertexCount, top, capacity, accumulated;
    int left, right;
    float angle, verticalScale, dx, dz, rotationY;
    float negativeQuarterTurn = -90.0f;
    DrawImage *header;
    int bit10, bit8, stride, remaining, strip, row, count, itemAlpha;

    actor = object->actor;
    poseId = object->field4E;
    firstId = actor->primary_class_id.word;
    secondId = actor->secondary_class_id.word;
    variant = battle_actor_find_weapon(actor);
    pose = (DrawPose *)((u8 *)object + 0x44);
    factor = (short)(factorInput * object->field34 / 255);
    factor = factor * actor->unknown98[0x14] / 255;
    if (factor == 0) {
        return 0;
    }
    if ((float)object->field20 < referenceZ) {
        angle = (double)func_0002d3b0(
            ((float)(object->field1C + object->field22) - referenceX) /
            ((float)(object->field20 + object->field26) - referenceZ)) *
            D_801D0098 / D_801D00A0;
    } else if (referenceZ < (float)object->field20) {
        angle = (double)func_0002d3b0(
            ((float)(object->field1C + object->field22) - referenceX) /
            ((float)(object->field20 + object->field26) - referenceZ)) *
            D_801D00A8 / D_801D00B0 + D_801D00A8;
    } else {
        angle = negativeQuarterTurn;
        if ((float)(object->field1C + object->field22) < referenceX) {
            angle = 90.0f;
        }
    }
    if (angle < 0.0f) {
        angle += 360.0f;
    }
    orientation = (angle >= 150.0f) & (angle < 330.0f);
    dx = (float)(object->field1C + object->field22) - referenceX;
    dz = (float)(object->field20 + object->field26) - referenceZ;
    /* The original evaluates this even though the result is not consumed. */
    (void)__builtin_sqrtf(dx * dx + dz * dz);
    if (scaleInput < 0.0f) {
        verticalScale = 1.0f;
    } else if (scaleInput > 100.0f) {
        verticalScale = 0.5f;
    } else {
        verticalScale = (double)(100.0f - scaleInput) * D_801D00B8 +
                        D_801D00C0;
    }
    index = 0;
    rotationY = 0.0f;
    func_00022e90(matrix, rotationY, rotationY, rotationY);
    matrix[3][0] = object->field1C + object->field22 + pose->offset_x;
    matrix[3][1] = object->field1E + object->field24;
    matrix[3][2] = object->field20 + object->field26 + pose->offset_z;
    guMtxF2L(matrix, D_801969B0);
    PAIR(0xDA380000, (u32)D_801969B0++);
    rotationY = angle;
    func_00023018(D_801969B0, negativeQuarterTurn, rotationY, 0.0f);
    PAIR(0xDA380001, (u32)D_801969B0++);
    PAIR(0xDE000000, (u32)D_801CE9E0);
    while (1) {
        bit10 = battle_actor_has_flag_10(actor);
        if (!func_00205484(firstId, secondId, bit10, battle_actor_is_side_one(actor),
                           poseId, index, &decoded)) {
            break;
        }
        if (pose->items[index] != 0 && !(decoded.record.field_14 & 4)) {
            bit8 = battle_actor_is_side_one(actor);
            header = (DrawImage *)func_00206340(firstId, secondId, &decoded, bit8,
                                               battle_actor_has_flag_10(actor), variant, 0);
            stride = func_00201E38(header->format, header->width);
            if (header->format == 2) {
                header = (DrawImage *)((u8 *)header + 8 + stride * header->height);
                stride = func_00201E38(header->format, header->width);
            }
            itemAlpha = factor * pose->items[index] / 255;
            PAIR(0xFA000000, itemAlpha & 255);
            capacity = 4096 / stride;
            remaining = header->height;
            left = decoded.record.field_04;
            top = -decoded.record.field_08;
            right = decoded.record.field_0C + left;
            if (class_get_unit_size(actor->primary_class_id.bytes.low, actor->secondary_class_id.bytes.low) == 2) {
                decoded.record.field_18 *= D_801D00C8;
                decoded.record.field_1C *= D_801D00C8;
            }
            if (orientation) {
                guScale(D_801969B0, -decoded.record.field_18,
                        decoded.record.field_1C * verticalScale, 1.0f);
            } else {
                guScale(D_801969B0, decoded.record.field_18,
                        decoded.record.field_1C * verticalScale, 1.0f);
            }
            PAIR(0xDA380000, (u32)D_801969B0++);
            accumulated = 0;
            strip = capacity;
            if (remaining < strip) {
                strip = remaining;
            }
            row = 0;
            func_002103EC(D_80197178, (short)left, (short)top, 0, 0);
            count = 2;
            func_002103EC(D_80197178 + 1, (short)right, (short)top,
                          (short)(decoded.record.field_0C - 1), 0);
            /* Vertex construction and packet emission are separate passes. */
            while (1) {
                int byteOffset = count * 16;
                CombatDrawVertex *firstVertex = (CombatDrawVertex *)((u8 *)D_80197178 + byteOffset);
                int nextRow = row + strip;
                int bottom = (short)(top - accumulated - strip);
                func_002103EC(firstVertex, (short)left, bottom, 0, (short)nextRow);
                count += 2;
                func_002103EC((CombatDrawVertex *)((u8 *)D_80197178 + byteOffset + 16), (short)right, bottom,
                              (short)decoded.record.field_0C, (short)nextRow);
                if (remaining == strip) {
                    break;
                }
                remaining -= strip;
                row = nextRow;
                accumulated += strip;
                if (remaining < strip) {
                    strip = remaining;
                }
            }
            remaining = header->height;
            strip = capacity;
            vertexCount = count;
            if (remaining < strip) {
                strip = remaining;
            }
            row = 0;
            PAIR(0x01000000 | COMBAT_DRAW_FIELD(count, 12, 8) | COMBAT_DRAW_FIELD(count, 1, 7),
                 (u32)D_80197178);
            D_80197178 += count;
            for (count = 0; count < vertexCount; count += 2) {
                /* Keep the row shared across formats, but each packed endpoint
                 * local to its two packet consumers. This preserves the pinned
                 * compiler's register allocation and final common store tail. */
                int rowField;
                CombatDrawCommand *sizeCommand;
                if (header->format == 3) {
                    int endField;
                    CombatDrawCommand *renderCommand;
                    u32 renderWord;
                    rowField = row * 4;
                    PAIR(0xFD180000 | COMBAT_DRAW_FIELD(WIDTH() - 1, 0, 12), (u32)((u8 *)header + 8));
                    rowField &= 0xFFF;
                    PAIR(0xF5180000 | COMBAT_DRAW_FIELD((WIDTH() * 2 + 7) >> 3, 9, 9), 0x07000000);
                    PAIR(0xE6000000, 0);
                    {
                        CombatDrawCommand *command = g_display_list_cursor++;
                        u32 width;
                        command->first = 0xF4000000 | rowField;
                        width = COMBAT_DRAW_FIELD((WIDTH() - 1) * 4, 12, 12);
                        endField = (row + strip - 1) * 4;
                        endField &= 0xFFF;
                        {
                            u32 loadEnd = endField | 0x07000000;
                            width |= loadEnd;
                            command->second = width;
                        }
                    }
                    renderCommand = g_display_list_cursor++;
                    renderCommand->first = 0xE7000000;
                    renderCommand->second = 0;
                    ++g_display_list_cursor;
                    renderWord = WIDTH();
                    renderWord *= 2;
                    renderWord = line_field(renderWord);
                    sizeCommand = g_display_list_cursor;
                    renderCommand[1].first = renderWord | 0xF5180000;
                    renderCommand[1].second = 0;
                    g_display_list_cursor = sizeCommand + 1;
                    SIZE_ROW(sizeCommand, rowField);
                    sizeCommand->second = COMBAT_DRAW_FIELD((WIDTH() - 1) * 4, 12, 12) | endField;
                } else if (header->format == 1) {
                    int endField;
                    CombatDrawCommand *loadCommand;

                    CombatDrawCommand *renderCommand;
                    u32 renderWord;
                    rowField = row * 4;
                    PAIR(0xFD880000 | COMBAT_DRAW_FIELD(WIDTH() - 1, 0, 12), (u32)((u8 *)header + 8));
                    rowField &= 0xFFF;
                    PAIR(0xF5880000 | line_field(WIDTH()), 0x07000000);
                    loadCommand = g_display_list_cursor;
                    g_display_list_cursor = loadCommand + 1;
                    loadCommand->first = 0xE6000000;
                    loadCommand->second = 0;
                    g_display_list_cursor = loadCommand + 2;
                    {
                        CombatDrawCommand *command = loadCommand + 1;
                        u32 width;
                        command->first = 0xF4000000 | rowField;
                        width = COMBAT_DRAW_FIELD((WIDTH() - 1) * 4, 12, 12);
                        endField = (row + strip - 1) * 4;
                        endField &= 0xFFF;
                        {
                            u32 loadEnd = endField | 0x07000000;
                            width |= loadEnd;
                            command->second = width;
                        }
                    }
                    renderCommand = g_display_list_cursor++;
                    renderCommand->first = 0xE7000000;
                    renderCommand->second = 0;
                    ++g_display_list_cursor;
                    renderWord = WIDTH();
                    renderWord = line_field(renderWord);
                    loadCommand = g_display_list_cursor;
                    renderCommand[1].first = renderWord | 0xF5880000;
                    renderCommand[1].second = 0;
                    g_display_list_cursor = loadCommand + 1;
                    SIZE_ROW(loadCommand, rowField);
                    loadCommand->second = COMBAT_DRAW_FIELD((WIDTH() - 1) * 4, 12, 12) | endField;
                } else {
                    int endField;
                    CombatDrawCommand *renderCommand;
                    u32 renderWord;
                    rowField = row * 4;
                    PAIR(0xFD880000 | COMBAT_DRAW_FIELD((WIDTH() >> 1) - 1, 0, 12), (u32)((u8 *)header + 8));
                    rowField &= 0xFFF;
                    PAIR(0xF5880000 | COMBAT_DRAW_FIELD(((WIDTH() >> 1) + 7) >> 3, 9, 9), 0x07000000);
                    PAIR(0xE6000000, 0);
                    {
                        CombatDrawCommand *command = g_display_list_cursor++;
                        u32 width;
                        command->first = 0xF4000000 | rowField;
                        width = COMBAT_DRAW_FIELD((WIDTH() - 1) * 2, 12, 12);
                        endField = (row + strip - 1) * 4;
                        endField &= 0xFFF;
                        {
                            u32 loadEnd = endField | 0x07000000;
                            width |= loadEnd;
                            command->second = width;
                        }
                    }
                    renderCommand = g_display_list_cursor++;
                    renderCommand->first = 0xE7000000;
                    renderCommand->second = 0;
                    ++g_display_list_cursor;
                    renderWord = WIDTH();
                    renderWord >>= 1;
                    renderWord = line_field(renderWord);
                    sizeCommand = g_display_list_cursor;
                    renderCommand[1].first = renderWord | 0xF5800000;
                    renderCommand[1].second = 0;
                    g_display_list_cursor = sizeCommand + 1;
                    SIZE_ROW(sizeCommand, rowField);
                    sizeCommand->second = COMBAT_DRAW_FIELD((WIDTH() - 1) * 4, 12, 12) | endField;
                }
                PAIR(COMBAT_DRAW_FIELD(count * 2, 16, 8) |
                     COMBAT_DRAW_FIELD((count + 3) * 2, 8, 8) |
                         COMBAT_DRAW_FIELD((count + 1) * 2, 0, 8) | 0x06000000,
                     COMBAT_DRAW_FIELD(count * 2, 16, 8) | (((u32)(count + 2) << 9) & 0xFE00) |
                     COMBAT_DRAW_FIELD((count + 3) * 2, 0, 8));
                if (remaining == strip) {
                    break;
                }
                remaining -= strip;
                row += strip;
                if (remaining < strip) {
                    strip = remaining;
                }
            }
            PAIR(0xD8380002, 0x40);
        }
        ++index;
    }
    PAIR(0xD8380002, 0x40);
    return 0;
}

/* Draw one secondary pass for each reference point with a nonzero weight. */
int func_001F89B4(void *object)
{
    short first = D_801D071C;

    if (first != 0) {
        func_001F7ADC(object, D_801D0768, D_801D0718, D_801D0814, first);
    }
    {
        short second = D_801D0820;

        if (second != 0) {
            func_001F7ADC(object, D_801D06F0, D_801D0740, D_801D0764, second);
        }
    }
    return 0;
}

/* Emit projection, view and uniform scale matrices for the battle scene. */
void func_001F8A54(void) {
    u16 norm;
    CombatDrawCommand *g;
    func_000228d0(D_801969B0, &norm, D_801D0710, 4.0f / 3.0f, 1.0f, 4000.0f, 1.0f);
    func_000210c0(D_801969B0 + 1, D_801D0720, D_801D072C, D_801D0704,
             D_801D0730, D_801D083C, D_801D0700, 0.0f, 1.0f, 0.0f);
    guScale(D_801969B0 + 2, D_801D06FC, D_801D06FC, D_801D06FC);
    g = g_display_list_cursor++;
    g->first = 0xDB0E0000;
    g->second = norm;
    g = g_display_list_cursor++;
    g->first = 0xDA380007;
    g->second = (u32)D_801969B0++;
    g = g_display_list_cursor++;
    g->first = 0xDA380005;
    g->second = (u32)D_801969B0++;
    g = g_display_list_cursor++;
    g->first = 0xDA380003;
    g->second = (u32)D_801969B0++;
}

/* Emit the scene color rectangle only when the supplied alpha is nonzero. */
void func_001F8BDC(unsigned char alpha)
{
    if (alpha) {
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xD9000000, 0);
        COMBAT_DRAW_PAIR(0xFA000000, ((unsigned)D_801CEAAC << 24) |
                        (D_801CEAAD << 16) | (D_801CEAAE << 8) | alpha);
        COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFDF6FB);
        COMBAT_DRAW_PAIR(0xE200001C, 0x00504240);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
        COMBAT_DRAW_PAIR(0xE44FC3BC, 0);
        COMBAT_DRAW_PAIR(0xE1000000, 0);
        COMBAT_DRAW_PAIR(0xF1000000, 0);
        COMBAT_DRAW_PAIR(0xE7000000, 0);
    }
}

/* Define these after their uses so KMC loads each double from its own address. */
static const double D_801D0098 = 180.0;
static const double D_801D00A0 = 3.141592653589793;
static const double D_801D00A8 = 180.0;
static const double D_801D00B0 = 3.141592653589793;
static const double D_801D00B8 = 0.005;
static const double D_801D00C0 = 0.5;
static const double D_801D00C8 = 1.1;
