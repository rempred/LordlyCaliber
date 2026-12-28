'use strict';
const romSymbols = require('./support/attack-symbols.cjs');
const { parseLayout, loadScope, loadOverflow, waveAAttackSymbols } = require('./support/linked-layout.cjs');
// Native impact consumer contract and exported repeat-playback bridge. Rendering
// is covered separately by EffectRasterTests::repeatedStrikePlayback.
const fs=require('node:fs'),path=require('node:path'),zlib=require('node:zlib'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const rom=fs.readFileSync(process.argv[2]);
if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
function isZeroSmcHighAttack(buf){
 if(buf.length<0x27c5c60||buf.subarray(0x27c5c00,0x27c5c08).toString('ascii')!=='LCBF0001')return false;
 const off=buf.readUInt32BE(0x27c5c0c),sz=buf.readUInt32BE(0x27c5c10),flags=buf.readUInt32BE(0x27c5c14);
 const raw=buf.subarray(off,off+sz);
 const json=JSON.parse(((flags&1)?zlib.inflateSync(raw.subarray(4)):raw).toString('utf8'));
 return Boolean(json.highAttack);
}
const zeroSmc=isZeroSmcHighAttack(rom);
const cmdOff=zeroSmc?0x64:0x10,lenOff=zeroSmc?0x14:0x814,remOff=zeroSmc?0x24:0x824;
const reference=process.argv.includes('--reference-only'),m=new FloatMips();
const layoutPath=process.argv[2]+'.layout.json';
const layout=(!reference&&fs.existsSync(layoutPath))?parseLayout(layoutPath):null;
const sym=a=>layout?layout.sym(a):a;
m.ram=new Uint8Array(0x800000);
m.load(0x80070000,rom.subarray(0x400,0x2f000));
loadScope(m,rom,layout,'ovl_10',0x801ad5a0,0x1f0a30,0x213b10);
loadScope(m,rom,layout,'slab:resource-loader-00213b10',0x801d0840,0x213b10,0x22a280);
loadScope(m,rom,layout,'slab:resource-loader-0022a280',0x801e6fb0,0x22a280,0x23a3a0);
const stack=0x807ff000,battle=0x80740000,stream=0x80770000,actor=battle+0x1c4+9*0xf8;
m.set('sp',stack);m.w32(romSymbols.g_battle_scene_context,battle);m.w32(romSymbols.g_battle_command_stream,stream);
m.w32(actor+0x48,5);m.w16(actor+0x20,2000);
const delivered=[];
// The native consumer, its result selection, queue decrement and completion
// barrier run. Only downstream pose/damage presentation and clock services are
// controlled; no model of damage calculation is substituted.
m.trap(sym(0x801e1014),c=>delivered.push({amount:c.get('a3'),tick:c.get('a2'),target:c.get('a0')}));
m.trap(sym(0x801d9860),()=>{});m.trap(sym(romSymbols.battle_actor_write_back_record),()=>{});
function call(pc,args) {
 args.forEach((v,i)=>m.set(['a0','a1','a2','a3'][i],v));
 m.call(pc,0x80000100,200000);assert.equal(m.get('sp'),stack);return m.get('v0')|0;
}
function result(offset,amount,continuation=false) {
 const p=stream+cmdOff+offset;
 [31,0,0,9,continuation?128:0,amount>>8,amount&255,0,1,0].forEach((v,i)=>m.w8(p+i,v));
}
const e=reference?{}:waveAAttackSymbols(rom,layout);
if(!reference) {
 const cp=0x5dc80,base=rom.readUInt32BE(cp+24),start=rom.readUInt32BE(cp+12),end=rom.readUInt32BE(cp+48);
 m.load(base,rom.subarray(start,start+end-base));
 loadOverflow(m,rom,layout);
}
// This mode needs only the unchanged ROM; it checks the recovered interface
// without compiling the editor or game code.
for(const count of [1,6,18]) {
 delivered.length=0;m.w32(stream+lenOff,0);m.w8(stream+remOff,count);
 for(let i=0;i<count;i++) {
  result(0x100,17+i);m.w32(actor+0xb0,0x100);m.w8(actor+0xd0,1);m.w8(actor+0xd1,1);
  assert.equal(delivered.length,i,'no result before contact');m.w32(stream+8,25+i*7);
  call(reference?romSymbols.lc_attack_visual_impact:e.lc_original_visual_impact,[9,10]);
  assert.deepEqual(delivered[i],{amount:17+i,tick:25+i*7,target:actor});
  assert.equal(m.r8(actor+0xd0),0);assert.equal(m.r8(stream+remOff),count-i-1);
 }
}
console.log('Original impact consumer: 1/6/18 timed contacts, one queued result per contact, completion count PASS.');
if(reference)process.exit(0);
const command=0x80720000;
function begin(count) {
 for(let i=0;i<4160;i++)m.w8(e.lc_strike_state+i,0);
 const bytes=[22,0,0,0,5,0,255,...Array(count).fill(9),255,128,...Array(count-1).fill(0),255];
 bytes.forEach((v,i)=>m.w8(command+i,v));assert.equal(call(e.lc_strike_command,[command]),1);
 m.w8(actor+0xd0,0);m.w8(actor+0xd1,0);m.w32(stream+lenOff,0);m.w8(stream+remOff,count);
 delivered.length=0;
}
for(const count of [1,6,9,10,18]) {
 begin(count);
 for(let i=0;i<count;i++) { result(0x100+i*10,20+i);assert.equal(call(e.lc_strike_result,[actor,0x100+i*10]),1); }
 assert.equal(delivered.length,0);assert.equal(m.r8(actor+0xd0),0,'18 results do not overflow the native actor queue');
 for(let i=0;i<count;i++) {
  m.w32(stream+8,100+i*11);call(e.lc_attack_visual_impact,[9,10]);
  assert.equal(delivered.length,i+1);assert.deepEqual(delivered[i],{amount:20+i,tick:100+i*11,target:actor});
 }
 assert.equal(m.r8(stream+remOff),0);
 call(e.lc_attack_visual_impact,[9,10]);assert.equal(delivered.length,count,'no duplicate final damage');
 call(e.lc_strike_end,[]);
 result(0x100,99);m.w32(actor+0xb0,0x100);m.w8(actor+0xd0,1);m.w8(actor+0xd1,1);m.w8(stream+remOff,1);
 call(e.lc_attack_visual_impact,[9,10]);assert.equal(delivered.at(-1).amount,99,'ordinary playback resumes');
}
begin(2);
for(const [i,amount,extra] of [[0,10,false],[1,20,true],[2,30,false]]) {
 result(0x100+i*10,amount,extra);call(e.lc_strike_result,[actor,0x100+i*10]);
}
call(e.lc_attack_visual_impact,[9,10]);assert.deepEqual(delivered.map(x=>x.amount),[10,20]);
assert.equal(m.r8(stream+remOff),1,'additional result belongs to the same impact');
call(e.lc_attack_visual_impact,[9,10]);assert.deepEqual(delivered.map(x=>x.amount),[10,20,30]);assert.equal(m.r8(stream+remOff),0);
console.log('Exported repeat bridge: 1/6/9/10/18 results, continuation effects, ordinary-attack reset and barriers PASS.');
if (e.lc_strike_round_mode) {
 for(const [target,answer] of [[romSymbols.battle_get_session_flags,0],[0x80000500,1]]) {
  m.w32(romSymbols.lc_round_mode_call,0x0c000000|(target>>>2&0x3ffffff));
  m.trap(target,c=>c.set('v0',answer));
  assert.equal(call(e.lc_strike_round_mode,[]),answer,'retain retail/custom encounter round mode');
 }
 console.log('Round mode: retail and custom encounter call targets preserved PASS.');
}
