'use strict';
const romSymbols = require('./support/attack-symbols.cjs');
const { parseLayout, loadScope, loadOverflow } = require('./support/linked-layout.cjs');
// Actual exported resolver and battle selector; equipment and damage scoring
// are controlled services. No ROM file is modified.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const layoutPath=process.argv[2]+'.layout.json';
const layout=fs.existsSync(layoutPath)?parseLayout(layoutPath):null;
const sym=a=>layout?layout.sym(a):a;
const m=new FloatMips();m.ram=new Uint8Array(0x800000);
const rawTrap=m.trap.bind(m);m.trap=(pc,fn)=>rawTrap(sym(pc),fn);
m.load(0x80070000,rom.subarray(0x400,0x2f000));
loadScope(m,rom,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
loadScope(m,rom,layout,'ovl_10',0x801ad5a0,0x1f0a30,0x213b10);
loadScope(m,rom,layout,'slab:resource-loader-00213b10',0x801d0840,0x213b10,0x22a280);
loadScope(m,rom,layout,'slab:resource-loader-0022a280',0x801e6fb0,0x22a280,0x23a3a0);
const placement=rom.subarray(0x5dc80,0x5dd00),base=placement.readUInt32BE(24),offset=placement.readUInt32BE(12),end=placement.readUInt32BE(48);
m.load(base,rom.subarray(offset,offset+end-base));
loadOverflow(m,rom,layout);
const stack=0x807ff000,source=0x807d0000,target=source+0x100,out=source+0x400;
m.set('sp',stack);
function call(pc,args){args.slice(0,4).forEach((v,i)=>m.set(['a0','a1','a2','a3'][i],v));args.slice(4).forEach((v,i)=>m.w32(stack+16+i*4,v));m.call(sym(pc));assert.equal(m.get('sp'),stack);return m.get('v0');}
let element=1,item=243,command=45;
m.trap(0x8016fb50,c=>c.set('v0',item)); // spellbook / weapon selection
m.trap(0x8016fa34,c=>c.set('v0',item));
m.trap(romSymbols.equipment_get_element,c=>c.set('v0',element));
m.trap(romSymbols.class_get_row_attack_id,c=>c.set('v0',command));
const resolver=romSymbols.attack_resolve_effective_category;
let resolutions=0;
for(const [id,el,expected,kind] of [[45,1,159,3],[45,2,63,3],[160,1,55,3],[160,2,159,3],[51,3,159,3],[145,1,159,3],[145,2,148,4],[46,1,57,3]]){
 element=el;assert.equal(call(resolver,[out,2,2,id,1,1,1,1,1]),kind);
 assert.equal(m.r8(out),expected,`array ${id}, element ${el}`);resolutions++;
}
element=7;
for(item=249;item<=252;item++)for(const id of [45,160]) {
 assert.equal(call(resolver,[out,2,2,id,1,1,1,1,1]),3);assert.equal(m.r8(out),id===45&&item===249?159:99+item-249);resolutions++;
}
// Best-spell selection must score the remapped attacks, not map only the winner.
m.trap(romSymbols.battle_select_rear_row_first_target_index,c=>c.set('v0',0));
m.trap(romSymbols.battle_roster_lookup_actor,c=>c.set('v0',target));
m.trap(romSymbols.battle_resolve_single_attack_amount,c=>c.set('v0',c.r32(source+0x7c)));
m.trap(romSymbols.battle_actor_find_weapon,c=>c.set('v0',1));
m.w32(source+0x48,2);m.w32(source+0x4c,2);m.w32(source+0x58,6);
command=49;element=1;call(romSymbols.func_0022EF50,[source]);assert.equal(m.r32(source+0x7c),159);assert.equal(m.r8(source+0x78),3);
command=145;call(romSymbols.func_0022EF50,[source]);assert.equal(m.r32(source+0x7c),159);assert.equal(m.r8(source+0x78),3);
console.log(`PASS ${resolutions} exported spell-array resolutions, independent copies, spellbooks, unchanged arrays, strongest-spell scoring and breath-to-spell routing.`);
