'use strict';
// Run the Wave A linked ovl_14 scene dispatcher, comparing unchanged control paths with
// the original ROM. External storage, callbacks and the task scheduler are observed services.
const assert=require('node:assert/strict');
const {FloatMips: ControlMips}=require('./float-mips.cjs');
const {readRom, readLayout, symbolAddress, loadOverlay, loadClassAndOverflow}=require('./support/shiftable-rom.cjs');
const origRom=readRom(process.argv[2]);
const candRom=readRom(process.argv[3]);
const layout=readLayout(process.argv[3]);
const flagGet=Number(process.argv[4]), flagSet=Number(process.argv[5]);
const origEntry=0x802282b8;
const candEntry=symbolAddress(layout, 'func_00284288', origEntry);
const updateEntry=symbolAddress(layout, 'lc_scene_sprites_update', 0);
assert.ok(updateEntry !== 0, 'Wave A lc_scene_sprites_update symbol missing');
const poseSweep=symbolAddress(layout, 'cutscene_actor_update_all', 0x80230fd4);
const sceneMgr=symbolAddress(layout, 'g_cutscene_scene_manager', 0x8022a974);
const scriptStream=symbolAddress(layout, 'g_cutscene_script_stream', 0x8022a958);
const scriptCursor=symbolAddress(layout, 'g_cutscene_script_cursor', 0x8022a950);
const scriptObj=symbolAddress(layout, 'D_8022A970', 0x8022a970);
const scriptCounter=symbolAddress(layout, 'D_8022A990', 0x8022a990);
function mount(m, patched){
 const r=patched?candRom:origRom;
 loadOverlay(m, r, 14, 0x80225890, 0x281860, 0x286bd0);
 if(patched)loadClassAndOverflow(m, r, layout);
}
function run(words,patched,mode=2,initial={}){
 const m=new ControlMips();m.ram=new Uint8Array(0x800000);
 mount(m, patched);
 m.set('sp',0x80350000);const stream=0x80300000,obj=0x80310000,flags={...initial},calls=[];
 words.forEach((w,i)=>m.w32(stream+i*4,w>>>0));
 m.w32(patched?scriptStream:0x8022a958,stream);
 m.w32(patched?scriptCursor:0x8022a950,0);
 m.w32(patched?scriptObj:0x8022a970,obj);
 m.w8(0x8018fc19,mode);
 m.trap(flagGet,c=>{c.set('v0',flags[c.get('a0')]||0);});
 m.trap(flagSet,c=>{flags[c.get('a0')]=c.get('a2');calls.push([c.get('a0'),c.get('a1'),c.get('a2')]);});
 m.trap(0x8016fef4,c=>{calls.push(['native',c.get('a0')]);c.set('v0',1);});
 if (words[0] === 0x80000009) {
   m.w32(patched?sceneMgr:0x8022a974,obj);
   m.w32(0x80239110+4*words[1],0x8023aa20);
   m.load(0x802377e0,origRom.subarray(0x2a7010,0x2a7060));
   m.trap(0x8020dd60,c=>{
     calls.push([c.get('a0'),c.get('a1'),c.r32(0x80220f68),c.r32(0x80220f6c),c.r32(0x80220f70)]);
     c.set('v0',0x80312468);
   });
 }
 m.call(patched?candEntry:origEntry,0x80000080);
 assert.equal(m.get('sp'),0x80350000);
 return {flags,calls,result:m.get('v0'),resume:m.r32(patched?scriptCursor:0x8022a950),counter:m.r32(patched?scriptCounter:0x8022a990),handle:m.r32(obj)};
}
const stop=0x80000001;
for(const patched of [false,true]){
 const actual=run([0x80000009,3,-750,500,14500,stop],patched);
 assert.deepEqual(actual.calls,[[0x8023aa20,0,0xbf400000,0x3f000000,0x41680000]]);
 assert.equal(actual.handle,0x80312468);
}
for(const mode of [0,1,2])for(const w of [[stop],[0x8e,123,456,stop],[1,0,0x80000000,stop],[0x8f,0,1,5,1,0x80000002,stop]])assert.deepEqual(run(w,true,mode),run(w,false,mode));
for(const flag of [0,98,255,256,767])for(const state of [0,1,2]){
 const actual=run([0x8e,0x4c430000|flag,state,stop],true,2,{[flag]:1});
 assert.equal(actual.flags[flag],state===1?1:0);assert.equal(actual.calls.length,1);
}
for(const state of [0,1]){
 const a=run([0x8f,0,state,0x4c430100,1,0x80000002,0,0x80000000,stop],true,2,{256:state});assert.equal(a.counter,1);
 const b=run([0x8f,0,state,0x4c430100,1,0x80000002,0,0x80000000,stop],true,2,{256:1-state});assert.equal(b.counter,0);
}
console.log('31 target-dispatcher checks: original controls, legacy queries, OFF/ON/Toggle and conditional custom flags.');
// Position tween executes beside the native pose sweep.
{
 const m=new ControlMips();m.ram=new Uint8Array(0x800000);mount(m,true);m.set('sp',0x80350000);
 const root=0x80310000,sprite=0x80314000,stream=0x80318000;
 m.w32(sceneMgr,root);m.w32(root+0x1ac0,sprite);m.w32(sprite+0x24,10);m.w32(sprite+0x28,-20);m.w8(0x8018fc19,0);
 let poses=0;m.trap(poseSweep,()=>{poses++;m.w32(sprite+0x3c,77);});
 function dispatch(w){w.forEach((v,i)=>m.w32(stream+i*4,v>>>0));m.w32(scriptStream,stream);m.w32(scriptCursor,0);m.call(candEntry,0x80000080);}
 dispatch([0x8e,0x4c4d0000,50,0x8e,0x4c4e0000,60,0x8e,0x4c540000,4,stop]);
 for(let i=1;i<=4;i++){m.call(updateEntry,0x80000080);assert.equal(m.r32(sprite+0x24),10+10*i);assert.equal(m.r32(sprite+0x28)|0,-20-10*i);assert.equal(m.r32(sprite+0x3c),77);}
 assert.equal(poses,4);m.call(updateEntry,0x80000080);assert.equal(m.r32(sprite+0x24),50);
 dispatch([0x8e,0x4c500000,-7,0x8e,0x4c510000,9,stop]);assert.equal(m.r32(sprite+0x24)|0,-7);assert.equal(m.r32(sprite+0x28)|0,-9);
 dispatch([0x8e,0x4c4d0000,13,0x8e,0x4c4e0000,9,0x8e,0x4c540000,4,stop]);
 m.w32(root+0x1ac0,0);m.call(updateEntry,0x80000080);assert.equal(m.r32(sprite+0x24)|0,-7);
 console.log('Target sprite motion: four-update path, final position, unchanged pose output, placement and released-slot handling passed.');
}
