'use strict';
const romSymbols = require('./support/attack-symbols.cjs');
const { parseLayout, loadScope, loadOverflow } = require('./support/linked-layout.cjs');
// Exported attack hooks and original amount kernel in isolated RAM.
// Context services are controlled traps; animation playback and console boot
// are not simulated. Private RAM changes below do not modify either ROM file.
const fs = require('node:fs'), assert = require('node:assert/strict');
const {FloatMips} = require('./float-mips.cjs');
function read(path) { const b=fs.readFileSync(path);if(b.readUInt32BE(0)===0x37804012)b.swap16();return b; }
const original=read(process.argv[2]), built=read(process.argv[3]);
const layoutPath=process.argv[3]+'.layout.json';
const builtLayout=fs.existsSync(layoutPath)?parseLayout(layoutPath):null;
const h=built.subarray(0x27c5300,0x27c5360);
assert.equal(h.subarray(0,8).toString(),'LCATK001');
const records=h.readUInt32BE(28), settings=h.readUInt32BE(32), stack=0x807ff000,
      source=0x807d0000, target=source+0x100;
const f=Math.fround, bits=new DataView(new ArrayBuffer(4));
function floatBits(n){bits.setFloat32(0,n);return bits.getUint32(0);}
function machine(rom, layout) {
  const m=new FloatMips();m.ram=new Uint8Array(0x800000);
  const sym=a=>layout?layout.sym(a):a;
  m._sym=sym;
  const rawTrap=m.trap.bind(m);m.trap=(pc,fn)=>rawTrap(sym(pc),fn);
  m.load(0x80070000,rom.subarray(0x400,0x2f000));
  loadScope(m,rom,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
  loadScope(m,rom,layout,'ovl_10',0x801ad5a0,0x1f0a30,0x213b10);
  loadScope(m,rom,layout,'slab:resource-loader-00213b10',0x801d0840,0x213b10,0x22a280);
  loadScope(m,rom,layout,'slab:resource-loader-0022a280',0x801e6fb0,0x22a280,0x23a3a0);
  if(rom===built){
    const p=rom.subarray(0x5dc80,0x5dd00);const base=p.readUInt32BE(24),at=p.readUInt32BE(12),end=p.readUInt32BE(48);
    m.load(base,rom.subarray(at,at+end-base));
    loadOverflow(m,rom,layout);
  }
  m.set('sp',stack);
  return m;
}
const m=machine(built, builtLayout), retail=machine(original, null);
function call(c,pc,args){args.slice(0,4).forEach((v,i)=>c.set(['a0','a1','a2','a3'][i],v));args.slice(4).forEach((v,i)=>c.w32(stack+16+4*i,v));c.call(c._sym(pc));assert.equal(c.get('sp'),stack);return c.get('v0');}
for(let id=1;id<159;++id)assert.equal(call(m,romSymbols.battle_attack_id_to_effect_id,[id]),call(retail,romSymbols.battle_attack_id_to_effect_id,[id]),`retail spell index ${id}`);
for(let donor=1;donor<159;++donor){m.w8(settings+159*32+1,donor);assert.equal(call(m,romSymbols.battle_attack_id_to_effect_id,[159]),call(retail,romSymbols.battle_attack_id_to_effect_id,[donor]),`copied spell index ${donor}`);}
for(let token=0;token<159;token++)assert.equal(call(m,romSymbols.battle_effect_id_to_attack_id,[token]),call(retail,romSymbols.battle_effect_id_to_attack_id,[token]),`retail inverse spell index ${token}`);
for(let id=159;id<255;id++)assert.equal(call(m,romSymbols.battle_effect_id_to_attack_id,[id]),id,`independent battle name token ${id}`);
// The native element and name getters must reach the relocated new record.
assert.equal(call(m,romSymbols.attack_get_effective_element,[159,0,0,0,0]),2);
const pointer=call(m,romSymbols.attack_get_name,[159]);
let name='';for(let at=pointer;m.r8(at);++at){assert(name.length<128);name+=String.fromCharCode(m.r8(at));}
assert.equal(name,'Copied Slash');
const count=h.readUInt32BE(36);
for(let id=159;id<count;++id){assert.equal(call(m,romSymbols.attack_get_category,[id]),m.r8(records+id*16+4),`new ID ${id} mode reader`);const n=call(m,romSymbols.attack_get_name,[id]);assert(n>=h.readUInt32BE(16)&&n<h.readUInt32BE(16)+h.readUInt32BE(20),`new ID ${id} name bounds`);}
if(count===255){assert.equal(call(m,romSymbols.class_get_row_attack_id,[2,2,0]),254);assert.equal(call(m,romSymbols.class_get_row_attack_id,[2,2,1]),159);assert.equal(call(m,romSymbols.class_get_row_attack_count,[2,2,0]),3);assert.equal(call(m,romSymbols.class_get_row_attack_count,[2,2,1]),2);}
// A copied elemental template resolves exactly like its retail donor. These
// cases control equipment choice/element, while executing both real resolvers.
const resolver=romSymbols.attack_resolve_effective_category,out=source+0x400;
let itemElement=1,templateCases=0;
for(const c of [m,retail]){
 c.trap(0x45a50+0x8012a100,x=>x.set('v0',243));
 c.trap(0x45934+0x8012a100,x=>x.set('v0',243));
 c.trap(romSymbols.equipment_get_element,x=>x.set('v0',itemElement));
 c.trap(romSymbols.class_get_row_attack_id,x=>x.set('v0',4));
}
for(const donor of [45,46,47,48,49,50,51,52,53,54,145])for(itemElement=0;itemElement<=7;itemElement++){
 for(let i=0;i<12;i++)m.w8(records+159*16+4+i,original[0x60980+donor*16+i]);m.w8(settings+159*32,donor);
 const result=call(retail,resolver,[out,2,2,donor,1,1,1,1,1]),resolved=retail.r8(out);
 assert.equal(call(m,resolver,[out,2,2,159,1,1,1,1,1]),result);
 assert.equal(m.r8(out),resolved===donor?159:resolved,`template ${donor}, element ${itemElement}`);templateCases++;
}
// Actual battle selector: copied best-spell and breath templates keep their
// special selection logic. Class choice, equipment and score services are fixed.
let template=49;
m.trap(romSymbols.class_get_row_attack_id,c=>c.set('v0',159));
m.trap(romSymbols.battle_select_rear_row_first_target_index,c=>c.set('v0',0));
m.trap(romSymbols.battle_roster_lookup_actor,c=>c.set('v0',target));
m.trap(romSymbols.battle_resolve_single_attack_amount,c=>c.set('v0',c.r32(source+0x7c)));
m.trap(romSymbols.battle_actor_find_weapon,c=>c.set('v0',1));
m.w32(source+0x48,2);m.w32(source+0x4c,2);m.w32(source+0x58,6);
for(template of [49,50,145])for(itemElement=0;itemElement<=6;++itemElement){
 m.w8(settings+159*32,template);m.w8(settings+159*32+1,template);
 for(let i=0;i<12;i++)m.w8(records+159*16+4+i,original[0x60980+template*16+i]);
 call(m,romSymbols.func_0022EF50,[source]);assert.equal(m.r32(source+0x7c),template===145?146+itemElement:93);assert.equal(m.r8(source+0x78),template===145?4:3);
}
for(const c of [m,retail]) {
  c.trap(0x801f2d10,x=>x.set('v0',40));
  c.trap(0x801f26d4,x=>x.set('v0',40));
  c.trap(romSymbols.attack_get_effective_element,x=>x.set('v0',0));
  c.trap(0x8016d98c,x=>x.set('v0',0));
  c.trap(0x8016f83c,x=>x.set('v0',0));
  c.trap(0x8016f644,x=>x.set('v0',0));
  c.trap(0x801cd108,x=>x.set('v0',0));
  c.trap(0x8016fef4,x=>x.set('v0',0));
  c.w32(source+0x7c,4);c.w16(source+0x20,300);c.w16(target+0x20,121);
}
let cases=0;
function amount(c,power,secondary,flags){return call(c,romSymbols.battle_compute_attack_amount,[source,target,floatBits(power),secondary,77,flags]);}
for(const mode of [0,3])for(const payload of [0,1,2,3,4,5,6,7,8,9,10])for(const percent of [0,25,100,150,275,1000])for(const secondary of [0,1]) {
  m.w8(source+0x78,mode);retail.w8(source+0x78,mode);
  for(const [c,base] of [[m,records+4],[retail,(romSymbols.g_attack_table+4)]]) {c.w8(base+4*16+4,payload);c.w8(base+4*16+8,payload);}
  m.w16(settings+4*32+6,percent);
  const scaled=secondary?100:f(f(100*percent)/100);
  assert.equal(amount(m,100,secondary,0),amount(retail,scaled,secondary,0),`mode=${mode} payload=${payload} percent=${percent} secondary=${secondary}`);
  cases++;
}
m.w8(records+4+4*16+4,1);m.w16(settings+4*32+6,100);
const ordinary=amount(m,100,0,0);
m.w16(settings+4*32+6,200);
const doubledPower=amount(m,100,0,0);
assert.equal(ordinary,60);assert.equal(doubledPower,160);
assert.notEqual(doubledPower,ordinary*2);
// The combined spell owns edited power/calculation, while the first caster's
// original action identity is restored after calculating each target.
const scratch=settings+256*32;
m.w32(scratch,source);m.w32(scratch+4,110);m.w32(source+0x7c,55);m.w8(source+0x78,3);
m.w8(records+110*16+5,0);m.w8(records+110*16+8,4);m.w16(settings+110*32+6,200);
assert.equal(amount(m,100,0,0),60);assert.equal(m.r32(source+0x7c),55);
m.w8(records+110*16+8,1);assert.equal(amount(m,100,0,0),160);assert.equal(m.r32(source+0x7c),55);m.w32(scratch,0);
console.log(JSON.stringify({spellIndexCases:316,relocatedNameAndElement:'PASS',amountCases:cases,
  newIdsTested:count-159,templateCases,bestSpellAndBreathSelectors:21,combinedPowerAndCalculation:'PASS',
  comparison:{ordinary,doubledPower,doubledFinal:ordinary*2},
  limit:'Original and exported instruction execution with controlled context; no full battle or animation playback.'}));
