'use strict';
const resources=require('./support/resources.cjs');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const m=new FloatMips();m.ram=new Uint8Array(0x400000);
let overflowBase=0,layout=null;
const delta=0x8022e9e8-0x29e218,actor=0x80300010,program=0x80310010;
if(process.argv[8]&&process.argv[9]){
 const cand=fs.readFileSync(process.argv[8]);if(cand.readUInt32BE(0)===0x37804012)cand.swap16();
 layout=parseLayout(process.argv[9]);
 loadScope(m,cand,layout,'slab:loader-dma-0029a4c0',0x8022ac90,0x29a4c0,0x2a8d20);
 loadScope(m,cand,layout,'ovl_10',0x801ad5a0,0x1f0a30,0x213b10);
 overflowBase=loadOverflow(m,cand,layout);
}else{
 m.load(0x29d000+delta,rom.subarray(0x29d000,0x2a8d00));
 m.load(0x801ceee0,rom.subarray(0x212370,0x212f00));
 if(process.argv[5])m.load(0x8022e9e8,fs.readFileSync(process.argv[5]));
 if(process.argv[6])m.load(0x801c1aa4,fs.readFileSync(process.argv[6]));
 if(process.argv[7])m.load(0x801ceee0,fs.readFileSync(process.argv[7]));
}
const sym=a=>layout?layout.sym(a):a;
const sp=overflowBase?Math.min(0x8037fe00,overflowBase-0x200):0x803ffe00;
m.load(0x8009c970,rom.subarray(0x2cd70,0x2cda0));
m.trap(sym(0x80232e44),c=>c.set('v0',program)); // Resource registry supplies the ROM pose allocation.
let audio=[];
m.trap(sym(0x801c5938),c=>audio.push([c.get('a0')===0x800eb240?0:1,c.get('a1')]));
// Distinguish float_002a89b0.position from zero-filled memory at a wrong address.
const origin=[12.5,-8.25,3.75];
origin.forEach((value,i)=>m.writeFloat(sym(0x80239180)+0xc0+4*i,value));
let projections=0;
m.trap(sym(0x8022d534),c=>{
 assert.deepEqual([0,4,8].map(offset=>c.readFloat(c.get('a0')+offset)),origin);
 projections++;
 assert.equal(c.get('a2'),actor+0xa0);c.writeFloat(c.get('a1'),987);c.writeFloat(c.get('a1')+4,654);
});
const rows=[];let steps=0,unbound=0;
for(const source of resources.actorBanks(rom)){
 const descriptor=rom.subarray(source.descriptorKey+0x594284),key=descriptor.readUInt32BE(4);
 const data=resources.decoded(rom,key);
 m.load(program-16,Buffer.alloc(data.length+32,0xa7));m.load(program,data);
 const count=data.readUInt32BE(0)/4;
 for(let state=0;state<count;state++){
  if(data.readUInt32BE(state*4)>=data.length){unbound++;continue;}
  m.load(actor-16,Buffer.alloc(0x170,0xa7));m.load(actor,Buffer.alloc(0x150));
  for(let i=0;i<16;i++)m.w8(actor+i,255);
  m.w32(actor+0xe8,source.bank);m.w32(actor+0xf0,0xffffffff);m.w16(actor+0x134,state);
  m.writeFloat(actor+0x11c,1.25);m.writeFloat(actor+0x120,-2.5);m.writeFloat(actor+0x124,3.75);
  m.set('sp',sp);const calls=[];
  for(let tick=0;tick<24;tick++){
   audio=[];m.set('a0',actor);m.call(sym(0x8022e9e8),0x80000100,200000);assert.equal(m.get('sp'),sp);steps+=m.steps;
   calls.push([m.r32(actor+0xf0)|0,m.r32(actor+0xf4)|0,m.r32(actor+0xf8)|0,m.r16(actor+0x134)<<16>>16,m.r16(actor+0x136)<<16>>16,
    ...[0,4,8].map(o=>m.r32(actor+0x11c+o)),Buffer.from(m.ram.subarray(m.phys(actor),m.phys(actor)+32)).toString('hex'),m.get('v0'),audio]);
  }
  for(let i=0;i<16;i++){assert.equal(m.r8(actor-16+i),0xa7);assert.equal(m.r8(actor+0x150+i),0xa7);assert.equal(m.r8(program-16+i),0xa7);assert.equal(m.r8(program+data.length+i),0xa7);}
  rows.push({bank:source.bank,state,calls});
 }
}
assert.ok(projections>0,'No positional sound was projected');
fs.writeFileSync(process.argv[3],JSON.stringify({rows,unbound,steps}));
console.log(`Original actor pose: ${rows.length} programs, ${rows.length*24} invocations, ${unbound} end-of-resource pointers; ${steps} instructions. Registry/projector/audio services controlled.`);
