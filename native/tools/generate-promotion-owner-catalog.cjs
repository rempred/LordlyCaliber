'use strict';
// Native owner definitions retain the C bindings and known family identities.
// Recompute retail identities and expansion operands from their original inputs.
const fs = require('node:fs');
const {retailRom, sha256} = require('./lib/retail-rom.cjs');
const rom = retailRom(process.argv[2]);
const file = require.resolve('../game/promotion/owners.json');
const catalog = require(file);
catalog.input = 'US Rev 0 owner extents and family identities (559b231), verified by native/tests/class_menu_mips.cjs';
for (const owner of catalog.owners) {
  const bytes = rom.subarray(owner.start, owner.start + owner.size);
  if (!bytes.length || bytes.length !== owner.size) throw Error('Invalid extent for ' + owner.name);
  owner.retailSha256 = sha256(bytes);
}
// Expanded builds retain these owners and assemble only their established
// array/allocation operands. Other screens reuse the old union storage.
const classOwners = require('../game/classes/relocations.json').owners;
catalog.expandedOwners = [0x9b0f0, 0x9bc80, 0xbc984, 0xbedb8, 0xbf458, 0xc01dc].map(start => {
  const owner = classOwners.find(entry => entry.start === start);
  return {name:'func_'+start.toString(16).padStart(8,'0'), start, size:owner.size,
    retailSha256:owner.retailSha256};
});
catalog.expandedOwners.push({name:'func_000ae3f0',start:0xae3f0,size:0x518,
  retailSha256:sha256(rom.subarray(0xae3f0, 0xae908))});
const expandedInstructions = [
  [0xc01dc, [
    // These action gates classify original 81..164 specially. Route both alias
    // paths through one range check, retaining their delay-slot assignments.
    [0xc02bc, 'bnel $v0, $zero, .+32'],
    [0xc02dc, 'addiu $v0, $v1, -81'],
    [0xc02e0, 'sltiu $v0, $v0, 84'],
    [0xc02e4, 'xori $v0, $v0, 1'],
    [0xc038c, 'bnel $v0, $zero, .+32'],
    [0xc03ac, 'addiu $v0, $a0, -81'],
    [0xc03b0, 'sltiu $v0, $v0, 84'],
    [0xc03b4, 'xori $v0, $v0, 1'],
    [0xc0624, 'addiu $v0, $v0, -81'],
    [0xc0628, 'sltiu $v0, $v0, 84']]],
  [0xc3900, [[0xc3d00, 'sltiu $v0, $a0, CLASS_COUNT'],
    // Preserve the original secondary-ID restriction only for retail 42..164.
    // The following existing default-class load becomes the branch delay slot.
    [0xc3abc, 'addiu $v0, $s8, -42'],
    [0xc3ac0, 'sltiu $v0, $v0, 123'],
    [0xc3ac4, 'beq $v0, $zero, .+40']]],
  [0xae3f0, [[0xae3f4, 'addiu $a0, $zero, ARMY_OWNER_BYTES'],
    [0xae41c, 'addiu $a1, $zero, ARMY_OWNER_BYTES']]],
  [0x9b0f0, [[0x9b650, 'lbu $v0, CATEGORY_CLASSES_OFFSET+1($v0)'],
    [0x9b938, 'lhu $a2, CATEGORY_CURRENT_OFFSET($v0)'],
    [0x9b970, 'lhu $a2, CATEGORY_ELIGIBLE_OFFSET($v0)']]],
  [0x9bc80, [[0x9bf28, 'lbu $v1, CATEGORY_CLASSES_OFFSET+1($v0)'],
    [0x9c44c, 'lbu $s3, CATEGORY_CLASSES_OFFSET+1($v0)'],
    [0x9c49c, 'lhu $a2, CATEGORY_CURRENT_OFFSET($v0)'],
    [0x9c4d0, 'lhu $a2, CATEGORY_ELIGIBLE_OFFSET($v0)']]],
  [0xcc828, [[0xcc968, 'lhu $a0, CATEGORY_CLASSES_OFFSET($a1)'],
    [0xccbec, 'lhu $v0, CATEGORY_CLASSES_OFFSET($v0)'],
    [0xccd2c, 'lhu $v0, CATEGORY_CLASSES_OFFSET($v0)'],
    [0xcd120, 'lhu $v0, CATEGORY_CLASSES_OFFSET($v0)'],
    [0xcd2f0, 'lhu $v0, CATEGORY_CLASSES_OFFSET($v1)']]]
];
for (const [start, instructions] of expandedInstructions) {
  const owner = [...catalog.owners, ...catalog.expandedOwners].find(entry=>entry.start===start);
  owner.expandedInstructions = instructions.map(([site, assembly])=>({offset:site-start, assembly}));
}
// Three-instruction indexed reads verified in the original Army code. Sources
// that are replaced by C get their alias references from the linked ELF instead.
for (const [start, sites] of [
  [0xbc984, [0xbc9b0]], [0xbedb8, [0xbee30]], [0xbf458, [0xbf498]],
  [0xc01dc, [0xc02ac, 0xc037c, 0xc0884, 0xc0968]],
  [0xc3900, [0xc396c]], [0xcddf0, [0xce7b8, 0xcefa4]]
]) {
  const owner = [...catalog.owners, ...catalog.expandedOwners].find(entry=>entry.start===start);
  owner.expandedDataReferences = sites.map(site=>({group:'aliases',high:site-start,low:site+8-start,addend:0}));
}
const {member} = require('./lib/accepted-member.cjs');
const accepted = require('../game/accepted/rom-owners.json');
for (const start of [0xc37ec, 0xc3900, 0xcc828, 0xcd3e8]) {
  const owner = catalog.owners.find(o => o.start === start);
  const target = member(accepted, start);
  if (target.text.reduce((n,p) => n+p.size, 0) !== owner.size) throw Error('Promotion owner extent changed');
  owner.acceptedC = true;
}
fs.writeFileSync(file, JSON.stringify(catalog, null, 2) + '\n');
