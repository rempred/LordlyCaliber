'use strict';
// Qualify the same C owners and allocations used at export, without a private ROM.
const path = require('node:path'), fs = require('node:fs'), assert = require('node:assert/strict');
const {member} = require('./accepted-member.cjs');
const {patch} = require('./battle-patches.cjs');
const compile = require('./compile-owned-c.cjs');
const catalog = require('../../game/accepted/rom-owners.json');
const native = path.resolve(__dirname, '../..');
const read = file => fs.readFileSync(path.join(native, 'game', file), 'utf8');
const hash = b => require('node:crypto').createHash('sha256').update(b).digest('hex');
const common = ['common/types.h', 'game/battle_roster_types.h', 'game/battle_roster_record.h', 'game/battle_scene.h'];
const headers = common.map(name => catalog.sources.flatMap(g => g.headers.filter(h => h.path === 'include/' + name))[0]);

function build(work, name, source, address, size, bindings, at) {
  let include = headers, inlineTables = false;
  const sections = {'.text':address};
  if (at) {
    const {g, symbol, tables} = member(catalog, at);
    include = g.headers;
    bindings = {...g.bindings, ...bindings};
    for (const [key, ranges] of Object.entries(g.targetRanges))
      if (key !== symbol) bindings[key] = ranges[0].address;
    for (const [key, rows] of Object.entries(g.dataSymbols || {}))
      for (const r of rows) bindings[r.symbol] = g.sections[key] + r.offset;
    for (const r of g.bssContract?.commonSymbols || []) bindings[r.symbol] = r.vramNumber;
    if (tables.length && at === 0x21ebbc && address >= 0x80400000) {
      inlineTables = true;
      sections['.rodata'] = tables[0].address;
    }
  }
  source = source.replace('#include "high-attack.h"', read('tools/high-attack.h'));
  const b = compile(native, {name, headers:include, sections, inlineTables, bindings}, source, work);
  const bytes = b.linked['.text'].bytes;
  assert(bytes.subarray(size).every(x => !x), name + ' exceeds ' + size + ' (' + bytes.length + ')');
  const result = Buffer.alloc(size);
  bytes.copy(result);
  return result;
}

const state = {
  lc_expanded_owner:0x8044a820, lc_owner_tail:0x80443820,
  lc_expanded_stream:0x80450000, lc_expanded_tail:0x80449000,
  lc_terminal_state:0x800c4c26, lc_high_water:0x80440024,
  lc_round_mode:0x80440028, lc_menu_iterator:0x8044002c,
  lc_sources:0x80440030, lc_enemies:0x80440034, lc_scanning:0x80440038, lc_next:0x80440400
};
const command = {lc_command_sizes:0x801e5c70, lc_load_high_attack:0x800a4b00,
  lc_reserve:0x80440040, lc_load_overrides:0x800a4c00, lc_override:0x80460040,
  lc_expanded_stream:state.lc_expanded_stream, lc_expanded_tail:state.lc_expanded_tail};
const cache = {osInvalICache:0x800900c0, osInvalDCache:0x80090010};
const builder = (work, high, overrides) => build(work, 'command_' + Number(high) + Number(overrides),
  (high ? '#define LC_HIGH_ATTACK\n' : '') + (overrides ? '#define LC_OVERRIDES\n' : '') +
  read('art/battle-command.c'), 0x801d98f4, 1544, command, 0x21cbc4);

function animation(work) {
  const loader = build(work, 'override_loader',
    '#define LC_MAGIC 0x4f42534f\n#define LC_VERSION 0x30040\n#define LC_BYTES 2048\n#define LC_ROM 0x27b0000\n' +
    read('tools/battle-loader.c'), 0x800a4c00, 256, {...cache, lc_module:0x80460000});
  const module = Buffer.alloc(2048);
  module.write('OBSO');
  [3,0x40,8,128,0,0].forEach((v,i) => module.writeUInt16BE(v,4+i*2));
  [0x800,0x40,0x400,1].forEach((v,i) => module.writeUInt32BE(v,0x10+i*4));
  build(work,'override_lookup',read('art/animation-override.c'),0x80460040,960,
    {lc_overrides:0x80460400,lc_override_count:0x8046000c}).copy(module,64);
  const code = {loader, module, insert:builder(work,false,true), combined:builder(work,true,true)};
  for (const at of [0x201798,0x22b1f4,0x22c78c,0x230a9c]) {
    const {symbol,text} = member(catalog,at);
    code[symbol] = build(work,symbol,patch(at),text[0].address,text.reduce((n,r)=>n+r.size,0),
      {lc_related_class:0x80187c59},at);
  }
  return code;
}

function highAttack(work) {
  const base=0x80440000, module=Buffer.alloc(0x5000);
  [0x4f424853,23,0x80450000,0xffff9810,546,0x940,0x801b0000,0x80210000]
    .forEach((v,i)=>module.writeUInt32BE(v,i*4));
  const refs = require('../../game/tools/high-attack-references.json');
  assert.equal(refs.length,546);
  refs.forEach(([pc,word],i)=>{
    module.writeUInt32BE(Number(pc),0x940+i*8);
    module.writeUInt32BE(Number(word),0x944+i*8);
  });
  const globals={...state,g_battle_scene_context:0x801ce8bc,g_battle_command_stream:0x801ce8c0,
    lc_command_sizes:command.lc_command_sizes,lc_installed:base+32,lc_references:base+0x940,
    lc_reference_count:base+16,lc_iterator_active:0x801d9744};
  build(work,'layout',read('tools/high-attack-layout.c'),base+64,0x3c0,globals).copy(module,64);
  build(work,'stream',read('tools/high-attack-stream.c'),base+0x400,0x200,globals).copy(module,0x400);
  const loader=build(work,'high_loader',
    '#define LC_HIGH_ATTACK\n#define LC_MAGIC 0x4f424853\n#define LC_VERSION 23\n'+read('tools/battle-loader.c'),
    0x800a4b00,108,{lc_module:base,lc_battle_dma:0x800a020c});
  const continuation=build(work,'high_dma',
    '#define LC_CONTINUATION\n#define LC_BYTES 0x5000\n#define LC_ROM 0x27a0000\n'+read('tools/battle-loader.c'),
    0x800a020c,192,{...cache,lc_module:base});
  const code={module,loader,continuation,insert:builder(work,true,false)};
  for(const [name,at,offset,capacity] of [['cleanup',0x1f3540,0x600,0x340],
       ['interrupt',0x2159d0,0x1b00,0x500],['playback',0x21ebbc,0x2000,0x3000],['iterator',0x21c970,0x400,0]]) {
    const {symbol,text}=member(catalog,at);
    if(capacity) build(work,name,patch(at),base+offset,capacity,state,at).copy(module,offset);
    const prefix=capacity?'#define LC_OWNER '+symbol+'\n':'#define LC_ITERATOR\n';
    code[name]=build(work,name+'_entry',prefix+read('tools/high-attack-entry.c'),text[0].address,
      text.reduce((n,p)=>n+p.size,0),{lc_load_high_attack:command.lc_load_high_attack,lc_run:base+offset,lc_next:state.lc_next},at);
  }
  return code;
}
module.exports={animation, highAttack, hash};
