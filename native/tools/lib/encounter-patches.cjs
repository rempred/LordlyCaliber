'use strict';
const {project} = require('./capacity-patches.cjs');
const assert = require('node:assert/strict');

function patch(start) {
  let text = project(start);
  function change(before, after) {
    const updated = text.replace(before, after);
    assert.notEqual(updated, text, start.toString(16) + ' missing C expression ' + before);
    text = updated;
  }
  if (start === 0x21495c || start === 0x214bdc)
    change(/static inline void lookup_class_values\(([^)]*)\)\s*\{[^]*?^}/m, 'void lc_class_values($1);');
  if (start === 0x21495c || start === 0x214bdc)
    change('    lookup_class_values(actor', '    lc_class_values(actor');
  switch (start) {
  case 0x101ddc:
    change('void func_00101DDC(void)', '#include "rewards.h"\nextern const RewardRow lc_reward_rows[];\n' +
      'void lc_read_rewards(u32, RewardRow *, u32);\nu32 lc_roll_reward(void);\n$&');
    // Keep the DMA row at sp + 0x20 in the compiled selector.
    change(/    \/\* Six unused words.*\n    volatile u32 unused_scratch\[6\];/,
      '    volatile u32 unused_scratch[4];\n    RewardRow reward;');
    // Scaling before the byte stores avoids a KMC spill slot. This preserves
    // the retail 0x50-byte frame and the previously exported selector bytes.
    change('post_index = D_801F3658;', '$&\n            post_index *= sizeof(*g_map_unit_ptrs);');
    change(/            \{\n                \/\* Separate loads keep[^\n]*\n                MapUnit \*\*slot = g_map_unit_ptrs \+ post_index;\n                u32 \*flags = &\(\*slot\)->flags;\n                \*flags &= ~0x10000000U;\n            \}/,
      '            (*(MapUnit **)((u8 *)g_map_unit_ptrs + post_index))->flags &= ~0x10000000U;');
    change(/                const u16 \*row = D_801EDB18[^]*?code = \(\(const u16 \*\)D_801EDB18 .*;/,
      '            RewardRow *row = &reward;\n' +
      '            u32 first, second, total, roll;\n' +
      '            lc_read_rewards((u32)&lc_reward_rows[source_index], row, sizeof(*row));\n' +
      '            roll = lc_roll_reward();\n' +
      '            first = row->weight[0];\n' +
      '            second = first + row->weight[1];\n' +
      '            total = second + row->weight[2];\n' +
      '            roll %= total;\n' +
      '            code = row->item[roll < first ? 0 : roll < second ? 1 : 2];');
    break;
  case 0xe5968:
    change(/void func_000E6D90\(void\)\s*\{[^]*?^\}/m, '');
    change('void func_000E5968(s16 windowId)', 'u8 *lc_card_text(u8 *archive, u32 index);\n$&');
    change(/archive \+ \(\(u32 \*\)archive\)\[\s*(.*?)\];/, 'lc_card_text(archive, $1);');
    break;
  case 0x10ddb4:
    change(/(D_801F36D0 = 0x1B9U;\s+stage_map_clear_all_unit_paths\(\);\s+)func_000ec838/, '$1lc_card_message');
    text = 'void lc_card_message(int, int, int, int, int, int, int, int, int);\n' + text;
    break;
  case 0x23b048:
    change('squad->flags = 0x81;', '$&\n    if (lc_custom_materialize(squad, level)) return;');
    change('squad = &g_squad_records[(u8)group];', 'squad = &g_squad_records[group];');
    change(/    if \(D_801936E0 && D_801936A7 == 63\)\s+squad->positions\[1\] = 7;\s+else\s+squad->positions\[1\] = 4;/, '    squad->positions[1] = position;');
    change('        level += 15;', '    {\n        level += 15;\n        position = 7;\n    }');
    change('    int previous_group =', '    extern int lc_custom_materialize(SquadRecord *, int);\n$&');
    change('    int level = D_801936AC;', '$&\n    int position = 4;');
    break;
  case 0x21495c:
    change('int battle_roll_persuasion_outcome(void)', 'int lc_custom_persuade(BattleRosterRecord *, u32, const BattleRosterRecord *);\nint lc_talk_result(int result);\n$&');
    change('    u8 hp_target, chance;', '$&\n    int result;');
    change('        /* A missing leader', '        result = lc_custom_persuade(actor, index, leader);\n        if (result >= 0) return lc_talk_result(result);\n$&');
    change(/int battle_roll_persuasion_outcome\(void\)[^]*?^}/m, body => body.replaceAll('return 0;', 'return lc_talk_result(0);'));
    break;
  case 0x214bdc:
    change('    u8 threshold;', '$&\n    extern int lc_custom_retreat(const BattleRosterRecord *);\n    int result;');
    change('    lc_class_values(actor->primary_class_id.bytes.low, 0, &threshold, 0);',
      '    result = lc_custom_retreat(actor);\n    if (result >= 0) return result;\n$&');
    break;
  case 0x2142c4:
    change('    destination_index = find_empty_player_character_slot();',
      '    extern int lc_free_player_slot(void);\n    destination_index = lc_free_player_slot();\n    if (!destination_index) return;');
    // fall through
  case 0x219a14:
    change(/\(BattleRosterRecord \*\)battle_roster_find_first_side_one\(\)/g, '(BattleRosterRecord *)lc_talk_target()');
    text = 'void *lc_talk_target(void);\n' + text;
    break;
  case 0x215cf0:
    change(/(g_battle_scene_context)->field_01B0(--| -= 2);\s+if \(\(f64\)[^]*?\n +\}/g,
      (line, scene, cost) => 'lc_action_budget(' + scene + ', ' + (cost === '--' ? 1 : 2) + ');');
    change('void func_00215CF0(void)', 'void lc_action_budget(BattleSceneContext *, int);\n$&');
    break;
  case 0x2159d0:
    change('battle_command_next_offset((u32)cmd_offset)', 'lc_menu_iterator((u32)cmd_offset)');
    text = 'unsigned int lc_menu_iterator(unsigned int);\n' + text;
    break;
  case 0x21ebbc:
    change('if ((battle_get_clash_flag_08() != 0 || battle_get_session_flags() != 0)',
           'if ((battle_get_clash_flag_08() != 0 || lc_round_mode() != 0)');
    text = 'int lc_round_mode(void);\n' + text;
    break;
  default: throw Error('Unknown encounter member ' + start.toString(16));
  }
  return text;
}
module.exports = {patch};

if (require.main === module) {
  const owners = require('../../game/encounters/custom-owners/catalog.json').owners;
  const sources = {rewards: patch(0x101ddc)};
  for (const owner of owners) sources[owner.name] = patch(owner.start);
  require('node:fs').writeFileSync(process.argv[2], JSON.stringify(sources));
}
