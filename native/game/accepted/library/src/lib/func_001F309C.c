#include "game/battle_scene.h"
#include "game/scene_projection.h"
#include "game/battle_scene_units.h"
#include "game/formation_panel.h"

extern u8 D_80196AED;
extern s32 D_801CEAB0;
extern u8 D_801976DA;
extern u8 D_801976D9;
extern u8 g_battle_side0_source;
extern u8 g_battle_side1_source;
extern u8 D_80197207[];
extern u8 g_player_soldier_pool[];
extern u16 D_80193BD8[];
extern u8 D_80193BF3[];

s32 func_0020BF7C(void);
s32 func_0020BF8C(void);
void func_00201BAC(void);
void *func_80070F30(u32 size);
void func_80093380(void *pointer, s32 size);
#include "game/boot_memory_copy.h"
void func_00205220(void);
void func_00204F24(void);
void func_002057A0(void);
void func_00205760(s32 selector);
void func_001FFA8C(void);
void func_001FFAD0(void);
void battle_roster_build_scene_actors(s32 selector);
void func_00200480(void);
void func_0025FBE0(void);
void func_0020F0BC(void);
void func_00201108(void);
void func_0020BD5C(s32 selector);

void func_001F309C(void)
{
    u8 *snapshot;
    s32 character_byte_offset;
    s32 index;
    u16 *halfword_cursor;
    BattleSceneContext *owner;
    BattleCommandStream *state;

    D_801CEAB0 = D_80196AED;
    if (func_0020BF7C() != 0) {
        D_801976DA = 0x18;
        D_801976D9 = 1;
        D_801CEAB0 = 0x31;
    }
    if (func_0020BF8C() != 0) {
        D_801976D9 = 1;
    }

    func_00201BAC();
    g_battle_scene_context = func_80070F30(sizeof(*g_battle_scene_context));
    func_80093380(g_battle_scene_context, sizeof(*g_battle_scene_context));
    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;
    g_battle_scene_context->field_6084 = 1;

    if ((func_0020BF7C() != 0) || (func_0020BF8C() != 0)) {
        snapshot = func_80070F30(0x298);
        func_80080998(snapshot, g_player_soldier_pool, 0x16C);
        index = 0;
        character_byte_offset = 0;
        halfword_cursor = (u16 *)snapshot;
        do {
            u8 *row = snapshot + index;

            index++;
            halfword_cursor[0xB6] =
                *(u16 *)((u8 *)D_80193BD8 + character_byte_offset);
            row[0x234] =
                *(u8 *)((u8 *)D_80193BF3 + character_byte_offset);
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
    *(s32 *)&owner->field_01B4[0xC] = D_80197207[g_battle_side0_source * 25];
    func_001F1F20();

    state = g_battle_command_stream;
    state->word_00 = 0;
    state->elapsed = 0;
    state->time = 0;
    battle_roster_build_scene_actors(0);
    func_00200480();
    func_0025FBE0();
    func_0020F0BC();
    func_00201108();
    func_00209774(0, &g_battle_command_stream->field_82F, g_battle_side0_source);
    func_00209774(1, g_battle_command_stream->field_848, g_battle_side1_source);
    func_0020BD5C(2);
}
