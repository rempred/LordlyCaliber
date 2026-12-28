'use strict';
// Installed Wave A callers, real exported profile/reward data, original small-read DMA.
// Lower PI transfer, RNG and actor/constructor services remain controlled doubles.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const fixtures=JSON.parse(fs.readFileSync(process.argv[2]));
let cases=0,transfers=0;
for(const f of fixtures) for(const alignment of [0,8]) for(const result of ['victory','persuaded','retail']) {
 const rom=fs.readFileSync(f.rom);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
 const layout=fs.existsSync(f.rom+'.layout.json')?parseLayout(f.rom+'.layout.json'):null;
 const sym=(a,sc)=>layout?layout.sym(a,sc):a>>>0;
 const m=new FloatMips();m.ram=new Uint8Array(0x800000);
 m.load(0x8016af80,rom.subarray(0x40e80,0x66e10));
 m.load(0x8009da50,rom.subarray(0x2de50,0x2def4));
 loadScope(m,rom,layout,'ovl_07',0x801ad5a0,0x101ce0,0x145210);
 loadOverflow(m,rom,layout);
 const S=f.symbols,state=f.state,sp=0x807ffe00+alignment;
 const clobber=c=>{for(const r of ['v0','v1','a0','a1','a2','a3','t0','t1','t2','t3','t4','t5','t6','t7','t8','t9'])c.set(r,0xdeadbeef);};
 m.load(sp-0x500,Buffer.alloc(0x580,0xa6));m.set('sp',sp);
 m.trap(0x80089f80,c=>{
  const at=c.get('a0'),to=c.get('a1'),size=c.get('a2');assert(at>=0x2800000&&at+size<=rom.length);
  c.load(to,rom.subarray(at,at+size));transfers++;clobber(c);
 });
 let rolls=0;m.trap(S.lc_random,c=>{rolls++;clobber(c);c.set('v0',0);});
 const key=result==='retail'?32:33,unit=0x80700000;
 m.w8(S.lc_staged_scenario,key);
 const stageParams=sym(0x801e7e10,'ovl_07');
 m.w8(stageParams+key*12+8,44);
 m.w32(sym(0x801f0cb0,'ovl_07'),unit);m.w32(unit,0x40011);
 m.w32(0x800e7a90,0x80710000);
 m.w8(sym(0x801ed740,'ovl_07'),100);
 m.w8(sym(0x801ed760,'ovl_07'),10);
 m.w8(sym(0x801ed760,'ovl_07')+0x1e+41*20+20,5);
 m.w8(0x801976d8,0x40);
 for(const a of [0x801dc054,0x801d935c,0x801dcd90])m.trap(sym(a,'ovl_07'),c=>c.set('v0',0));
 for(const a of [0x80186210,0x801d92d0])m.trap(sym(a,'ovl_07'),c=>c.set('v0',1));
 let camera=0;m.trap(sym(0x801b8d44,'ovl_07'),()=>camera++);
 m.call(sym(0x801e7920,'ovl_07'));
 assert.equal(camera,1);assert.equal(m.r32(sym(0x801f0e04,'ovl_07')),261);
 assert.equal(rolls,4);rolls=0;
 assert.equal(m.r32(state+4),result==='retail'?0:1);
 if(result!=='retail') {
  const profile=rom.readUInt32BE(S.lc_custom_index+(33*10+9)*4);
  assert.deepEqual(Buffer.from(m.ram.slice(m.phys(state+16),m.phys(state+144))),rom.subarray(profile,profile+128));
  loadScope(m,rom,layout,'slab:cold-boot-loader-0023a3a0',0x801d0840,0x23a3a0,0x23b220);
  loadOverflow(m,rom,layout);
  const source=0x801971f0+49*25;
  m.load(S.g_scenario_character_records,Buffer.alloc(100*52,1));for(const id of [1,98])m.w8(S.g_scenario_character_records+id*52+17,0);
  m.load(source,Buffer.alloc(25));m.w8(0x801976e8,5);m.w8(0x801936ac,10);
  m.trap(0x80093380,c=>c.load(c.get('a0'),Buffer.alloc(c.get('a1'))));
  const created=[];m.trap(S.character_build_from_class,c=>{
   created.push([c.get('a0'),c.get('a1'),c.get('a2'),c.get('a3'),c.r32(c.get('sp')+16)]);
   c.w8(c.get('a0')+17,1);clobber(c);
  });
  m.call(sym(0x801d14e8,'slab:cold-boot-loader-0023a3a0'));
  assert.deepEqual(created,[[S.g_scenario_character_records+52,5,10,277,0],[S.g_scenario_character_records+98*52,71,9,0,0]]);
  assert.equal(m.r8(source+1),0x81);assert.equal(m.r8(source+2),1);assert.equal(m.r8(source+3),98);
  assert.equal(m.r8(source+7),8);assert.equal(m.r8(source+8),6);assert.equal(m.r32(state),0);
  assert.equal(m.r8(S.g_scenario_character_records+52+51)&2,2);
  if(result==='persuaded') {
   loadScope(m,rom,layout,'slab:resource-loader-00213b10',0x801d0840,0x213b10,0x22a280);
   loadOverflow(m,rom,layout);
   m.trap(0x801c9380,c=>c.set('v0',0));
   m.trap(S.lc_actor_at_index,c=>c.set('v0',c.get('a0')===19?unit:0));
   for(const filter of ['a','b','c','d'])m.trap(S['lc_persuasion_filter_'+filter],c=>c.set('v0',0));
   m.trap(S.lc_persuasion_eligible,c=>c.set('v0',Number(c.get('a0')===unit)));
   m.call(sym(0x801d168c,'slab:resource-loader-00213b10'));
   assert.equal(m.get('v0'),0);assert.equal(m.r32(state+8),1);assert.equal(m.r32(state+12),unit);
  }
 }
 // Re-load ovl_07 for post-battle reward roll in func_00101DDC (real C entry point!).
 loadScope(m,rom,layout,'ovl_07',0x801ad5a0,0x101ce0,0x145210);
 loadOverflow(m,rom,layout);
 const awarded=[];
 m.w32(0x80186ff0,1);m.w8(0x80193670,0x7f);m.w8(0x800e9c16,0);
 m.w8(0x801976d8,0x40);m.w8(0x801976e8,5);m.w8(0x801976e4,0);
 m.w32(0x801ab850,0x80720000);
 m.w32(sym(0x801f0cb0,'ovl_07'),unit);
 m.w32(sym(0x801f0cb0,'ovl_07')+5*4,unit);
 const noop=a=>m.trap(sym(a,'ovl_07'),c=>c.set('v0',0));
 for(const a of [0x8020ce00,0x80186190,0x800af840,0x80172394,0x801dcc48,0x801d5238,
                 0x801bf4e8,0x80070f30,0x801b0d58,0x801c4d14,0x8009dd38,0x8007938c,
                 0x800adfa8,0x8020e9a4,0x80093060,0x801ad5a0])noop(a);
 m.trap(sym(0x801d92d0,'ovl_07'),c=>c.set('v0',1));
 m.trap(sym(0x801d935c,'ovl_07'),c=>c.set('v0',0));
 m.trap(sym(0x801de440,'ovl_07'),c=>awarded.push(c.get('a0')));
 m.trap(sym(0x801dc720,'ovl_07'),()=>{});
 m.set('sp',sp);m.set('s0',0xaaaaaaaa);m.set('s1',0xbbbbbbbb);m.set('s2',0xcccccccc);m.set('s4',5);
 m.call(sym(0x801ad69c,'ovl_07'));
 const expectedCode=result==='retail'?0x8115:result==='victory'?44:0;
 assert.deepEqual(awarded,expectedCode?[expectedCode]:[]);
 assert.equal(rolls,result==='persuaded'?0:1);
 assert.equal(m.get('s0'),0xaaaaaaaa);assert.equal(m.get('s1'),0xbbbbbbbb);
 assert.equal(m.get('s2'),0xcccccccc);assert.equal(m.get('s4'),5);assert.equal(m.get('sp'),sp);
 for(let i=0;i<16;i+=4)assert.equal(m.r32(state+i),0);
 for(let i=-0x500;i<-0x480;i++)assert.equal(m.r8(sp+i),0xa6);
 cases++;
}
// Full/last-slot Talk checks using real Wave A linked owners in 00213b10.
for(const f of fixtures) for(const free of [0,99]) {
 const rom=fs.readFileSync(f.rom);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
 const layout=fs.existsSync(f.rom+'.layout.json')?parseLayout(f.rom+'.layout.json'):null;
 const sym=(a,sc)=>layout?layout.sym(a,sc):a>>>0;
 const m=new FloatMips();m.ram=new Uint8Array(0x800000);
 const base=0x80193bc0,actor=0x80700000;
 m.load(0x8016af80,rom.subarray(0x40e80,0x66e10));
 loadScope(m,rom,layout,'slab:resource-loader-00213b10',0x801d0840,0x213b10,0x22a280);
 loadOverflow(m,rom,layout);
 m.set('sp',0x807ffe00);
 const persuade=sym(0x801d168c,'slab:resource-loader-00213b10');
 const recruit=sym(0x801d0ff4,'slab:resource-loader-00213b10');
 for(let id=1;id<100;id++)m.w8(base+id*56+17,id===free?0:5);
 m.load(base,Buffer.alloc(56,0x77));m.w8(0x801936e0,1);
 m.w32(f.state+4,1);m.w32(f.state+8,1);m.w32(f.state+12,actor);m.w8(0x801976d8,0x40);
 m.trap(0x801c92f8,c=>c.set('v0',0));
 m.call(persuade);assert.equal(m.get('v0'),free?0:2);assert.equal(m.r32(f.state+8),free?1:0);
 const calls=[];m.w8(actor+246,3);
 m.trap(0x80093380,c=>calls.push(['clear',c.get('a0'),c.get('a1')]));
 m.trap(0x80093060,c=>calls.push(['copy',c.get('a1'),c.get('a2')]));
 m.call(recruit);
 assert.deepEqual(calls.filter(c=>c[1]<0x80700000),free?[['clear',base+99*56,56],['copy',base+99*56,52]]:[]);
 assert.deepEqual(Buffer.from(m.ram.slice(m.phys(base),m.phys(base)+56)),Buffer.alloc(56,0x77));
}
console.log(`PASS ${cases} installed Wave A encounter flows, ${transfers} lower transfers through the original small-read DMA wrapper and full/last-slot Talk checks.`);
