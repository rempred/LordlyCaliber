'use strict';
// Executes export-compiled source. PI completion and resident cache helpers are
// modeled; this does not validate hardware caches, scheduling or full battles.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const {FloatMips}=require('./float-mips.cjs');
const code=require('../tools/lib/battle-code.cjs');
let rows;
if (process.argv[2]) rows = JSON.parse(fs.readFileSync(process.argv[2],'utf8'));
else {
 const work=fs.mkdtempSync(require('node:os').tmpdir()+'/lordly-high-attack-');
 try {
  rows=Object.entries(code.highAttack(work)).map(([name,data])=>({name,dataHex:data.toString('hex')}));
 } finally { fs.rmSync(work,{recursive:true,force:true}); }
}
const bytes=name=>Buffer.from(rows.find(r=>r.name===name).dataHex,'hex');
const payload=bytes('module'),base=0x80440000,free=0x80450000;
const catalog=require('../game/tools/high-attack.json');
for(const name of ['module','loader','continuation']){
 const site=catalog.sites.find(s=>s.name===name);
 const data=bytes(name);
 if(name==='module'&&process.argv[2]){
  assert.equal(data.readUInt32BE(48),0x801971f2);assert.equal(data.readUInt32BE(52),0x80195560);
  data.fill(0,48,56);
 }
 assert.equal(code.hash(data),site.nativeSha256);
}
assert.equal(payload.readUInt32BE(4),catalog.version);
assert.equal(payload.readUInt32BE(0x10),546);
const refs=[];
for(let i=0;i<payload.readUInt32BE(0x10);++i){
 const pc=payload.readUInt32BE(0x940+i*8),word=payload.readUInt32BE(0x944+i*8);
 refs.push({pc,word,shifted:((word&0xffff0000)|(((word&65535)-0x7000)&65535))>>>0});
}
class Loader extends Mips {
 constructor(){super();this.dma=0;this.pi={};this.calls=[];}
 r32(a){return (a>>>0)===0xa4600010?0:super.r32(a);}
 w32(a,v){
  a>>>=0;
  if(a>=0xa4600000&&a<=0xa4600010){
   this.pi[a-0xa4600000]=v>>>0;
   if(a===0xa460000c){
    assert.equal(this.pi[0],0x440000);assert.equal(this.pi[4],0x127a0000);
    assert.equal(v+1,payload.length);this.load(base,payload);++this.dma;
   }
  }else super.w32(a,v);
 }
}
const loaders=[];
for(const version of [0,20,21,22,23])for(const markerAtWrongAddress of [false,true]){
 const m=new Loader();m.load(0x800a4b00,bytes('loader'));m.load(0x800a020c,bytes('continuation'));
 if(version){m.load(base,payload);m.w32(base+4,version);m.w32(base+32,1);m.w32(base+36,0x2222);}
 if(markerAtWrongAddress)m.w32(0xa0400000,0x4f424853);
 const keep={sp:0x803f0000,s0:1,s1:2,s3:3};
 for(const [reg,value] of Object.entries(keep))m.set(reg,value);
 for(const pc of [0x800900c0,0x80090010])m.trap(pc,t=>{
  assert.equal(t.get('a0'),base);assert.equal(t.get('a1'),payload.length);m.calls.push(pc);
  for(const reg of ['at','t0','t1','t2','t3'])t.set(reg,0xdeadbeef);
 });
 m.call(0x800a4b00,0x801d9a80);
 for(const [reg,value] of Object.entries(keep))assert.equal(m.get(reg),value,reg);
 assert.equal(m.get('ra'),0x801d9a80);assert.equal(m.r32(base+4),23);
 assert.equal(m.dma,version===23?0:1);
 assert.deepEqual(m.calls,version===23?[]:[0x800900c0,0x80090010]);
 assert.equal(m.r32(base+32),version===23?1:0);
 assert.equal(m.r32(base+36),version===23?0x2222:0);
 loaders.push({version,markerAtWrongAddress,dma:m.dma});
}
let cases=0,maxSteps=0;
for(const alreadyFree of [false,true])for(const installed of [0,1])
for(const code of ['original','shifted','partial','helper-only','foreign'])
for(const length of [0x100,0x7e0,0x7e1,0x7f0]){
 const m=new Mips(),owner=alreadyFree?0x8044a820:0x80300000,current=alreadyFree?free:owner+0x57e0;
 m.load(base,payload);m.w32(base+32,installed);m.w32(base+36,0x3000);
 for(let i=0;i<0x6094;i+=4)m.w32(owner+i,(0x12340000+i)>>>0);
 m.w32(0x801ce8bc,owner);m.w32(0x801ce8c0,current);
 const trailer=current+(alreadyFree?-0x67f0:0x810);
 for(let i=0;i<0x100;i+=4)m.w32(trailer+i,0xa5000000+i);
 m.w32(trailer+4,length);
 const expectedTrailer=Buffer.from(m.ram.slice(m.phys(trailer),m.phys(trailer)+0x100));
 const head=Buffer.from(m.ram.slice(m.phys(current),m.phys(current)+0x810));
 const ownerHead=Buffer.from(m.ram.slice(m.phys(owner),m.phys(owner)+0x57e0));
 refs.forEach((r,i)=>m.w32(r.pc,code==='foreign'&&i%3===0?0xdeadc0de:
  code==='shifted'||code==='partial'&&i%2===0?r.shifted:r.word));
 const helper=code==='shifted'||code==='partial'||code==='helper-only';
 m.w32(0x801d9744,helper?1:0);
 m.set('s3',0x20);m.set('s0',0x100);m.set('s1',0x200);m.set('a0',0xabcdef01);m.set('a1',0x76543210);
 m.set('sp',0x807ff000);m.set('a0',0x20);m.call(base+0x40);
 const active=alreadyFree||installed!==0||helper||length+0x20>0x800;
 assert.equal(m.r32(0x801ce8c0),active?free:current,JSON.stringify({alreadyFree,installed,code,length}));
 assert.equal(m.r32(0x801ce8bc),active?0x8044a820:owner);
 refs.forEach((r,i)=>assert.equal(m.r32(r.pc),code==='foreign'&&i%3===0?0xdeadc0de:active?r.shifted:r.word));
 assert.equal(m.r32(0x801d9744),active?1:0);
 assert.equal(m.get('v0'),active?free-0x7000:current);
 assert.equal(m.r32(m.get('v0')+0x814),length);
 assert.equal(m.get('s0'),0x100);assert.equal(m.get('s1'),0x200);assert.equal(m.get('s3'),0x20);
 assert.equal(m.get('sp'),0x807ff000);
 assert.equal(m.r32(base+32),active?1:0);
 const target=active?free-0x67f0:trailer;
 assert.deepEqual(Buffer.from(m.ram.slice(m.phys(target),m.phys(target)+0x100)),expectedTrailer);
 if(active){
  assert.deepEqual(Buffer.from(m.ram.slice(m.phys(free),m.phys(free)+0x810)),head);
  assert.deepEqual(Buffer.from(m.ram.slice(m.phys(0x8044a820),m.phys(0x8044a820)+0x57e0)),ownerHead);
 }
 assert.equal(m.r32(base+36),active&&!alreadyFree?length+0x20:0x3000);
 maxSteps=Math.max(maxSteps,m.steps);++cases;
}
// Execute installed entries, including transitions into the expanded accepted
// owners. Only external scene services, actor discovery and timing are modeled.
const catalogC=require('../game/accepted/rom-owners.json');
function scene(shifted){
 const m=new FloatMips(),owner=shifted?0x8044a820:0x80300000,stream=owner+0x57e0;
 m.ram=new Uint8Array(0x800000);m.load(base,payload);
 for(const name of ['loader','iterator','cleanup','interrupt','playback','insert']){
  const site=catalog.sites.find(row=>row.name===name);m.load(site.ram,bytes(name));
 }
 m.w32(0x801ce8bc,owner);m.w32(0x801ce8c0,stream);m.set('sp',0x807ff000);
 const trap=(name,fn=cpu=>cpu.set('v0',0))=>{
  const row=catalogC.sources.find(t=>t.targetRanges[name]);
  const address=row?.targetRanges[name][0].address??catalogC.sources.find(t=>t.bindings[name])?.bindings[name];
  assert(address,name);m.trap(address,fn);
 };
 return {m,owner,stream,tail:stream-(shifted?0x7000:0),trap};
}
// Cross the boundary on the first or second insertion, or stay in retail RAM.
// Use real iterator, reserve and command code. Model only memmove and the roster.
for(const length of [2010,2037,2046]){
 const {m,stream,trap}=scene(false),sp=m.get('sp');
 const original=Buffer.alloc(length);
 for(let at=0;at<length;at+=3)original.set([0x1e,2,15],at);
 m.load(stream+16,original);m.w32(stream+0x814,length);
 m.w8(0x801e5c70+0x1f,10);m.w8(0x801e5c70+0x20,4);
 trap('battle_roster_find_actor_index',c=>c.set('v0',9));
 trap('battle_copy_bytes_backward',c=>{
  const start=c.phys(c.get('a1'));
  c.ram.copyWithin(c.phys(c.get('a0')),start,start+c.get('a2'));
 });
 const insert=(op,delay,extra)=>{
  m.set('a0',op);m.set('a1',delay);m.set('a2',0x80300200);m.set('a3',extra);
  for(let i=0;i<5;i++)m.w32(sp+16+i*4,i+1);
  m.call(0x801d98f4);assert.equal(m.get('sp'),sp);
 };
 insert(0x1f,5,8);
 assert.equal(m.r32(0x801ce8c0),length+10>2048?free:stream);
 insert(0x20,8,6);
 const current=length+14>2048?free:stream;
 assert.equal(m.r32(0x801ce8c0),current);
 assert.equal(m.r32(current+0x814-(current===free?0x7000:0)),length+14);
 original[2]=7;
 const expected=Buffer.concat([Buffer.from([31,0,5,9,8,1,2,3,4,5,32,0,3,6]),original]);
 const start=m.phys(current+16);
 assert.deepEqual(Buffer.from(m.ram.slice(start,start+expected.length)),expected);
}
for(const shifted of [false,true]){
 const {m,owner,trap}=scene(shifted),freed=[];
 for(const service of ['battle_get_clash_flag_08','battle_get_session_flags','battle_art_free_scene_tables',
   'func_0025FC48','func_001FF108','bzero','func_00205228','func_00204F2C','func_002057DC','battle_effect_free_pool'])
  trap(service);
 m.trap(0x800712c4,c=>freed.push(c.get('a0')));
 m.call(0x801b00b0);
 assert.equal(freed.length,shifted?26:27);
 assert.equal(freed.includes(owner),!shifted);
 assert.equal(m.r32(0x801ce8bc),0);
 assert.equal(m.get('sp'),0x807ff000);
}
for(const shifted of [false,true])for(const padding of [0,255,0x40])for(const custom of [false,true]){
 const {m,stream,tail,trap}=scene(shifted);
 m.w32(tail+0x814,6);m.load(stream+16,Buffer.from([0x1e,2,0,padding,0,0]));
 m.w8(0x801e5c70+0x1e,3);m.w8(0x801e5c70+0x40,3);
 for(const name of ['battle_roster_either_side_has_no_eligible_actors','battle_get_clash_flag_08',
    'battle_get_session_flags','func_00208DC8'])trap(name);
 let calls=0;
 if(custom){
  m.w32(base+44,0x80200100);
  m.trap(0x80200100,c=>{assert.equal(c.r32(base+56),1);c.set('v0',calls++?0xffffffff:3);});
 }
 m.call(0x801d2700);
 assert.equal(calls,custom?2:0);
 assert.equal(m.r8(stream+16),shifted&&padding!==0x40?0x41:0x1e);
 assert.equal(m.r32(base+56),0);assert.equal(m.get('sp'),0x807ff000);
}
// Verify the high-only playback owner independently of the custom attack module.
for(const shifted of [false,true]){
 const {m,owner,stream,tail,trap}=scene(shifted);
 const actor=owner+0x1c4+9*0xf8,child=0x80710000,offset=shifted?0x900:0x100;
 const lookups=[],resets=[];
 trap('battle_roster_lookup_actor',c=>{
  lookups.push(c.get('a0'));c.set('v0',c.get('a0')===9?actor:0);
 });
 trap('battle_pose_reset_state',c=>resets.push(c.get('a0')));
 trap('func_0025FC94',()=>assert.fail('Visual submitted for a missing actor'));
 m.w32(actor,child);
 for(const [type,width,id] of [[1,5,9],[2,7,9],[5,6,255],[0x17,9,255]]){
  m.w8(0x801e5c70+type,width);m.w32(stream+4,0);
  m.w32(tail+0x810,offset);m.w32(tail+0x814,offset+width+3);
  const packet=Buffer.alloc(width+3);
  packet.set([type,0,0,id,1]);if(width>5)packet[5]=255;
  packet.set([0x40,0,1],width);m.load(stream+16+offset,packet);
  m.call(0x801db8ec);
  assert.equal(m.r32(tail+0x810),offset+width);
  assert.equal(m.r32(stream+4),1);assert.equal(m.get('sp'),0x807ff000);
 }
 assert.deepEqual(lookups,[9,9,255,255,255]);
 assert.deepEqual(resets,[child+68]);
}
for(const shifted of [false,true])for(const phase of [0,1,2])for(const terminal of [false,true]){
 const {m,stream,tail,trap}=scene(shifted);
 for(const name of ['story_event_reload_programs','story_event_free_programs','func_0004813C',
  'battle_get_clash_flag_08','battle_dispatch_state_selector'])trap(name);
 let calls=0;
 m.w32(base+40,0x80200100);m.trap(0x80200100,c=>{calls++;c.set('v0',0);});
 m.w32(tail+0x810,2045);m.w32(tail+0x814,2048);
 m.w8(stream+16+2045,0x41);m.w8(tail+0x864,phase);m.w32(tail+0x868,17);
 m.w16(0x800c4c26,terminal?65535:0);m.w32(0x801ce8c4,1);
 m.call(0x801db8ec);
 const handoff=shifted&&terminal&&phase<=1;
 assert.equal(m.r8(tail+0x864),handoff?5:phase);
 assert.equal(m.r32(tail+0x868),handoff?0:17);
 assert.equal(m.r32(0x801ce8c4),0);assert.equal(calls,1);assert.equal(m.get('sp'),0x807ff000);
}
console.log(JSON.stringify({loaderCases:loaders.length,layoutCases:cases,insertions:6,actorGuards:8,cleanup:2,interrupt:12,phase:12,maxSteps,
 result:'pass',limit:'Modeled DMA/cache helpers; no full-game or hardware-cache validation'}));
