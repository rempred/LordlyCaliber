'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict');const {FloatMips}=require('./float-mips.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
function read(p){const b=fs.readFileSync(p);if(b.readUInt32BE(0)===0x37804012)b.swap16();return b;}
const editedPath=process.argv[2],retailPath=process.argv[3],scale=Number(process.argv[4]);
const edited=read(editedPath),retail=read(retailPath);
const editedLayout=fs.existsSync(editedPath+'.layout.json')?parseLayout(editedPath+'.layout.json'):null;
const {setup}=require('./settlement-mips.cjs');
const f=Math.fround;let goths=0,soldiers=0;
for(const [image,layout,low,high,mult,min] of [[retail,null,25,50,100,1],[edited,editedLayout,10,100,scale,scale?3:0]]) {
 const sym=(a,sc)=>layout?layout.sym(a,sc):a;
 const m=new FloatMips();m.ram=new Uint8Array(0x800000);
 const wallet=0x80196a6c,award=0x8021c744,reserves=0x80190f80;
 m.trap(sym(0x801dc720,'ovl_07'),c=>{assert.equal(c.get('a0'),48);assert.equal(c.get('a1'),0);});
 for(const key of [1,5,54])for(const cf of [0,49,50,51,100])for(const pop of [0,1,999,100000])for(const base of [0,500,65535])for(const money of [0,9999998,9999999]) {
  m.r.fill(0);const call=setup(m,image,{key,cf,pop,base,money,soldiers:9,layout});
  m.w8(reserves,195);m.w8(reserves+1,220);call.run();
  const expected=base+Math.floor(Math.abs(cf-50)*pop/(cf<50?low:high));
  assert.equal(m.r32(award),expected);assert.equal(m.r32(wallet),key===54?money:Math.min(9999999,money+expected));
  assert.equal(m.r8(reserves),key===54?195:200);assert.equal(m.r8(reserves+1),key===54?220:225);goths++;
  assert.deepEqual(call.events.items,key===54?[]:[[48,0]]);assert.equal(m.get('sp'),0x807fe000);
 }
 const soldierEntry=sym(0x801d3510,'ovl_07');
 m.traps.delete(soldierEntry); // Run the real soldier calculation after the settlement service checks.
 if (layout) {
  loadScope(m,image,layout,'ovl_07',0x801ad5a0,0x101ce0,0x145210);
  loadOverflow(m,image,layout);
 } else {
  m.load(0x801d3510,image.subarray(0x127c50,0x127d30));m.load(0x801ee7f0,image.subarray(0x142f30,0x142f38));
 }
 for(const population of [0,1,99,704,999,65535])for(const morale of [0,1,50,100,127,128,173,255])for(const flags of [0,2,4,6])for(const count of [0,1,3,16]) {
  m.r.fill(0);m.set('sp',0x807ff000);m.w32(sym(0x801f1070,'ovl_07'),count);let expected=0;
  for(let i=0;i<count;++i){const site=0x801951b0+i*36;m.w16(site+0x1c,flags);m.w8(site+0x1e,morale);m.w16(site+0x20,population);
   if(flags&2)expected+=Math.max(min,Math.trunc(f(f(population)*f(f(morale===255?50:morale&127)/f(100)))*(mult/10000)));}
  m.call(soldierEntry);assert.equal(m.get('v0'),expected&255);assert.equal(m.get('sp'),0x807ff000);soldiers++;
 }
}
console.log(`PASS ${goths} completion Goth/cap/key54 cases and ${soldiers} captured-site Soldier calculations, including zero scale, morale metadata, minimums and byte wrapping.`);
