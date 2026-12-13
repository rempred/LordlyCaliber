'use strict';
// Build one changed member from each authenticated producer. Keep file-local
// declarations and inline helpers, and call unchanged members at their TU addresses.
const assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path');
const {authenticated, member} = require('./accepted-member.cjs');
const catalog = require('../../game/accepted/rom-owners.json');
const owners = require('../../game/scenarios/capacity/patches.json').owners;
const native = path.resolve(__dirname, '../..');
const read = name => fs.readFileSync(path.join(native, 'game/scenarios/capacity', name), 'utf8');

function project(start) {
  const {g, symbol} = member(catalog, start);
  let input = authenticated(native, g.source, g.sourceSha256).toString().replaceAll('\r\n', '\n');
  if (start === 0x133be0) return read('recovery.c');
  let selected = 0;
  const definitions = /^(?:(static) )?((?:(?:__inline__|inline) )?(?:const )?\w+(?: \w+)*? [*]*(\w+)\s*\([^;{}]*\))\s*\{[^]*?^\}/gm;
  input = input.replace(definitions, (body, scope, signature, name) => {
    if (name === symbol) {
      selected++;
      return body.replace(/^(?:static )?(?:inline )?/, '');
    }
    if (/^(?:inline|__inline__)/.test(signature)) return scope ? body : 'static ' + body;
    return signature + ';';
  }).replace(/^static (?!(?:const|inline|__inline__))(?=[\w *]+\([^;{}]*\);)/gm, '');
  // Shared storage stays in the overlay, including COMMON and TU-local data.
  for (const row of g.dataSymbols?.['.data'] || []) {
    const definition = new RegExp('^static ([^;{}\\n]*?\\b' + row.symbol + '\\b[^;{}\\n]*?)\\s*=\\s*[^;]*;', 'm');
    assert(definition.test(input), 'Missing TU data definition ' + row.symbol);
    input = input.replace(definition, 'extern $1;');
  }
  for (const row of [...(g.bssContract?.commonSymbols || []), ...(g.bssContract?.staticSymbols || [])]) {
    const definition = new RegExp('^(?:static )?((?!extern )[^;{}\\n]*?\\b' + row.symbol + '\\b[^;{}\\n]*;)', 'm');
    input = input.replace(definition, 'extern $1');
  }
  assert.equal(selected, 1, symbol);
  return input;
}

function source(start) {
  let text = project(start);
  function change(from, to) {
    const before = text;
    text = text.replace(from, to);
    assert.notEqual(text, before, start.toString(16) + ' missing C expression ' + from);
  }
  // Members using signed arguments still select the original low byte.
  if (start >= 0xbd3d0 && start <= 0xbe494)
    change(/(\(u8\)character_index|original_index|character_index) < CHARACTER_TABLE_CAPACITY/g,
      '!pool_soldier((u8)table_mode, (u8)$1)');
  if (start >= 0x152fbc && start <= 0x1535a4)
    change('member < PLAYER_CHARACTER_TABLE_COUNT', '!pool_soldier(side, member)');
  switch (start) {
  case 0x4196c:
    change('character = &g_scenario_character_records[member_index];',
      'lc_capacity_delete_enemy(member_index);\n        return;');
    break;
  case 0x45f30:
    return '#include "enemy-capacity.h"\nextern void lc_enemy_reset_army(void);\n' +
      'void army_clear_scenario_records(void) { lc_enemy_reset_army(); }\n';
  case 0x55b28:
    change(/0x01DE67C2/g, 'LC_ACTION_KEY');
    change('0x01DE45D4', 'LC_CLASS_KEY');
    change('0x01DE0090', 'LC_ITEM_KEY');
    change('selected_index < 100', '!pool_soldier(pool, selected_index)');
    break;
  case 0x83970:
    change('member_index >= 100', 'pool_soldier(display->source_record->flags & 0x80, member_index)');
    break;
  case 0x83c5c:
    change('member_id >= 100', 'pool_soldier(D_801A8228, member_id)');
    break;
  case 0x8e728:
    change('original_index < 100', '!pool_soldier(table_mode, original_index)');
    break;
  case 0x1191cc:
    change(/if \(member >= 100\) \{[^]*?if \(\*\(u16 \*\).*?== 0\) \{\s+\*cursor = 0;/,
      'if (lc_member_is_soldier(source_index, member)) {\n' +
      '                if (!(source_index < LC_PLAYER_SOURCES ? g_player_soldier_pool.hp[member - 100] : lc_enemy_soldier_hp[member])) {\n' +
      '                    *cursor = 0;\n                    lc_capacity_release_detached(source_index, member);');
    change('*other >= 100', 'lc_member_is_soldier(source_index, *other)');
    break;
  case 0x119454:
    change('member < 100', '!lc_enemy_is_soldier(member)');
    break;
  case 0x12da9c:
    change('member_index >= 100', 'lc_member_is_soldier(source_index, member_index)');
    break;
  case 0x12fe58:
    change(/(static __inline__ s32 (?:value_present|flag_present)\(MapUnit \*unit\)[^]*?)value >= 100/g,
      '$1lc_member_is_soldier(source_index, value)');
    change('for (entry = 1; entry < 100; ++entry) {',
      'for (entry = 1; entry < LC_ENEMY_HANDLES; ++entry) {\n        if (lc_enemy_types[entry] != LC_MEMBER_ORDINARY) continue;');
    change(/index ([<=]=?) 50\b/g, 'index $1 LC_TOTAL_SOURCES');
    break;
  case 0x1314d0:
    change('k >= 100', 'lc_member_is_soldier(sq, k)');
    break;
  case 0x132d30: case 0x133028:
    change(/id < 100/g, '!lc_member_is_soldier(unit->squad_index, id)');
    break;
  case 0x133234:
    change(/i >= 200|D_801EB2E0 >= 200/g, v => v.replace('200', '100 + LC_ENEMY_HANDLES'));
    change('D_801F0C3C[i - 100] == 0', '!lc_capacity_availability[i] &&\n            (i < 100 || lc_enemy_types[i - 100] == LC_MEMBER_ORDINARY)');
    break;
  case 0x133a8c:
    change('id < 100', '!lc_member_is_soldier(((MapUnit *)u)->squad_index, id)');
    break;
  case 0x135ee4:
    change('k < 50', 'k < LC_TOTAL_SOURCES');
    change('id >= 100', 'pool_soldier(sq->number >= 31, id)');
    break;
  case 0x136c38:
    change('member_id >= 0x64U', 'lc_member_is_soldier(*squad_index, member_id)');
    change('value_member_id >= 0x64U', 'pool_soldier(display_pool_variant, value_member_id)');
    break;
  case 0x150550:
    change('member_index >= PLAYER_CHARACTER_TABLE_COUNT', 'lc_enemy_is_soldier(member_index)');
    change('most_fatigued_index < 100', '!lc_enemy_is_soldier(most_fatigued_index)');
    break;
  case 0x1526ac: case 0x152930: case 0x1541c0:
    change(/raw_index < 100U?/, '!pool_soldier(record_pool, raw_index)');
    break;
  case 0x152c6c:
    change('character_index >= 100', 'pool_soldier(table_mode, character_index)');
    break;
  case 0x1587dc:
    change('member_index >= 100U', 'lc_member_is_soldier(group_id, member_index)');
    break;
  case 0x159474:
    change('member_index >= 100U', 'pool_soldier(unit_index >= LC_PLAYER_SOURCES, member_index)');
    break;
  case 0x159fd4:
    change(/void stage_map_draw_unit_and_site_selection\(Panel \*panel, s32 slot\)\s*\{/,
      '#ifdef LC_SELECTION_ROM\n#include "selection.h"\n#endif\n$&');
    change('func_0004cb6c(panel_left_anchor + 0x28, draw_y, panel_left_anchor + 0x2A, digit_bottom_y, 0x46, 0, digit_selected);',
      '$&\n#ifdef LC_SELECTION_ROM\n' +
      '                selection_player_rows(draw_work.rows, display_row_index, display_row_count, selected_page->indices.bytes.first_index);\n#endif');
    change(/member_index >= 100\)\) \{\s+continue;\s+\}\s+if \(g_scenario_character_records/,
      'lc_enemy_is_soldier(member_index))) {\n                                                continue;\n                                            }\n                                            if (g_scenario_character_records');
    break;
  case 0x15df7c:
    change('D_801F401C < 100', '!lc_enemy_is_soldier(D_801F401C)');
    break;
  case 0x15e498:
    change(/D_801F401F >= PLAYER_CHARACTER_TABLE_COUNT/g, 'pool_soldier(D_801F36A0 & 1, D_801F401F)');
    change('    u8 class_id;\n    u8 secondary_class_id;', '    u32 class_id;\n    u8 secondary_class_id;');
    change('class_id = 0xE0;', 'class_id = 256;');
    break;
  case 0x188cdc:
    change('member >= 100', 'pool_soldier(scenario_layout_flag || D_8021B573 >= LC_PLAYER_SOURCES, member)');
    change(/member_index >= 100(?=\) \{\s+if \(D_8019532C)/, 'lc_enemy_is_soldier(member_index)');
    break;
  case 0x189778:
    change('(u32)index >= 100U', 'pool_soldier(pool, index)');
    change(/member_index >= (?:0x64|100)\b/g, 'pool_soldier(record_pool, member_index)');
    change(/member_index < (?:0x64|100)\b/g, '!pool_soldier(record_pool, member_index)');
    change('description_member >= 100', 'pool_soldier(description_pool_flags, description_member)');
    break;
  case 0x1957d0:
    change('source_byte = (u8)source_index;',
      'if ((source_index & 127) >= LC_PLAYER_SOURCES) {\n' +
      '        lc_enemy_construct((const u8 *)incoming_source, source_index);\n        return;\n    }\n    source_byte = (u8)source_index;');
    break;
  case 0x1add4c:
    change('member_index >= 100', 'lc_enemy_is_soldier(member_index)');
    break;
  case 0x1ae25c:
    change('member_id >= 100', 'lc_enemy_is_soldier(member_id)');
    break;
  case 0x1d207c:
    change('bzero(D_80195560_copy, 0x1450);', 'lc_enemy_reset();');
    change('bzero(g_squad_records, 0x4E2);', 'bzero(g_squad_records, LC_TOTAL_SOURCES * sizeof(SquadRecord));');
    break;
  case 0x209774:
    change('(unsigned int)member_index >= 100', 'lc_member_is_soldier(squad_source_index, member_index)');
    break;
  case 0x209f74:
    change(/(icon|hp)_member_index >= 0x64U/g, 'lc_member_is_soldier(formation->squad_source_index, $1_member_index)');
    change('scenario_hp_pool[0x63]', 'lc_enemy_soldier_max_hp');
    break;
  case 0x20db10:
    change(/^#define BATTLE_CLASH_DESCRIPTOR .*$/m, '#define BATTLE_CLASH_DESCRIPTOR (&g_battle_clash_descriptor)');
    change(/^#define BATTLE_SESSION_FLAGS .*$/m, '#define BATTLE_SESSION_FLAGS lc_battle_session_flags');
    change(/^#define FORMATION_REMAP_TABLE_(\d) .*$/gm, '#define FORMATION_REMAP_TABLE_$1 lc_formation_remaps[$1]');
    change(/member_index_or_count < 100/g, '!lc_member_is_soldier(squad_index, member_index_or_count)');
    change(/soldier_pool->hp\[(member_index_or_count|actor->member_index) - 100\]/g,
      '*soldier_hp(soldier_pool, $1)');
    change(/soldier_pool->status_flags\[actor->member_index - 100\]/g,
      '*soldier_status(soldier_pool, actor->member_index)');
    break;
  case 0x2142c4:
    change('destination = &g_player_character_records[destination_index];',
      'if (!destination_index || !actor || lc_enemy_types[actor->member_index] != LC_MEMBER_ORDINARY) return;\n' +
      '    destination = &g_player_character_records[destination_index];');
    change('battle_roster_find_first_side_one()', 'lc_capacity_talk_target()');
    break;
  case 0x219a14:
    change('battle_roll_persuasion_outcome()', 'lc_capacity_persuasion()');
    change(/battle_roster_find_first_side_one\(\)/g, 'lc_capacity_talk_target()');
    break;
  case 0x21b894:
    change(/    last_secondary_class_id = 0;[^]*?g_battle_side1_source = last_secondary_class_id;/,
      '    lc_capacity_neutral_cleanup();');
    change(/    \*\(s8 \*\)0x801CEAAB = 0;[^]*?0x801CEAA8 = 0;/,
      '    memset_00023780(lc_battle_results, sizeof(lc_battle_results));');
    change(/        member_slot = 1;[^]*?(?=        result_code = 5;)/,
      '        active_count = lc_capacity_player_count();\n');
    break;
  case 0x21c140:
    change('(unsigned int)member_index < 100', '!lc_member_is_soldier(squad_source_index, member_index)');
    change('soldier_pool->hp[member_index - 100]', '*soldier_hp(soldier_pool, member_index)');
    change(/soldier_pool->status_flags\[actor->member_index - 100\]/g, '*soldier_status(soldier_pool, actor->member_index)');
    break;
  case 0x21d450:
    change(/if \(\(u32\)actor->member_index < CHARACTER_TABLE_CAPACITY\) \{\s+character = &g_scenario_character_records/,
      'if (!lc_enemy_is_soldier(actor->member_index)) {\n            character = &g_scenario_character_records');
    change('clamp_stat(s16 value', 'clamp_stat(s32 value');
    change('s16 scaled = (s16)(s32)(base + base * adjustment);',
      's32 scaled = (s32)(base + base * adjustment);\n    if (!LC_WIDE_STATUS) scaled = (s16)scaled;');
    break;
  case 0x2335e0:
    change(/            if \(index < 100\)[^]*?(?=        \} while \(\+\+member)/,
      '            if (!pool_soldier(side, index)) continue;\n' +
      '            if (*soldier_hp(pool, index) && !(*soldier_status(pool, index) & 4))\n' +
      '                total += battle_count_soldiers_from_hp(*soldier_hp(pool, index), pool->max_hp);\n');
    break;
  case 0x249d98:
    change(/    for \(; index < SCENARIO_CHARACTER_LIMIT;[^]*?if \(index == SCENARIO_CHARACTER_LIMIT\)/,
      '    index = lc_capacity_find_enemy(primary_class_id);\n    scenario_index = PLAYER_SQUAD_LIMIT;\n    if (index == 255)');
    change(/scenario_index ([<=]=?) SCENARIO_SQUAD_LIMIT/g, 'scenario_index $1 LC_MAP_SOURCE_END');
    change(/    \/\* The retail code iterates over the five member positions[^]*?(?=    slot = func_8016BFC0)/,
      '    if (!lc_capacity_transfer_slots(source_squad_index, free_character_indices)) return (u16)source_squad_index;\n\n');
    break;
  case 0x283808:
    change('character_index < 100; character_index++) {',
      'character_index < LC_ENEMY_HANDLES; character_index++) {\n' +
      '        if (character_index && lc_enemy_types[character_index] != LC_MEMBER_ORDINARY) continue;');
    break;
  case 0x2ad574:
    change(/member_index < 100(?=\) \{\s+\/\* Scenario)/, '!lc_enemy_is_soldier(member_index)');
    break;
  }
  const header = [0x20db10,0x21c140,0x2335e0].includes(start) ? 'battle-members.h' : 'member.h';
  return '#include "' + header + '"\n' + text;
}
function patches() {
  const result = {};
  for (const row of owners) {
    const m = member(catalog, row.start);
    assert.equal(m.symbol, row.symbol);
    assert.equal(m.text[0].sha256.toLowerCase(), row.retailSha256);
    assert.equal(m.text[0].size, row.size);
    result[row.start] = source(row.start);
  }
  return result;
}
module.exports = {patches, source};
if (require.main === module) fs.writeFileSync(process.argv[2], JSON.stringify(patches()));
