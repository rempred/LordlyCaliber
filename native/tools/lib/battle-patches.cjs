'use strict';
// Extract just the changed member from each authenticated translation unit.
const assert = require('node:assert/strict');
const {project} = require('./capacity-patches.cjs');

function patch(start) {
  let text = project(start);
  function change(before, after) {
    const previous = text;
    text = text.replace(before, after);
    assert.notEqual(text, previous, start.toString(16) + ' missing ' + before);
  }
  switch (start) {
  case 0x1f3540:
    change(/g_battle_scene_context->field_607C/g, 'scene_tail()->field_607C');
    change('resource_free(g_battle_scene_context);',
           'if (g_battle_scene_context != &lc_expanded_owner) resource_free(g_battle_scene_context);');
    break;
  case 0x2159d0:
    change('((s32 *)g_battle_command_stream)[0x205] = 0;', 'stream_tail()->length = 0;');
    change(/g_battle_command_stream->(length|cursor|resolution_byte|wait_limit)/g, 'stream_tail()->$1');
    change('stream_base->wait_limit', 'stream_tail()->wait_limit');
    change(/(first_marker_ctx|scene_ctx) = g_battle_scene_context;/g, '$1 = scene_tail();');
    change(/g_battle_scene_context->field_60/g, 'scene_tail()->field_60');
    change('                selected_offset = -1;\n                continue;',
           '                if (stream_base != &lc_expanded_stream || (cmd_type != 0 && cmd_type != 255))\n' +
           '                    selected_offset = -1;\n                continue;');
    change('cmd_offset = (s32)battle_command_next_offset((u32)cmd_offset)',
           'lc_scanning = 1, cmd_offset = (s32)(lc_menu_iterator ? lc_menu_iterator(cmd_offset) : lc_next(cmd_offset, 0)), lc_scanning = 0');
    text = 'unsigned int lc_next(unsigned int, int);\n' + text;
    break;
  case 0x21ebbc:
    change('scan = D_801971F2 +', 'scan = lc_sources +');
    change(/&g_scenario_character_records\[record->member_index\]/g, '&((CharacterRecord *)lc_enemies)[record->member_index]');
    change('            D_801CE8C4 = 0;', '            finish_stream(stream_tail()->cursor, stream_tail()->length);\n$&');
    change('TerminalCommandRecord *source = battle_roster_lookup_actor(command[5]);',
           '$&\n            if (!source) goto advance_command;');
    change('        if (record != 0) {\n            if (raw != 0x33)',
           '        if (!record) goto advance_command;\n        if (record != 0) {\n            if (raw != 0x33)');
    change('index++) battle_pose_reset_state', 'index++)\n                if (record->primary_children[index]) battle_pose_reset_state');
    change('target = battle_roster_lookup_actor(record->byteA6);', '$&\n                if (!target) continue;');
    change(/g_battle_command_stream->(?!elapsed|time)/g, 'stream_tail()->');
    change(/waitStream = g_battle_command_stream;/g, 'waitStream = stream_tail();');
    change(/g_battle_scene_context->(?!roster)/g, 'scene_tail()->');
    change('BattleSceneContext *state = g_battle_scene_context;', 'BattleSceneContext *state = scene_tail();');
    change('if ((battle_get_clash_flag_08() != 0 || battle_get_session_flags() != 0',
           'if ((battle_get_clash_flag_08() != 0 || (lc_round_mode ? lc_round_mode() : battle_get_session_flags()) != 0');
    break;
  case 0x6e810:
    change(/resource\[0x16 \/ 2\]/g, 'resource[15]');
    break;
  case 0x1b902c:
    change(/^SprFrame \*scenario_end_load_sprite_frame\([^]*?^}/m, '');
    change('    u16 size;', '    u16 section11;\n    u16 section12[3];\n    u16 resident_size;');
    change(/source->size/g, 'source->resident_size');
    break;
  case 0x1f1218:
    // Share the plain fetch, leaving room for the wide transfer. Keep the
    // original 22-way switch extent and its independently linked jump table.
    change(/            if \(primary_class == 0x100\) \{[^]*?            \/\* Dispatch/,
`            if (primary_class == 0x100 ||
                (child = state->field4C, parent = child->owner,
                 parent->first == child || parent->second == child)) {
                code = func_002050AC(state->field00, state->field04, (s16)next,
                                     &byte0, &byte1, &byte2);
            } else {
                code = func_00204F34(primary_class, secondary_class, has_flag_10, side_one,
                                     state->field04, state->field06, &byte0, &byte1, &byte2);
            }
            if ((code & 255) == 22) {
                state->field04 = byte0 | (byte1 << 8);
                state->field06 = -1;
                continue;
            }
            /* Dispatch`);
    break;
  case 0x1f197c:
    // Allow private attack selectors >= 100 (including multiples of 50), follow opcode 22
    // wide transfers, and guard against cyclic continuation chains while keeping the
    // original 22-entry (0..21) switch table at 0x2131d8 intact.
    change('    u8 *cursor;\n',
           '    u8 *cursor;\n    u16 visited[16];\n    int visited_count;\n    int code;\n');
    change('    if ((s16)((s16)state->field04 % 50) != 0) {\n        do {',
           '    visited_count = 0;\n' +
           '    if (state->field04 != 0 && state->field04 != 50) {\n' +
           '        visited[visited_count++] = state->field04;\n' +
           '        do {');
    change(/            switch \(func_00204F34\(\(\(BattleRosterRecord \*\)object\)->primary_class_id\.word,[^]*?&byte0, &byte1, &byte2\) & 255\) \{/,
`            code = func_00204F34(((BattleRosterRecord *)object)->primary_class_id.word,
                                 ((BattleRosterRecord *)object)->secondary_class_id.word, mode,
                                 battle_actor_is_side_one(object), (s16)state->field04,
                                 state->field06, &byte0, &byte1, &byte2) & 255;
            if (code == 5 || code == 22) {
                u16 target = (code == 22) ? (u16)(byte0 | (byte1 << 8)) : (u16)byte0;
                u16 *vp = visited;
                u16 *ve = visited + visited_count;
                while (vp < ve && *vp != target) ++vp;
                state->field06 = -1;
                state->field46 = 0;
                state->field47 = 0;
                if (vp < ve || visited_count >= 16) {
                    state->field04 = 0;
                } else {
                    *ve = target;
                    ++visited_count;
                    state->field04 = target;
                }
                continue;
            }
            switch (code) {`);
    change(/            case 5: \{[^]*?                break;\n            \}\n/, '');
    change('state->field04 = (s16)((s16)state->field04 / 50) * 50;',
           'state->field04 = (state->field04 >= 50 && state->field04 < 100) ? 50 : 0;');
    change('} while ((s16)((s16)state->field04 % 50) != 0);',
           '} while (state->field04 != 0 && state->field04 != 50);');
    break;
  case 0x201798:
    change('g_class_records[sourceArt].related_class_id', 'lc_related_class[sourceArt * sizeof(*g_class_records)]');
    text = 'extern unsigned char lc_related_class[];\n' + text;
    change('unsigned char key;', 'int key;');
    change('return entry[rawMode + 1];', 'return (rawMode << 8) | entry[rawMode + 1];');
    change('return 0x28;', 'return (rawMode << 8) | 0x28;');
    break;
  case 0x22b1f4:
    change(/(battle_command_insert_3_payload_words\((?:6|7|0x21),.*attack_art_id) & 0xFF,/g, '$1 & 0xFFFF,');
    break;
  case 0x22c78c:
    change('mode1) & 0xFF;', 'mode1);');
    change('&local.record, stream_code1);', '&local.record, (u8)stream_code1);');
    break;
  case 0x230a9c:
    change('selector = (u8)battle_art_get_action_pose_selector', 'selector = battle_art_get_action_pose_selector');
    change('&work.fields.state.record, selector);', '&work.fields.state.record, (u8)selector);');
    break;
  default:
    throw Error('Unknown battle patch ' + start.toString(16));
  }
  if ([0x1f3540, 0x2159d0, 0x21ebbc].includes(start)) {
    text = '#include "high-attack.h"\n' + text;
  }
  return text;
}
const starts = [0x1f3540, 0x2159d0, 0x21ebbc, 0x6e810, 0x1b902c, 0x1f1218, 0x1f197c, 0x201798, 0x22b1f4, 0x22c78c, 0x230a9c];
module.exports = {patch, starts};
if (require.main === module)
  require('node:fs').writeFileSync(process.argv[2], JSON.stringify(Object.fromEntries(starts.map(at => [at, patch(at)]))));
