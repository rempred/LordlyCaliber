'use strict';
// Select C members from the authenticated library at build time. The unchanged
// functions stay in their original owners and are ordinary external calls.
const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {member, authenticated} = require('./accepted-member.cjs');
const catalog = require('../../game/accepted/rom-owners.json');
const native = path.resolve(__dirname, '../..');
const read = name => fs.readFileSync(path.join(native, 'game/promotion', name), 'utf8');
const members = [0xaeb8c, 0xcc828, 0xcd3e8, 0xcddf0, 0xc3900, 0xa4a00, 0x9b0f0, 0x9bc80,
                 0xbc984, 0xbedb8, 0xbf458, 0xc01dc, 0xae3f0, 0x564d0, 0x15e498, 0xbbd50];

// The accepted Army controller predates the shared selection and window
// headers. Bind its field expressions to the same typed layout for all three
// screens. Unexpected fields in a new revision must be reviewed.
function controllerSource(text) {
  const fields = {
    0x64:'preview', 0x78:'cost', 0x80:'requirements', 0x88:'open',
    0x97:'slot', 0x98:'source', 0x99:'page', 0x9b:'answer', 0x9c:'lock',
    0x9d:'category', 0x9e:'cursor_enabled', 0xa0:'purchase',
    0x12c:'request', 0x12e:'progress', 0x130:'display',
    0x134:'cursors[0].page', 0x136:'cursors[0].active', 0x138:'cursors[0].field_04',
    0x13a:'cursors[0].cursor', 0x13c:'cursors[0].previous_cursor',
    0x13e:'cursors[0].previous_page', 0x140:'cursors[0].previous_mode', 0x14d:'cursors[0].mode',
    0x182:'list', 0x184:'row', 0x186:'column', 0x18a:'member.value', 0x18b:'member.bytes.low',
    0x198:'legion_slot', 0x19a:'formation_slot', 0x1a0:'saved_legion_slot', 0x1a2:'saved_formation_slot',
    0x2b0:'position[0]', 0x2b4:'position[1]', 0x5e0:'selection', 0x5e5:'repeat',
    0x5e8:'selected.value', 0x5e9:'selected.bytes.low', 0x5ea:'cursor', 0x5ec:'current', 0x5ed:'error',
    0x609:'speed', 0x60a:'transition', 0x60b:'delay', 0x60c:'enabled', 0x60d:'cancel',
    0x10a4:'prompt[0].action', 0x10a8:'prompt[0].flags', 0x10a9:'prompt[0].visible',
    0x10ac:'prompt[0].message', 0x10b4:'prompt[1].action', 0x10b8:'prompt[1].flags',
    0x10b9:'prompt[1].visible', 0x10c4:'prompt_mode', 0x1bd4:'action', 0x1ded:'category_count',
    0x1dff:'tab_count', 0x1ed0:'animation', 0x24f8:'scale'
  };
  for (let i=0; i<6; ++i) fields[0x5f0 + i*4] = 'motion[' + i + ']';
  for (let i=0; i<10; ++i) {
    fields[0x1e30 + i*16] = 'effects[' + i + '].frame';
    fields[0x1e3f + i*16] = 'effects[' + i + '].visible';
  }
  function field(_, type, base, offset) {
    const at = Number(offset);
    if (at === 0x122 || at === 0x124)
      return 'CONTROLLER(' + base + ')->' + (at === 0x122 ? 'phase' : 'step');
    if (base === 'animation') return '((ClassEffect *)animation)->phase';
    if (at === 8) return '((ClassWindow *)opening_window)->pending';
    if (at < 0x20) {
      const window = type.startsWith('volatile') ? 'volatile ClassWindow' : 'ClassWindow';
      return '((' + window + ' *)' + base + ')->bounds[' + ((at-12)>>2) + ']' +
        (type === 's16' ? '.parts.low' : '.value');
    }
    if (at === 0xa4 || at === 0x1a4) return 'MENUS(' + base + ')->' + (at === 0xa4 ? 'field_A4' : 'saved_18A');
    if (at === 0x18c || at === 0x18e)
      return 'ROSTER_CURSOR(' + base + ')->' + (at === 0x18c ? 'squad' : 'legion');
    assert(fields[at], 'Unknown class controller field ' + offset);
    return 'CONTROLLER(' + base + ')->' + fields[at];
  }
  text = text
    .replace('FIELD(s8, WORK + record_offset, 0x1E3F)', 'CONTROLLER(WORK + record_offset)->effects[0].visible')
    .replace('FIELD(s8, WORK + record_offset, 0x1E3D)', 'CONTROLLER(WORK + record_offset)->effects[0].timer')
    .replace('FIELD(u16, WORK + equipment_offset, 0x1BFE)', '((ClassWorkspace *)(WORK + equipment_offset))->menu.equipment[0]')
    .replace('D_801939DC = pending_cost;\n                STEP(WORK)++;',
             'D_801939DC = pending_cost;\n                {\n' +
             '                    s16 *step = &STEP(WORK);\n                    ++*step;\n                }')
    .replace(/^#define FIELD.*\n/m, '')
    .replace(/FIELD\(([^,]+), ([^,]+), (0x[\dA-F]+|8)\)/g, field)
    .replace(/\*\((s16|u16|s32|float) \*\)\((\w+) \+ (0x[\dA-F]+)\)/g, field)
    .replace(/\b(WORK|menu|workspace|next_workspace|selection|flags|cursor|motion|first|second|view|active|purchase_menu|closing_display|list_display|list_menu)\[(0x[\dA-F]+)\]/g, (expr, base, offset) =>
      fields[Number(offset)] ? field(expr, 'u8', base, offset) : expr)
    .replace(/\(ArmyOrgListCursor \*\)\((\w+) \+ (0x1BDA|0x1BE4)\)/g,
      (_, base, at) => '&CONTROLLER(' + base + ')->' + (at === '0x1BDA' ? 'scroll' : 'saved_scroll'))
    .replace(/\(ArmyOrgMotion \*\)\((\w+) \+ (0x1E[D-F]\w|0x1F10)\)/g,
      (_, base, at) => '&CONTROLLER(' + base + ')->movement[' + ((Number(at)-0x1ed4)/20) + ']')
    .replaceAll('WORK + 0x610', 'CONTROLLER(WORK)->points')
    .replaceAll('animation = WORK + 0x1E50;', 'animation = (u8 *)&CONTROLLER(WORK)->effects[2];');
  return read('class-controller.h') + '\n' + text;
}

function source(start) {
  const {g, symbol} = member(catalog, start);
  let text = authenticated(native, g.source, g.sourceSha256).toString().replace(/\r\n/g, '\n');
  function change(from, to) {
    const updated = text.replace(from, to);
    assert.notEqual(updated, text, 'Missing C patch anchor in ' + symbol + ': ' + from);
    text = updated;
  }
  if (start === 0x564d0) {
    // The keys are immutable during expansion. Read only the selected bank.
    text = '#include "common/bcopy.h"\n#include "common/types.h"\n' +
      'typedef struct { s32 key[21]; } TextBanks;\nextern const TextBanks D_80190E4C;\n' +
      'void *resource_alloc(u32);\nvoid *resource_free(void *);\n' +
      'u8 *func_000559f8(u8 *, s32, s32);\ns32 panel_expand_text_substitutions(u8 *, u8 *, const u8 *);\n' +
      text.match(/^static (void func_000564d0\([^;]+\)\n\{[^]*?\n\})/m)[1];
    change('    TextBanks banks = D_80190E4C;\n', '');
    change('func_000559f8(original, banks.key[bank], entry);',
      'if (bank == 5) {\n        if (entry == 256) entry = 224;\n' +
      '        else if ((u32)entry - 165U < 91U) entry += 60;\n    }\n' +
      '    func_000559f8(original, D_80190E4C.key[bank], entry);');
    return text;
  }
  // Only ordinary top-level definitions are projected. Keep the inline helpers
  // and declarations needed by this member. The source digest pins the grammar.
  if (g.tuId) {
    let found = 0;
    text = text.replace(/^(?:static )?((?:void|int|s32|u32|u16|u8|s16|s8|f32) (\w+)\([^;{}]*\))\s*\{[^]*?^\}/gm,
      (body, prototype, name) => {
        if (name !== symbol) return prototype + ';';
        found++;
        return body.replace(/^static /, '');
      }).replace(/^static (?=(?:s32|u8|void) \w+\([^;{}]*\);)/gm, '');
    assert.equal(found, 1, symbol);
  }
  if (start === 0x15e498) {
    change('    u8 class_id;\n    u8 secondary_class_id;', '    u32 class_id;\n    u8 secondary_class_id;');
    change('class_id = 0xE0;', 'class_id = 256;');
    return text;
  }
  text = '#include "class_menu_config.h"\n' + text;
  if ([0xaeb8c, 0xcc828, 0xcd3e8, 0xcddf0].includes(start))
    change(/0x01E39C4EU?/g, 'LC_PROMOTION_KEY');
  switch (start) {
    case 0xbbd50:
      change('CLASS_BYTES[index][0]', 'lc_class_lines[index].flags');
      break;
    case 0xae3f0:
      change(/0x2528/g, 'LC_ARMY_BYTES');
      break;
    case 0xcc828:
      change('((u16 *)(menu + 0x1BEE))[list->position]', 'CLASS_WORK->classes.ids[list->position]');
      change(/ROW_INDEX\(WORK, ([^)]+)\)/g, 'CLASS_WORK->classes.ids[$1]');
      change(/CATEGORY\(WORK\)/g, 'CLASS_WORK->tabs.ids[CLASS_WORK->menu.category]');
      change('(WORK + new_category)[0x1E00]', 'CLASS_WORK->tabs.ids[new_category]');
      change('(u16)army_org_get_class_change_family(WORK[0x5E9])',
             '((u32)army_org_get_class_change_family((u8)CLASS_WORK->menu.selected) >> 16)');
      break;
    case 0xcd3e8:
      change('FIELD(u16, class_list, 0x1C0E) & 0x7F', 'first_purchase_class()');
      break;
    case 0xc3900:
      change(/static inline s32 class_masks_compatible[^]*?^\}/m, '');
      change('class_masks_compatible((u8)current, new_class)', 'army_org_class_change_masks_compatible((u8)current, new_class)');
      change('(u8)current >= 0x2A', '(u32)current - 42U < (LC_CLASS_COUNT > 81 ? 123U : 214U)');
      change('new_class < 0x51', 'new_class < LC_CLASS_COUNT');
      break;
    case 0xc01dc:
      change(/    \/\* Test for the empty ID[^]*?(?=    \/\* A requested workspace lock)/,
        read('member-selection.c'));
      change('c->primary_class_id >= 81', '(u32)c->primary_class_id - 81U < 84U');
      change(/D_80187C59\[([^\]]+)\]\[0\]/g, 'g_class_records[$1].related_class_id');
      break;
    case 0xa4a00:
      change(/        \/\*\n         \* Both class passes[^]*?(?=        \/\*\n         \* Bit 0x01)/,
             '        lc_class_render_rows((ClassMatrices *)buffer);\n');
      change(/                    if \(\(entry->index & 0x7F\)[^]*?func_000a7360\(entry->index & 0x7F\);/,
        '                    DRAW_COLOR = class_draw_style(((ClassProjection *)STATE)->rows[i].choice, PROJECTION->field_5E8);\n' +
        '                    army_org_set_indexed_panel_color(DRAW_COLOR);\n' +
        '                    func_000a7360(((ClassProjection *)STATE)->rows[i].choice & LC_CLASS_MASK);');
      text = read('class-render-rows.c') + '\n' + text;
      break;
    case 0x9b0f0:
    case 0x9bc80:
      change(/\(g_army_org_workspace \+ (?:slot \* 2|2 \* slot)\)\[0x1BEF\]/g, '(u8)CLASS_WORK->classes.ids[slot]');
      for (const [offset, list] of [['1C2E', 'current'], ['1C6E', 'eligible']])
        changeAllCounts(offset, list);
      if (start === 0x9bc80) {
        const panel = text.indexOf('static inline void draw_scrolling_class_panel');
        const begin = text.indexOf('    load_panel_numbers();', panel);
        const end = text.indexOf('    {\n        CombatDrawCommand *p', begin);
        assert(panel > 0 && begin > panel && end > begin);
        text = text.slice(0, begin) + '#if LC_FAMILY_TABS\n    lc_category_tabs(x, y, alpha);\n#else\n' +
               text.slice(begin, end) + '#endif\n' + text.slice(end);
        text = '#include "class_menu_config.h"\n#if LC_FAMILY_TABS\n' + read('category-tabs.c') + '\n#endif\n' + text;
      }
      break;
  }
  function changeAllCounts(offset, list) {
    const expression = '((u16 *)((u32)g_army_org_workspace + ((u32)slot << 1)))[0x' + offset + ' / 2]';
    assert(text.includes(expression));
    text = text.replaceAll(expression, 'CLASS_WORK->' + list + '.counts[slot]');
  }
  if (start === 0xaeb8c) {
    change(/D_801939D5 = \(s8\) \*\(u16 \*\)\(g_army_org_workspace \+ 0x18C\);\n\s*D_801939D6 = [^;]+;/,
      '{\n                            ArmyOrgSelection *selection = (ArmyOrgSelection *)g_army_org_workspace;\n' +
      '                            u16 *squad = &selection->squad;\n' +
      '                            u16 *legion = &selection->legion;\n' +
      '                            D_801939D5 = (s8)*squad;\n' +
      '                            D_801939D6 = (s8)*legion;\n                        }');
  }
  if (start === 0xae3f0) {
    change(/        u8 \*member = g_army_org_workspace[^;]*;\n/, '');
    change(/            member\[ARMY_ORG_OFFSETOF.*\n            member--;/,
           '            squad->members[slot] = ARMY_ORG_EMPTY_SLOT;');
    change(/        u8 \*squad_slot = g_army_org_workspace[^;]*;\n/, '');
    change(/            squad_slot\[ARMY_ORG_OFFSETOF.*\n            squad_slot--;/,
           '            legion->squads[slot] = ARMY_ORG_EMPTY_SLOT;');
    change(/        u8 \*lists, \*slots, \*indices;[^]*?(?=\n    \}\n    func_000b3438)/,
           read('initialize-cursors.c').trimEnd());
    change(/\(g_army_org_workspace \+ index\)\[0x2C8\]/, 'CONTROLLER(g_army_org_workspace)->order[index]');
    change(/    MENU_WORK->field_18A = g_army_org_workspace[^]*?(?=    \*\(u16 \*\)\(g_army_org_workspace \+ 0x1A4\))/,
           '    reset_class_selection(ROSTER_CURSOR(g_army_org_workspace));\n');
    change(/        u8 \*entry = g_army_org_workspace \+ index \* 16;\n        entry\[0x1E3F\] = 0;/,
           '        CONTROLLER(g_army_org_workspace)->effects[index].visible = 0;');
    text = controllerSource(text);
  }
  if ([0xbedb8, 0xbf458, 0xc01dc].includes(start)) {
    change(/^#define (ITEM_VALUES|INVENTORY_RECORDS|CLASS_EQUIPMENT_SELECTORS).*\n/gm, '');
    change(/CLASS_EQUIPMENT_SELECTORS\[/g, 'g_army_org_default_equipment_getters[');
    if (start === 0xbedb8) {
      change('extern struct {\n    u8 pad[4];\n    u16 state;\n} *D_800C4BBC;',
        'typedef struct PurchaseState { void *parent; u16 state; } PurchaseState;\n' +
        'extern struct { PurchaseState *current; u16 state; } *D_800C4BBC;');
      change('u8 *state = *(u8 **)D_800C4BBC->pad;', 'PurchaseState *state = D_800C4BBC->current;');
      change('*(u16 *)(state + 4)', 'state->state');
    }
  }
  if (start === 0xbbd50 || start === 0xbc984) {
    change(/^#define (GROUP_STATE|CLASS_BYTES).*\n/gm, '');
    change(/GROUP_STATE->/g, 'ARMY_ORG_WORKSPACE->');
    change('((u8 *)0x801EF3B8)[primary]', 'lc_named_class_map[primary]');
    change('((CharacterClassRecord *)0x80187C14U)[primary]', 'g_class_records[primary]');
  }
  if (start === 0x9b0f0 || start === 0x9bc80) {
    change(/static inline void draw_inventory_panel[^]*?^\}/m, '');
  }
  if (start === 0xa4a00) change(/^#define LIST_MEMBER.*\n/m, '');
  if ([0xcc828, 0xcd3e8, 0xcddf0].includes(start)) text = controllerSource(text);
  return text;
}
if (require.main === module)
  fs.writeFileSync(process.argv[2], JSON.stringify(Object.fromEntries(members.map(id => [id, source(id)]))));
module.exports = {members, source};
