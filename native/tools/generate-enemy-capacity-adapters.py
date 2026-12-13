"""Generate narrowly adapted C from byte-qualified accepted source owners.

The bindings input is produced by parent tools/enemy_capacity_bindings.py. All
source hashes and edit counts are checked. Generated files are maintained here;
no upstream Decomp checkout or compiled object is part of the product inputs.
"""
from pathlib import Path
import argparse
import hashlib
import os
from accepted_members import AcceptedMembers
import json
import re

NATIVE = Path(__file__).resolve().parents[1]
ROOT = NATIVE.parent.parent
parser = argparse.ArgumentParser()
parser.add_argument('--bindings', type=Path, required=False)
args = parser.parse_args()

# Exact source edits. Shared routines retain the player's retail type test.
EDITS = {
    'squad_supply_end': [('member >= 100', 'lc_enemy_is_soldier(member)', 1),
                         ('member < 100', '!lc_enemy_is_soldier(member)', 1)],
    'func_00128E80': [
        ('func_80093380(D_801F0BD8, 200);', 'func_80093380(D_801F0BD8, 100 + LC_ENEMY_HANDLES);', 1),
        ('for (character_index = 1; character_index < 100; character_index++) {\n        if (g_scenario_character_records[character_index].secondary_class_id == 0)',
         'for (character_index = 1; character_index < LC_ENEMY_HANDLES; character_index++) {\n        if (lc_enemy_types[character_index] != LC_MEMBER_ORDINARY)', 1),
        ('source_index < 50', 'source_index < LC_TOTAL_SOURCES', 1),
        ('if (member_index != 0 && (member_index = g_squad_records[source_index].members[member_slot]) < 100)\n                        (*(u8 *)',
         'if (member_index != 0 && !lc_enemy_is_soldier(member_index))\n                        (*(u8 *)', 1)],
    'stage_clear_scenario_squad': [('''                if (member_index >= 100) {
                    D_8019532C[member_index] = 0;
                    D_80195480[member_index] = 0;
                } else {
                    func_80093380(&g_scenario_character_records[member_index], 52);
                }''', '                lc_enemy_release(member_index);', 1)],
    'stage_cleanup_runtime_units_and_enemies': [('''    index = 1;
    /* An integer base preserves the shared address before both byte offsets.
       Pointer CSE instead folds the base into a cursor and drops a retail instruction. */
    /* The character cursor starts at slot 1 and the flag cursor at its +0x33 status byte. */
    address = (u32)g_scenario_character_records;
    status_flags = (u8 *)(address + 0x67);
    character_bytes = (u8 *)(address + 0x34);
    for (; index < 99; index++) {
        memset_00023780(character_bytes, 0x34);
        character_bytes += 0x34;
        /* Keep the flag publication after the clear call, as in the ROM. */
        *status_flags &= 0x7F;
        status_flags += 0x34;
    }

    for (index = 119; index >= 0; index--) {
        D_801953F4[index] = 0;
    }''', '    lc_enemy_clear_members();', 1),
        ('index < 50', 'index < LC_TOTAL_SOURCES', 1)],
    'func_001960A8': [
        ('((((*(u8 *)((s8 *)(cursor0) + (0))) * 4) + 0x801F0000)) + (0xCB0)',
         '((((*(u8 *)((s8 *)(cursor0) + (0))) * 4) + (u32)g_map_unit_ptrs))', 1),
        ('(u8 *)0x80187C42', 'D_80187C42', 1),
        ('(u8 *)0x80187C44', 'D_80187C44', 1),
        ('(u8 *)0x80187C46', 'D_80187C46', 1),
        ('(u8 *)0x80187C48', 'D_80187C48', 1),
        ('memset_00023780((void *)((u32)g_scenario_character_records), 0x1450);', 'lc_enemy_reset();', 1),
        ('memset_00023780((void *)((u32)g_squad_records + 0x2EE), 0x1F4);',
         'memset_00023780((void *)((u32)g_squad_records + 0x2EE), LC_ENEMY_SAVE_SOURCES * 25);', 1),
        ('memset_00023780((void *)((u32)D_801F2700), 0xF00);',
         'memset_00023780((void *)((u32)D_801F2700), LC_ENEMY_SAVE_SOURCES * 192);', 1),
        ('memset_00023780((void *)((u32)D_801F0D28), 0x50);',
         'memset_00023780((void *)((u32)D_801F0D28), LC_ENEMY_SAVE_SOURCES * 4);', 1),
        ('index < 0x32', 'index < LC_TOTAL_SOURCES', 1)],
    'stage_squad_get_movement_type': [('member_or_class_id >= 100', 'lc_member_is_soldier(source_record[0] - 1, member_or_class_id)', 1)],
    'map_unit_init_from_squad': [('member_index >= 100', 'lc_member_is_soldier(squad_source_index, member_index)', 1)],
    'map_unit_defeat_and_cleanup': [('value >= 100', 'lc_member_is_soldier(FIELD(unit, u8, 4), value)', 1)],
    'func_0012E7E8': [('member_index >= 100', 'lc_member_is_soldier(unit->source_index, member_index)', 1)],
    'func_0012DA10': [('member_index >= 100', 'lc_member_is_soldier(source_index, member_index)', 1)],
    'func_0012F530': [('member >= 100', 'lc_member_is_soldier(source_index, member)', 2)],
    'func_001305B4': [('value >= 100', 'lc_member_is_soldier(id, value)', 2)],
    'stage_squad_has_living_member': [('member_index >= 100', 'lc_member_is_soldier(squad_source_index, member_index)', 3)],
    'func_0012F010': [('member_index >= 100', 'lc_member_is_soldier(squad_source_index, member_index)', 1)],
    'map_unit_trim_legion_to_soldier_capacity': [('member_id >= 100', 'lc_member_is_soldier(unit->source_index, member_id)', 1)],
    'func_0014F300': [('member_index < 100', '!lc_member_is_soldier(squad_source_index, member_index)', 1)],
    'func_00123E38': [('member < 100', '!lc_enemy_is_soldier(member)', 2),
                     ('*(u16 *)(row + member * 2 + 0x532C)', 'lc_enemy_soldier_hp[member]', 1),
                     ('row[member + 0x5480]', 'lc_enemy_soldier_state[member]', 2)],
    'func_00124018': [('member < 100', '!lc_enemy_is_soldier(member)', 2),
                     ('D_8019532C[99]', 'lc_enemy_soldier_max_hp', 1)],
    'func_00124328': [('member < 100', '!lc_enemy_is_soldier(member)', 2)],
    'eset_evaluate_section3_condition': [('member_index >= 100', 'lc_enemy_is_soldier(member_index)', 1)],
    'func_0021B0A0': [('scenario_member_index < 0x64U', '!lc_enemy_is_soldier(scenario_member_index)', 1),
                     ('((scenario_member_index * 0x34) + 0x80190000) + 0x5578',
                      '(lc_enemy_characters[scenario_member_index] + 0x18)', 1)],
    'battle_roster_write_back_members': [
        ('member_index < 100', '!lc_member_is_soldier(squad_source_index, member_index)', 1),
        ('} else {\n                special_member_pool->hp[member_index - 100] = actor->hp;',
         '''} else if (squad_source_index >= 30) {
                lc_enemy_soldier_hp[member_index] = actor->hp;
                if (battle_actor_is_absent_or_has_flag_0(actor) == 0 &&
                    battle_actor_has_flag_1(actor) != 0)
                    lc_enemy_soldier_state[member_index] |= 4;
                else
                    lc_enemy_soldier_state[member_index] &= 0xFB;
            } else {
                special_member_pool->hp[member_index - 100] = actor->hp;''', 1)],
    'func_002ACA3C': [('squad_source->members[member_slot] < 100U', '!lc_enemy_is_soldier(squad_source->members[member_slot])', 1)],
    'func_00153898': [
        ('u8 index = raw < 100 ? raw : 0;',
         'u8 index = (u8)alternate == 0 ? (raw < 100 ? raw : 0) : (!lc_enemy_is_soldier(raw) ? raw : 0);', 1),
        ('else character = &g_scenario_character_records[index];',
         'else character = (CharacterRecord *)lc_enemy_characters[index];', 1),
    ],
    'func_0023B048': [
        ('''void func_0023B048(void)
{
    int previous_group = g_battle_side1_source.squad_index;
    int level = D_801936AC;
    unsigned group;
    int offset;
    unsigned index;
    int member_index;
    SquadRecord *squad;
    CharacterRecord *character;

    for (group = 49, offset = 49 * 25; group >= 30; group--, offset -= 25) {
        if (!(*(u8 *)(0x80190000 + offset + 0x71F1) & 1))
            break;
    }
    if (D_801936E0 && D_801936A7 == 63)
        level += 15;
    g_battle_side1_source.squad_index = group;
    squad = &g_squad_records[(u8)group];
    memset_00023780(squad, 25);
    squad->flags = 0x81;
    if (previous_group == 1) {
        for (index = 0; index < 120; index++)
            if (!(((u8 *)0x801954E4)[index] & 1))
                break;
        ((u16 *)0x801953F4)[index] = D_801953F2;
        ((u8 *)0x801954E4)[index] = 1;
        member_index = index + 100;
    } else {
        for (character = g_scenario_character_records + 1; character->primary_class_id; character++)
            ;
        character_build_from_class(character, previous_group, level, 0, 0);
        member_index = character - g_scenario_character_records;
    }
    squad->members[1] = member_index;
    if (D_801936E0) {
        if (D_801936A7 == 63)
            squad->positions[1] = 7;
        else
            squad->positions[1] = 4;
    } else {
        squad->positions[1] = 4;
    }
}''',
         '''extern void lc_capacity_neutral_construct(void);
void func_0023B048(void)
{
    lc_capacity_neutral_construct();
}''', 1),
    ],
}
# These owners express enemy record pointers through a shared numeric high half.
# Replace only their enemy row expression and its verified enemy field offsets;
# player and other shared-global arithmetic stays intact.
ROWS = {'map_unit_defeat_and_cleanup': ('value', 1), 'func_0014F300': ('member_index', 1),
        'func_00123E38': ('member', 2), 'func_00124018': ('member', 4),
        'func_00124328': ('member', 2), 'squad_supply_end': ('member', 4)}
FIELD_COUNTS = {
    'map_unit_defeat_and_cleanup': {'0x5578': 1},
    'func_0014F300': {'0x5571': 1, '0x5572': 1},
    'func_00123E38': {'0x5578': 1, '0x5593': 2},
    'func_00124018': {'0x5578': 10, '0x5576': 4},
    'func_00124328': {'0x5578': 2, '0x5592': 4},
    'squad_supply_end': {'0x5578': 3, '0x5576': 2, '0x5592': 2, '0x5593': 1},
}

def replace(text, old, new, count, name):
    assert text.count(old) == count, (name, old, text.count(old), count)
    return text.replace(old, new)

output = NATIVE / 'game/scenarios/capacity'
output.mkdir(exist_ok=True)
catalog = []
members = AcceptedMembers(NATIVE)
prior = {Path(o['adaptedSource']).stem.lower(): o for o in json.loads((output / 'owners.json').read_bytes())['owners']}
rom = bytearray(Path(os.getenv('LORDLY_TEST_ROM', ROOT / 'Ogre Battle 64 - Person of Lordly Caliber (U) [!].v64')).read_bytes())
if rom[:4] == bytes.fromhex('37804012'):
    rom[::2], rom[1::2] = rom[1::2], rom[::2]
assert hashlib.sha256(rom).hexdigest() == '571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a'
for name, edits in EDITS.items():
    old = prior[name.lower()]
    owner = members.member(old['start'])
    if owner.get('tuId'):
        # The supply adapter intentionally owns three consecutive entries.
        cursor = old['start']
        for entry in old.get('entryPoints') or [old]:
            assert entry['start'] == cursor
            item = members.member(cursor)
            for part in item['parts']:
                assert part['start'] == cursor and part['address'] == old['address'] + cursor - old['start']
                assert hashlib.sha256(rom[cursor:cursor+part['size']]).hexdigest() == part['sha256'].lower()
                cursor += part['size']
        assert cursor == old['start'] + old['size']
        assert hashlib.sha256(rom[old['start']:cursor]).hexdigest() == old['retailSha256']
        data = members.authenticated(old['adaptedSource'], old['adaptedSha256'])
        symbols = old['symbols']
        if args.bindings:
            supplied = json.loads((args.bindings / name / 'bindings.json').read_bytes())
            assert supplied['start'] == old['start'] and supplied['size'] == old['size']
            assert supplied['sourceSha256'].upper() == owner['sourceSha256']
            symbols = supplied['symbols']
        adapted = members.bind_prototypes(data, symbols)
        if adapted != data:
            (NATIVE / old['adaptedSource']).write_bytes(adapted)
        old['adaptedSha256'] = hashlib.sha256(adapted).hexdigest()
        catalog.append(dict(old, source=owner['source'], sourceSha256=owner['sourceSha256'].lower(),
                            headers=members.adaptation_headers(old), symbols=symbols))
        continue
    if args.bindings:
        metadata = json.loads((args.bindings / name / 'bindings.json').read_text())
        metadata['source'] = metadata['source'].replace('\\', '/')
        assert metadata['source'] == owner['source']
        assert metadata['sourceSha256'].upper() == owner['sourceSha256']
    else:
        code_parts = [p for p in owner['parts'] if p.get('code')]
        if old.get('entryPoints'):
            code_parts = [p for entry in old['entryPoints'] for p in members.member(entry['start'])['parts']]
        start = min(p['start'] for p in code_parts)
        end = max(p['start'] + p['size'] for p in code_parts)
        metadata = dict(source=owner['source'], start=start, size=end - start, address=owner['address'],
                        sourceSha256=owner['sourceSha256'].lower(),
                        retailSha256=hashlib.sha256(rom[start:end]).hexdigest(),
                        symbols=owner['bindings'])
        if name == 'squad_supply_end':
            metadata['entryPoints'] = [
                dict(name='func_00124520', start=0x124520),
                dict(name='func_0012469C', start=0x12469c),
                dict(name='func_00124B98', start=0x124b98),
            ]
    if owner['headers']:
        metadata['headers'] = owner['headers']
    source = NATIVE / metadata['source']
    assert hashlib.sha256(source.read_bytes()).hexdigest() == metadata['sourceSha256']
    text = source.read_text(encoding='utf-8')
    for old, new, count in edits:
        text = replace(text, old, new, count, name)
    if name in ROWS:
        variable, count = ROWS[name]
        text = replace(text, f'(u8 *)0x80190000 + {variable} * 52',
                       f'lc_enemy_characters[{variable}]', count, name)
        for old, count in FIELD_COUNTS[name].items():
            text = replace(text, old, f'0x{int(old, 16) - 0x5560:X}', count, name)
    text = (f'/* Generated by native/tools/generate-enemy-capacity-adapters.py from\n'
            f' * byte-qualified {metadata["source"].replace(chr(92), "/")}.\n'
            f' * Enemy tagged handles; player behavior and other fields preserved.\n */\n'
            '#include "enemy-capacity.h"\n'
            'extern unsigned short lc_enemy_soldier_max_hp;\n' + text)
    target = output / (name + '.c')
    target.write_text(text.rstrip() + '\n', encoding='utf-8', newline='\n')
    metadata['adaptedSource'] = target.relative_to(NATIVE).as_posix()
    metadata['adaptedSha256'] = hashlib.sha256(target.read_bytes()).hexdigest()
    for entry in metadata.get('entryPoints', []):
        names = set(re.findall(r'\b' + re.escape(entry['name']) + r'\b', text, re.IGNORECASE))
        assert len(names) == 1, (name, entry, names)
        entry['name'] = names.pop()
    catalog.append(metadata)
(output / 'owners.json').write_text(json.dumps(dict(generator='native/tools/generate-enemy-capacity-adapters.py',
                                                  owners=catalog), indent=2) + '\n', encoding='utf-8', newline='\n')
print(f'Generated {len(catalog)} qualified capacity adapters.')
