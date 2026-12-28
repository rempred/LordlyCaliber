'use strict';
const {decodeLz}=require('./support/resources.cjs');
const {parseLayout,loadScope,loadOverflow,readShiftableManifest}=require('./support/linked-layout.cjs');
// Read-only native lookup checks. No console/emulator is started. Resource I/O
// and release are traps; the world-map ID selection and record scan are retail
// instructions. Pass a newly exported ROM to cover relocated text as well.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const romPath=process.argv[2];
const image=fs.readFileSync(romPath);
if(image.readUInt32BE(0)===0x37804012)image.swap16();
assert.equal(image.readUInt32BE(0),0x80371240);
const layout=fs.existsSync(romPath+'.layout.json')?parseLayout(romPath+'.layout.json'):null;
const manifest=readShiftableManifest(image);
const waveALoc=image.length>=0x237cb4a+64&&image.subarray(0x237cb4a,0x237cb4a+8).toString('ascii')==='LCLOCT01'&&image.readUInt32BE(0x237cb4a+8)===2;
const key=waveALoc?((image.readUInt32BE(0x237cb4a+12)-0x594280)>>>0):image.readUInt32BE(0x66d78),at=0x594280+key;
assert.ok(at+image.readUInt32BE(at)+4<=image.length);
const text=Buffer.from(decodeLz(image,at+8,image.readUInt32BE(at+4)));
const rows=[];for(let start=0;start<text.length;){const end=text.indexOf('\r\n',start);assert.ok(end>=start);rows.push(text.subarray(start,end));start=end+2;}
assert.equal(rows.length,48);
function machine(){
 const m=new Mips();m.ram=new Uint8Array(0x800000);
 m.load(0x80163910,image.subarray(0x39810,0x66e10));
 if(layout){
  loadScope(m,image,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
  loadScope(m,image,layout,'slab:cold-boot-loader-00079730',0x8019a7a0,0x79730,0x87200);
  loadOverflow(m,image,layout);
 } else {
  m.load(0x8019a7a0,image.subarray(0x79730,0x87200));
 }
 if(manifest&&manifest.campaignDataRom&&manifest.campaignDataSize){
  const h=manifest.campaignDataRom;
  m.load(0x801b0000,image.subarray(image.readUInt32BE(h+12),image.readUInt32BE(h+12)+image.readUInt32BE(h+16)));
 } else {
  const header=image.lastIndexOf('LCCAMP01');
  if(header>=0)m.load(0x8019a7a0,image.subarray(image.readUInt32BE(header+12),image.readUInt32BE(header+12)+image.readUInt32BE(header+16)));
 }
 m.set('sp',0x807ff000);return m;
}
const fn79=a=>layout?layout.sym(a,'slab:cold-boot-loader-00079730'):a;
for(let location=1;location<=40;location++){
 const m=machine(),context=0x80700000;let selector;
 m.set('v0',context);m.w16(context+0x1da,0);m.w8(context+0x1de,location);
 m.trap(fn79(0x8019e294),()=>{selector=m.get('a0');m.set('ra',0x80000100);});
 m.call(fn79(0x8019b0c0));assert.equal(selector,0x3b000|(location-1),'native location ID selects its own description');
}
const fn559f8=layout?layout.sym(0x8017faf8,'slab:cold-boot-loader-00040e80'):0x8017faf8;
let runtimeKey=key;
if(waveALoc&&layout){
 const m=machine();let allocNext=0x80680000,capturedKey=0;
 m.trap(0x80070f30,c=>{c.set('v0',allocNext);allocNext+=0x600;});
 m.trap(fn559f8,c=>{capturedKey=c.get('a1')>>>0;c.set('ra',0x80000100);});
 m.set('a0',0x80710000);m.set('a1',11);m.set('a2',0);m.set('a3',0);
 m.call(layout.sym(0x801805d0,'slab:cold-boot-loader-00040e80'));
 assert.equal(capturedKey,key,'Wave A func_000564d0 selects relocated lc_text_key_locations');
 runtimeKey=capturedKey;
}
for(let record=0;record<rows.length;record++){
 const m=machine(),output=0x80710000;
 m.trap(0x8009dd38,()=>{assert.equal(m.get('a0')>>>0,key);m.load(0x80600000,text);m.set('v0',0x80600000);});
 m.trap(0x800712c4,()=>{});
 m.load(output,Buffer.alloc(0x502,0xa5));
 m.set('a0',output);m.set('a1',waveALoc?runtimeKey:m.r32(0x80190e4c+11*4));m.set('a2',record);
 m.call(fn559f8,0x80000100,1000000);
 assert.equal(m.get('v0'),output+rows[record].length);
 assert.deepEqual(Buffer.from(m.ram.subarray(m.phys(output),m.phys(output)+rows[record].length+2)),Buffer.concat([rows[record],Buffer.from('\r\n')]));
 assert.equal(m.r8(output+rows[record].length+2),0xa5);
 assert.equal(m.get('sp'),0x807ff000);
}
console.log('Location descriptions: 40 native location selectors and 48 native record reads passed. Rendering and full-game loading are not simulated.');
