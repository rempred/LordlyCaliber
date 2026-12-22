'use strict';
const romSymbols = require('./support/attack-symbols.cjs');
// Execute newly exported attack playback/strike C with the Zero-SMC High Attack
// BattleCommandStream layout (+0x00..+0x63 metadata, +0x64 trailing commands[])
// in both 4 MiB (10 KiB heap buffer) and 8 MiB Expansion Pak (60 KiB @ 0x80450000) modes.
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
assert.notEqual(rom.subarray(0x27a0000,0x27a0004).toString('ascii'),'OBHS','Zero-SMC High Attack must not write legacy OBHS');
function entries(name){
 const b=fs.readFileSync(path.join(path.dirname(process.argv[2]),name+'.elf')),out={};
 const at=b.readUInt32BE(32),width=b.readUInt16BE(46),count=b.readUInt16BE(48);
 for(let i=0;i<count;i++){
  const h=at+i*width;if(b.readUInt32BE(h+4)!==2)continue;
  const names=b.readUInt32BE(at+b.readUInt32BE(h+24)*width+16),begin=b.readUInt32BE(h+16),size=b.readUInt32BE(h+20);
  for(let j=begin;j<begin+size;j+=16){const n=names+b.readUInt32BE(j);out[b.toString('utf8',n,b.indexOf(0,n))]=b.readUInt32BE(j+4);}
 }return out;
}
const e={...entries('attack_strikes'),...entries('attack_playback')};
for(const expanded of [false,true]){
 const m=new FloatMips();m.ram=new Uint8Array(0x800000);
 m.load(0x80070000,rom.subarray(0x400,0x2f000));
 m.load(0x801bdfa0,rom.subarray(0x201430,0x212590));
 m.load(0x801cf2c0,rom.subarray(0x212590,0x23a900));
 const cp=0x5dc80,base=rom.readUInt32BE(cp+24),start=rom.readUInt32BE(cp+12),end=rom.readUInt32BE(cp+48);
 m.load(base,rom.subarray(start,start+end-base));
 const layoutPath=process.argv[2]+'.layout.json';
 if(fs.existsSync(layoutPath)){
  const lay=JSON.parse(fs.readFileSync(layoutPath,'utf8'));
  if(lay.overflow&&lay.overflow.romEnd>lay.overflow.romStart)
   m.load(lay.overflow.ramBase,rom.subarray(lay.overflow.romStart,lay.overflow.romEnd));
 }
 const stack=0x807ff000,owner=0x80740000,stream=expanded?0x80450000:0x80770000;
 m.w32(0x80000318,expanded?0x800000:0x400000);
 m.w32(romSymbols.g_battle_scene_context,owner);m.w32(romSymbols.g_battle_command_stream,stream);m.set('sp',stack);
 const actor=owner+0x1c4+9*0xf8,child=0x80710000;
 const delivered=[];let poseResets=0,visualCalls=0;
 m.trap(romSymbols.battle_roster_lookup_actor,c=>c.set('v0',c.get('a0')===9?actor:0));
 m.trap(0x801e1014,c=>delivered.push({amount:c.get('a3'),tick:c.get('a2'),target:c.get('a0')}));
 m.trap(0x801d9860,()=>{});m.trap(romSymbols.battle_actor_write_back_record,()=>{});
 m.trap(romSymbols.battle_pose_reset_state,c=>{assert.equal(c.get('a0'),child+68);poseResets++;});
 m.trap(romSymbols.func_0025FC94,()=>{visualCalls++;});
 function call(pc,args=[]){args.forEach((v,i)=>m.set(['a0','a1','a2','a3'][i],v));m.call(pc,0x80000100,300000);assert.equal(m.get('sp'),stack);return m.get('v0')|0;}
 // Zero-SMC reordered BattleCommandStream offsets:
 //   +0x10 cursor, +0x14 length, +0x20 mode, +0x22 field_822, +0x23 group, +0x24 remaining, +0x64 commands[]
 const command=0x80720000,offset=expanded?0x3000:0x1000;
 for(const count of [1,6,18]){
  for(let i=0;i<4160;i++)m.w8(e.lc_strike_state+i,0);
  [22,0,0,0,5,0,255,...Array(count).fill(9),255,128,...Array(count-1).fill(0),255].forEach((v,i)=>m.w8(command+i,v));
  assert.equal(call(e.lc_strike_command,[command]),1);
  m.w8(stream+0x24,count);m.w32(stream+0x14,offset+0x200);delivered.length=0;
  for(let i=0;i<count;i++){
   [31,0,0,9,0,0,20+i,0,1,0].forEach((v,j)=>m.w8(stream+0x64+offset+i*10+j,v));
   assert.equal(call(e.lc_strike_result,[actor,offset+i*10]),1);
  }
  for(let i=0;i<count;i++){
   m.w32(stream+8,100+i*11);call(e.lc_attack_visual_impact,[9,10]);
   assert.deepEqual(delivered[i],{amount:20+i,tick:100+i*11,target:actor});
  }
  assert.equal(m.r8(stream+0x24),0,'completion counter in Zero-SMC header');
  call(e.lc_strike_end);
 }
 // Continuation result shares its impact and reserves completion count cleanly.
 m.w8(stream+0x24,1);delivered.length=0;
 [22,0,0,0,5,0,255,9,255,128,255].forEach((v,i)=>m.w8(command+i,v));call(e.lc_strike_command,[command]);
 for(let i=0;i<2;i++){
  [31,0,0,9,i?128:0,0,50+i,0,1,0].forEach((v,j)=>m.w8(stream+0x64+offset+i*10+j,v));
  call(e.lc_strike_result,[actor,offset+i*10]);
 }
 call(e.lc_attack_visual_impact,[9,10]);assert.deepEqual(delivered.map(x=>x.amount),[50,51]);assert.equal(m.r8(stream+0x24),0);call(e.lc_strike_end);
 // Missing actors and sprite children at large stream offsets (past retail 0x800).
 for(const [type,id] of [[1,9],[2,9],[5,255],[0x17,255]]){
  m.w32(actor,child);m.w32(actor+4,0);m.w32(actor+8,0);
  const width=m.r8(0x801e5c70+type);assert(width>=3);
  for(let i=0;i<width+12;i++)m.w8(stream+0x64+offset+i,0);
  [type,0,0,id,2,255].forEach((v,i)=>m.w8(stream+0x64+offset+i,v));
  m.w8(stream+0x64+offset+width,0x40);m.w8(stream+0x66+offset+width,1);
  m.w32(stream+4,0);m.w32(stream+0x10,offset);m.w32(stream+0x14,offset+width+8);
  call(e.lc_attack_playback);
  assert.equal(m.r32(stream+0x10),offset+width);assert.equal(m.r32(stream+4),1);
 }
 assert.equal(poseResets,1);assert.equal(visualCalls,0);
 // Mesmerize regression: late final impact seeks into a wait marker before zeroing its delay.
 m.traps.delete(0x801d9860);
 for(const count of [0,1,6,18])for(const elapsed of [1,5,200]) {
  call(e.lc_strike_end);
  if(count) {
   [22,0,0,0,101,0,255,...Array(count).fill(9),255,128,...Array(count-1).fill(0),255]
    .forEach((v,i)=>m.w8(command+i,v));
   call(e.lc_strike_command,[command]);
  }
  const n=count||1,wait=n*10,barrier=wait+3,next=barrier+4;
  m.w32(stream+0x14,next+3);m.w8(stream+0x23,1);m.w8(stream+0x24,n);
  m.w8(stream+0x20,101);m.w8(stream+0x22,1);m.w32(romSymbols.D_801CE8C4,1);
  for(let i=0;i<n;i++) {
   [31,0,0,9,0,0,20+i,0,1,0].forEach((v,j)=>m.w8(stream+0x64+i*10+j,v));
   if(count)call(e.lc_strike_result,[actor,i*10]);
  }
  [30,0,255,32,0,241,1,64,0,12].forEach((v,j)=>m.w8(stream+0x64+wait+j,v));
  delivered.length=0;
  for(let i=0;i<n;i++) {
   if(!count){m.w32(actor+0xb0,0);m.w8(actor+0xd0,1);m.w8(actor+0xd1,1);}
   m.w32(stream+4,elapsed);m.w32(stream+8,elapsed);m.w32(stream+0x10,wait);
   call(e.lc_attack_visual_impact,[9,10]);
   assert.equal(m.r32(stream+0x10),wait,'native seek reached the wait');
   assert.equal(m.r32(stream+8),elapsed,'absolute playback time preserved');
   assert.equal(m.r32(stream+4),elapsed,'elapsed time retained for subsequent seeks');
   assert.equal(m.r8(stream+0x66+wait),i===n-1?elapsed:255,'only final impact releases elapsed wait');
  }
  assert.equal(delivered.length,n);
  call(e.lc_attack_playback);
  assert.equal(m.r32(stream+0x10),barrier,'still waits for the actual effect to finish');
  m.w8(stream+0x22,0);call(e.lc_attack_playback);
  assert.equal(m.r32(stream+0x10),next,'next action reachable after the effect');
  assert.equal(m.r32(stream+4),1);
  assert.equal(m.r8(stream+0x66+next),12,'ordinary delay unchanged');
  call(0x801d9860,[m.r32(stream+8)]);
  assert.equal(m.r32(stream+0x10),next,'future native seeks stay on the same command');
  assert.equal(m.r32(stream+4),1,'future seeks preserve progress in that command');
 }
 console.log(`${expanded?'8 MiB (0x80450000)':'4 MiB (10 KiB heap)'} Zero-SMC buffer: 1/6/18 timed impacts, continuation counters, missing actors/children and late-impact clock regression PASS.`);
}
