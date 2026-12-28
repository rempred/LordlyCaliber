'use strict';
// Execute the exported retail selectors, not a reimplementation of their tests.
// No full-console scene playback is claimed.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const romPath=process.argv[2];
const rom=fs.readFileSync(romPath);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const layout=fs.existsSync(romPath+'.layout.json')?parseLayout(romPath+'.layout.json'):null;
const sym=(a,sc)=>layout?layout.sym(a,sc):a;
const byName=(name,fb)=>(layout&&layout.byName.has(name))?layout.byName.get(name):fb;
function machine(){
 const m=new FloatMips();m.ram=new Uint8Array(0x800000);
 m.load(0x80070000,rom.subarray(0x400,0x2f000));
 loadScope(m,rom,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
 m.load(0x801bdfa0,rom.subarray(0x201430,0x212590));
 m.load(0x801cf2c0,rom.subarray(0x212590,0x213b10));
 loadScope(m,rom,layout,'slab:resource-loader-00213b10',0x801d0840,0x213b10,0x22a280);
 loadScope(m,rom,layout,'slab:resource-loader-0022a280',0x801e6fb0,0x22a280,0x23a3a0);
 loadOverflow(m,rom,layout);
 const p=rom.subarray(0x5dc80,0x5dd00);
 if(p.subarray(0,8).toString()==='LC05CLAS'){
  const base=p.readUInt32BE(24),at=p.readUInt32BE(12),end=p.readUInt32BE(48);
  m.load(base,rom.subarray(at,at+end-base));
 }
 m.set('sp',0x807fe000);return m;
}
const actor=0x80700000;
function attack(cls,str,vit,trigger,side=0,training=false){
 const m=machine();m.w32(actor+0x48,cls);m.w32(actor+0x4c,cls);
 m.w32(actor+0x40,side?0x100:0);m.w16(actor+0x24,str);m.w16(actor+0x26,vit);
 m.w8(0x801976d8,training?8:0);m.set('a0',actor);m.set('a1',trigger);
 m.call(sym(0x801f4828,'slab:resource-loader-0022a280'));return m.get('v0');
}
let cases=0;
for(const side of [0,1])for(const [cls,target,str,vit,trigger] of [[78,79,10,11,0],[79,80,12,13,1]]){
 for(const [s,v,expected] of [[str,vit,target],[str-1,vit,0],[str,vit-1,0],[str+1,vit+1,target]]){
  assert.equal(attack(cls,s,v,trigger,side),expected,`attack conversion ${cls}/${s}/${v}/${side}`);cases++;
 }
 assert.equal(attack(cls,str,vit,(trigger+1)%3,side),0);cases++;
 assert.equal(attack(cls,str,vit,trigger,side,true),0);cases++;
}
for(const [cls,target,trigger]of [[45,47,2],[46,47,2],[47,48,1]]){
 assert.equal(attack(cls,0,0,trigger,1),target);cases++;
}
function evolution(str,agi,dex,alignment){
 const m=machine();m.w32(actor+0x48,69);m.w32(actor+0x4c,69);
 [str,0,0,0,agi,dex].forEach((v,i)=>m.w16(actor+0x24+i*2,v));
 m.w8(actor+0x34,alignment);m.w8(actor+0x33,0);m.set('a0',actor);
 m.call(sym(0x801d6460,'slab:resource-loader-00213b10'));return m.get('v0');
}
for(const [str,agi,dex,ali,result]of [[14,15,16,10,70],[13,15,16,10,0],[14,14,16,10,0],
 [14,15,15,10,0],[14,15,16,9,0],[14,15,16,70,70],[14,15,16,71,0]]){
 assert.equal(evolution(str,agi,dex,ali),result,`evolution ${str}/${agi}/${dex}/${ali}`);cases++;
}
function angel(int,men,dex,ali){
 const m=machine();
 loadScope(m,rom,layout,'slab:scenario-loader-001b2670',0x80214f80,0x1b2670,0x1ba050);
 loadOverflow(m,rom,layout);
 const flagsBuf=0x80720000;
 m.ram.fill(0x10,m.phys(flagsBuf),m.phys(flagsBuf)+256);
 const ch=0x80193bc0+56;
 m.ram.fill(0,m.phys(ch),m.phys(ch)+56);
 m.w8(ch+0x11,1);m.w8(ch+0x12,1);m.w8(ch+0x14,1); // primary=1, secondary=1, gender=female
 m.w16(ch+0x18,0); // fallen (hp=0)
 m.w16(ch+0x20,int);m.w16(ch+0x22,men);m.w16(ch+0x26,dex);
 m.w8(ch+0x28,100);m.w8(ch+0x1b,ali);m.w8(ch+0x33,0);
 m.w8(byName('g_scenario_end_transform_phase',0x8021c9b1),1);
 m.w8(byName('g_scenario_end_transform_scan_index',0x8021c7fc),0);
 m.w8(byName('g_scenario_end_transform_is_angel_knight',0x8021c9b4),0);
 m.w8(byName('g_scenario_end_transform_checked_count',0x8021c7fb),0);
 m.w8(byName('g_scenario_end_transform_eligible_count',0x8021c9b2),1);
 m.w32(byName('g_scenario_end_class_flags',0x8021c9b8),flagsBuf);
 m.w32(byName('g_scenario_end_mastaba_protected_mask',0x8021c9c0),0);
 m.trap(sym(0x802188f0,'slab:scenario-loader-001b2670'),c=>c.set('v0',1));
 m.trap(0x8009c7cc,c=>c.set('v0',53)); // 53%400<100 (Angel wins), 53%10=3>=3 (Zombie never rolls)
 m.trap(sym(0x8016fbe0,'slab:cold-boot-loader-00040e80'),c=>c.set('v0',0x80730000));
 m.trap(0x800ea604,()=>{});
 m.trap(sym(0x8017bfb0,'slab:cold-boot-loader-00040e80'),c=>c.set('v0',0x80740000));
 m.trap(0x800712c4,()=>{});
 m.call(sym(0x80218e48,'slab:scenario-loader-001b2670'));
 return m.r8(byName('g_scenario_end_transform_is_angel_knight',0x8021c9b4));
}
for(const [int,men,dex,ali,result]of [[17,18,19,20,1],[16,18,19,20,0],[17,17,19,20,0],
 [17,18,18,20,0],[17,18,19,19,0],[17,18,19,80,1],[17,18,19,81,0]]){
 assert.equal(angel(int,men,dex,ali),result,`Angel requirements ${int}/${men}/${dex}/${ali}`);cases++;
}
console.log(`PASS ${cases} exported instruction cases: Golems on both sides, exact thresholds, trigger/training rejection, undead conversions, Wyrm evolution and Angel Knight stat interval.`);
