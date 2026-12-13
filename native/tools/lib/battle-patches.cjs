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
  if (start === 0x1f1218 || start === 0x1f3540)
    change(/^static const double D_801D00.*;\n/gm, '');
  switch (start) {
  case 0x1f3540:
    change(/g_battle_scene_context->field_607C/g, 'scene_tail()->field_607C');
    change('func_800712C4(g_battle_scene_context);',
           'if (g_battle_scene_context != &lc_expanded_owner) func_800712C4(g_battle_scene_context);');
    break;
  case 0x2159d0:
    change(/^static const .*D_801E66.*;\n/gm, '');
    change('((s32 *)g_battle_command_stream)[0x205] = 0;', 'stream_tail()->length = 0;');
    change(/g_battle_command_stream->(length|cursor|resolution_byte)/g, 'stream_tail()->$1');
    change('stream_base->wait_limit', 'stream_tail()->wait_limit');
    change('stream_ptr->wait_limit', 'stream_tail()->wait_limit');
    change('selected_stream->cursor', 'stream_tail()->cursor');
    change(/(first_marker_ctx|scene_ctx) = g_battle_scene_context;/g, '$1 = scene_tail();');
    change(/g_battle_scene_context->field_60/g, 'scene_tail()->field_60');
    change('        selected_offset = -1;\n        goto next_command;',
           '        if (stream_base != &lc_expanded_stream || (cmd_type != 0 && cmd_type != 255))\n' +
           '            selected_offset = -1;\n        goto next_command;');
    change('    cmd_offset = (s32)battle_command_next_offset((u32)cmd_offset);',
           '    lc_scanning = 1;\n    cmd_offset = (s32)(lc_menu_iterator ? lc_menu_iterator(cmd_offset) : lc_next(cmd_offset, 0));\n    lc_scanning = 0;');
    text = 'unsigned int lc_next(unsigned int, int);\n' + text;
    break;
  case 0x21ebbc:
    change('scan = D_801971F2 +', 'scan = lc_sources +');
    change(/\(u8 \*\)g_scenario_character_records/g, 'lc_enemies');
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
    change('((u16 *)0x801CEF10U)', 'D_801CEF10');
    break;
  case 0x201798:
    change('*(unsigned char **)0x801D0694', 'D_801D0694');
    change('*(unsigned char *)(sourceArt * 0x48 + 0x80187C59)', 'lc_related_class[sourceArt * sizeof(*g_class_records)]');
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
const starts = [0x1f3540, 0x2159d0, 0x21ebbc, 0x6e810, 0x1b902c, 0x1f1218, 0x201798, 0x22b1f4, 0x22c78c, 0x230a9c];
module.exports = {patch, starts};
if (require.main === module)
  require('node:fs').writeFileSync(process.argv[2], JSON.stringify(Object.fromEntries(starts.map(at => [at, patch(at)]))));
