'use strict';
const romSymbols = require('./support/attack-symbols.cjs');
// Execute native caption setup and the complete native frame callback through
// its image selection. Heap/window creation and final RDP draws are controlled;
// the text-to-ID scan, wrapper state and selected pixel bytes are real ROM code.
const assert=require('node:assert/strict');
const {AttackPlaybackMachine}=require('./attack-playback-machine.cjs');
const h=new AttackPlaybackMachine(process.argv[2]),m=h.m;
h.reset({action:25,retail:true,single:true,identity:73,current:73});
for(const pc of [romSymbols.battle_show_attack_name_panel,romSymbols.battle_effect_id_to_attack_id])m.traps.delete(pc);
const base=h.rom.readUInt32BE(0x27c5310),table=m.r32(base+20);
assert.equal(m.r32(base+8),9);
const tail=m.r32(table), cache=h.owner+0xc0, transfers=new Map();
function record(id) {
 const slot=m.r8(table+12+id);
 return slot ? tail+(slot-1)*736 : 0;
}
m.trap(0x8009da50,c=>{
 const src=c.get('a0'),dst=c.get('a1'),len=c.get('a2');
 assert.equal(len,736);assert.equal((src|dst)&15,0);
 assert(!transfers.has(src),'repeated draws hit the label cache');
 c.load(dst,h.rom.subarray(src,src+len));transfers.set(src,dst);
});
function check(id) {
 const src=record(id),dst=drawn.at(-1);
 assert.ok(dst);assert.equal(dst,transfers.get(src));
 assert.deepEqual(Buffer.from(Array.from({length:736},(_,i)=>m.r8(dst+i))),h.rom.subarray(src,src+736));
}
let heap=0x80600000,reuse=0,windows=[],drawn=[];
m.w8(0x800e9c0f,1);m.w32(romSymbols.g_display_list_cursor,0x80500000);m.w32(romSymbols.D_801D0830,0x80520000);
m.trap(romSymbols.resource_alloc,c=>{const p=heap;heap+=(c.get('a0')+15)&~15;c.load(p,new Uint8Array(c.get('a0')));c.set('v0',p);});
m.trap(0x8017c074,c=>{const p=reuse||heap;reuse=0;heap+=256;c.load(p,new Uint8Array(256));c.w32(p+0x2c,202);c.w32(p+0x30,210);windows.push(p);c.set('v0',p);});
m.trap(0x8017c2fc,()=>{});
const border=0x80521000;m.w8(border+3,0);m.w16(border+4,24);m.w16(border+6,24);
m.trap(romSymbols.battle_scene_get_cached_resource,c=>c.set('v0',border));
m.trap(romSymbols.func_001F8DDC,()=>{});
m.trap(romSymbols.func_001F913C,c=>drawn.push(c.get('a0')));
let selectedElements=[];
const execute=m.exec.bind(m);m.exec=(pc,next)=>{if(pc===h.e.lc_original_caption_element)selectedElements.push(m.get('a0'));return execute(pc,next);};
let fallback=[];m.trap(h.e.lc_original_caption_image,c=>{fallback.push(c.get('a0'));c.set('v0',border);});
const count=m.r32(base+12),ids=[15,25,...Array.from({length:count-159},(_,i)=>159+i)];
let n=0;
for(const side of [0,1])for(const id of ids) {
 const expected=record(id);if(!expected)continue;
 h.call('lc_attack_caption_name',[id,side]);const node=windows.at(-1);
 drawn=[];selectedElements=[];h.call(romSymbols.lc_caption_draw,[node]);assert.equal(selectedElements.at(-1),id,'palette uses actual action');check(id);
 assert.equal(m.r16(drawn[0]+4),90);assert.equal(m.r16(drawn[0]+6),15);n++;
}
// Keep both side labels alive and interleave drawing, including identical names.
if(count>160) {
h.call('lc_attack_caption_name',[159,0]);const left=windows.at(-1);
h.call('lc_attack_caption_name',[160,1]);const right=windows.at(-1);
for(const [node,id] of [[left,159],[right,160],[left,159]]) {drawn=[];selectedElements=[];h.call(romSymbols.lc_caption_draw,[node]);check(id);assert.equal(selectedElements.at(-1),id);}
assert.notEqual(record(159),record(160));
reuse=right;h.call('lc_attack_caption_name',[159,0]);drawn=[];h.call(romSymbols.lc_caption_draw,[right]);check(159);
}
// Unedited attacks retain the native art lookup; captions are not globally replaced.
h.call('lc_attack_caption_name',[55,1]);fallback=[];h.call(romSymbols.lc_caption_draw,[windows.at(-1)]);assert.equal(fallback.length,1);
// A permitted long name must not overwrite the adjacent side's native buffer.
const long=0x80530000;m.load(long,Buffer.from('A'.repeat(120)+'\0'));
m.w32(h.records+25*16,long);m.w8(h.owner+0x5704,0x42);
h.call('lc_attack_caption_name',[25,1]);assert.equal(m.r8(h.owner+0x5704),0x42);
drawn=[];h.call(romSymbols.lc_caption_draw,[windows.at(-1)]);check(25);
// Animations-off action entries bypass the animated caption window. Execute
// the separate original log frame, including its palette/index/image lookups.
const logEntry=0x80540000;
for(const side of [0,1])for(const id of [...ids,55]) {
 m.w32(romSymbols.g_display_list_cursor,0x80500000);m.w32(logEntry+12,h.actor(side?13:4));
 m.w8(logEntry+0x27,id);m.w8(logEntry+0x2c,255);
 drawn=[];fallback=[];selectedElements=[];
 h.call(romSymbols.lc_caption_log_draw,[logEntry,180,100]);
 const expected=record(id);
 if(expected)check(id);
 else assert.equal(fallback.length,1,'unedited log artwork retains native lookup');
 assert.equal(selectedElements.at(-1),id,'log palette uses its queued attack');
 n++;
}
h.call('lc_attack_caption_name',[25,1]);
m.w8(logEntry+0x27,25);
for(const full of [true,false]) {
 for(let i=0;i<16;i++){m.w32(cache+i*12,full?border:0);m.w32(cache+i*12+4,i);}
 let attempts=0;
 m.trap(romSymbols.resource_alloc,c=>{assert.equal(c.get('a0'),736);attempts++;c.set('v0',0);});
 drawn=[];m.w32(h.e.lc_caption_state+4,7);
 h.call(romSymbols.lc_caption_draw,[windows.at(-1)]);
 assert.equal(m.r32(h.e.lc_caption_state+4),7);
 h.call(romSymbols.lc_caption_log_draw,[logEntry,180,100]);
 assert.equal(m.r32(h.e.lc_caption_state+4),7);
 assert.equal(attempts,full?0:2);assert.deepEqual(drawn,[]);
}
m.w32(h.e.lc_caption_state+4,0);
// The shared element getter must retain the native five-argument ABI outside
// caption drawing, including the halfword equipment argument on the stack.
let forwarded;
m.trap(h.e.lc_original_caption_element,c=>{forwarded=[c.get('a0'),c.get('a1'),c.get('a2'),c.get('a3'),c.r16(c.get('sp')+18)];c.set('v0',0x5a);});
assert.equal(h.call(romSymbols.attack_get_effective_element,[57,0x1234,0x5678,0x9abc,0xdef0]),0x5a);
assert.deepEqual(forwarded,[57,0x1234,0x5678,0x9abc,0xdef0]);
console.log(`PASS ${n} animated/log frame selections, independent same-name art, both sides, and native-art fallback`);
