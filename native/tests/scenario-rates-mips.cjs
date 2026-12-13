'use strict';
// Compiled scenario gates and original/rebuilt candidate draw/removal instructions.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const fixture=JSON.parse(fs.readFileSync(process.argv[2]));
function read(file){const b=fs.readFileSync(file);if(b.readUInt32BE(0)===0x37804012)b.swap16();return b;}
const rom=read(fixture.rom),retail=read(fixture.sourceRom),ram=at=>(at+0x800ab8c0)>>>0;
function cpu(image){const m=new Mips();m.ram=new Uint8Array(0x400000);
 m.load(ram(0x13c060),image.subarray(0x13c060,0x13c49c));m.load(0x8009da50,image.subarray(0x2de50,0x2def4));return m;}
function clobber(m){for(const r of ['v0','v1','a0','a1','a2','a3','t0','t1','t2','t3','t4','t5','t6','t7','t8','t9'])m.set(r,0xdeadbeef);}
let gates=0,draws=0,removals=0;
const m=cpu(rom);
for(let key=0;key<256;key++)for(const flag of [0,1,7]){
 const branch=fixture.rates.rows[key]?.[flag?'normal':'alternate'];
 const divisor=branch?.mode==='override'?branch.divisor:fixture.global.divisor;
 const pass=branch?.mode==='override'?branch.passCount:fixture.global[flag?'normalPassCount':'alternatePassCount'];
 const samples=[...new Set([0,1,2,pass-1,pass,pass+1,divisor-1,divisor,0x3fffffff].filter(n=>n>=0&&n<0x40000000))];
 for(const random of samples)for(const alignment of [0,8]){
  const sp=0x803ffe00+alignment;m.r.fill(0);m.ram.fill(0xa5,m.phys(sp-0x80),m.phys(sp+0x80));
  m.set('sp',sp);m.set('s3',0x12343333);m.set('s7',0x12347777);m.w8(0x8018f481,key);
  m.w8(0x801e7e18+key*12,4);
  m.trap(0x801dc054,c=>c.set('v0',0));
  let dma=0,flags=0,rolls=0;
  m.trap(0x80089f80,c=>{
   assert.equal(c.get('a0'),fixture.dataOffset+key*16);
   const dest=c.get('a1');
   assert.ok(dest>=sp-160 && dest+16<=sp);
   assert.equal(dest%8,0);
   assert.equal(c.get('a2'),16);
   c.load(dest,rom.subarray(c.get('a0'),c.get('a0')+16));clobber(c);dma++;
  });
  m.trap(0x80186210,c=>{assert.equal(c.get('a0'),17);clobber(c);c.set('v0',flag);flags++;});
  m.trap(0x80092a60,c=>{clobber(c);c.set('v0',random);rolls++;});
  m.call(ram(0x13c060));
  assert.equal(m.get('s3'),0x12343333);assert.equal(m.get('s7'),0x12347777);assert.equal(m.get('sp'),sp);
  assert.equal(dma,1);assert.equal(flags,1);assert.equal(rolls,random%divisor<pass?31:1);
  for(let at=0;at<0x80;at++)assert.equal(m.r8(sp+at),0xa5);
  gates++;
 }
}
// Reject every candidate at the first eligibility call. Its argument exposes
// the actual order of the full draw without depending on compiler registers.
for(const image of [retail,rom]){
 const c=cpu(image),sp=0x803ffe08,base=0x80250000;
 c.w8(0x801e7e18,4);
 c.trap(0x801dc054,m=>m.set('v0',0));
 c.trap(0x80186210,m=>m.set('v0',1));
 c.trap(0x80089f80,m=>{m.w32(m.get('a1')+8,1);m.w32(m.get('a1')+12,1);});
 for(let i=0;i<30;i++){c.w32(0x801f0cb0+i*4,base+i*256);c.w32(base+i*256,0x40011);}
 function check(remaining,random){
   c.r.fill(0);c.set('sp',sp);
   const expected=[],actual=[],slots=Array.from({length:30},(_,i)=>i);
   let rolls=0;
   c.trap(0x80092a60,m=>{
    const value=slots.length===remaining?random:0;
    if(rolls++)expected.push(slots.splice(value%slots.length,1)[0]);
    clobber(m);m.set('v0',rolls===1?0:value);
   });
   c.trap(0x801d935c,m=>{actual.push((m.get('a0')-base)/256);m.set('v0',1);});
   c.call(ram(0x13c060));
   assert.equal(rolls,31);assert.equal(actual.length,30);assert.deepEqual(actual,expected);
   assert.equal(c.get('sp'),sp);
 }
 for(let remaining=1;remaining<=30;remaining++){
  for(const random of [0,1,remaining-1,remaining,0x3fffffff]){check(remaining,random);draws++;}
  for(let chosen=0;chosen<remaining;chosen++){check(remaining,chosen);removals++;}
 }
}
console.log('PASS scenario rates', {gates,draws,removals});
