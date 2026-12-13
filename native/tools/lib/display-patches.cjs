'use strict';
// Select only the active caller and its inline helpers from each verified TU.
const {project} = require('./capacity-patches.cjs');
const fs = require('node:fs');
const assert = require('node:assert/strict');

function caller(start, changes) {
  let source = project(start);
  for (const [before, after] of changes) {
    const result = source.replace(before, after);
    assert.notEqual(result, source, 'Missing display caller expression ' + before);
    source = result;
  }
  return source;
}

function luck() {
  return caller(0x8f0d8, [
    ['static inline void draw_member_footer(s32 x, s32 y)',
     'void lc_luck_draw(const CharacterRecord *character);\n' +
     'static inline void draw_member_footer(s32 x, s32 y, const CharacterRecord *character)'],
    ['    army_org_load_4bit_panel_texture(assets->palette + 0x2E0, assets->image + 0x27A8, 16, 8, 2);\n    army_org_draw_panel_icon(x, y, 0x4D);',
     '    if (character) lc_luck_draw(character);\n$&'],
    ['        draw_member_footer(x + 168, y + 3);', '        draw_member_footer(x + 168, y + 3, 0);'],
    ['    draw_member_footer(x + 168, y + 3);', '    draw_member_footer(x + 168, y + 3, &character->record);'],
    ['alignment / (100.0f / 7.0f)', 'alignment * 7 / 100'],
    [/    if \(member >= PLAYER_CHARACTER_TABLE_COUNT\) \{\s+func_0004ef34\(D_801EE4E8,[^]*?\n    \}/,
     '    if (member >= PLAYER_CHARACTER_TABLE_COUNT) {\n        func_0004ef34(D_801EE4E8, x + 54, y + 19);\n    }'],
    [/        func_0004ef34\(character->record.name, x \+ 54, y \+ 19\);\s+func_0004ef34\(\(void \*\)class_get_name\(primary, secondary\), x \+ 148, y \+ 19\);\s+\}/,
     '        func_0004ef34(character->record.name, x + 54, y + 19);\n    }\n    func_0004ef34((void *)class_get_name(primary, secondary), x + 148, y + 19);']
  ]);
}

function alignment() {
  return caller(0x159fd4, [
    [/^static const u8 (D_80214E\w+\[\d+\]) = .*;/gm, 'extern const u8 $1;'],
    ['void stage_map_draw_unit_and_site_selection(Panel *panel, s32 slot);',
     '$&\nvoid lc_alignment_draw(const SelectionDisplayRow *rows, u32 count, u32 first);'],
    ['            label_rows = display_row_count;\n        }\n        }',
     '$&\n        lc_alignment_draw(draw_work.rows, display_row_count, selected_page->indices.bytes.first_index);'],
    ['float fatigue_fraction;', 'u32 fatigue_percent;'],
    ['fatigue_fraction = (float)(s32)digit_selected / 100.0f;', 'fatigue_percent = digit_selected;'],
    ['fatigue_fraction >= 0.7f', 'fatigue_percent >= 70'],
    ['(s32)(fatigue_fraction * 16.0f)', 'fatigue_percent * 16 / 100']
  ]);
}

module.exports = {luck, alignment};
if (require.main === module)
  fs.writeFileSync(process.argv[2], JSON.stringify({luck: luck(), alignment: alignment()}));
