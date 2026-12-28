'use strict';
// Compare the exported C constructor with the original ROM and known pose markers.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const {stored,decoded}=require('./support/resources.cjs');
function image(file) {
 const bytes=fs.readFileSync(file);
 return bytes.readUInt32BE(0)===0x37804012?bytes.swap16():bytes;
}
const rom=image(process.argv[2]),raw=k=>stored(rom,k),decode=k=>decoded(rom,k);
const widths=[1,3,3,2,2,2,1,1,1,1,1,1,4,3,3,2,3,3,3,3,3,4];
// Optional freshly exported ROM: run the entire allocation owner, including
// setup, marker traversal and cleanup. Resource services provide the input bank;
// widths, control flow, marker writes and return behavior execute as ROM MIPS.
let full, baselineFull;
function fullOwner(image, layoutPath) {
 const layout=layoutPath?parseLayout(layoutPath):null;
 const sym=a=>layout?layout.sym(a,'ovl_10'):a;
 const m=new Mips();m.ram=new Uint8Array(0x400000);
 if(layout){
  loadScope(m,image,layout,'ovl_10',0x801ad5a0,0x1f0a30,0x213b10);
  loadOverflow(m,image,layout);
 }else{
  m.load(0x801bdb70,image.subarray(0x201000,0x213a00));
 }
 m.load(sym(0x801ceee0),Buffer.from(widths));
 const ovfBase=layout&&layout.overflow?layout.overflow.ramBase:0;
 const sp=ovfBase?Math.min(0x8037fe00,ovfBase-0x200):0x803ffe00;
 const body=0x80200010,poses=0x80210000,meta=0x80220000,fields=0x80221000,desc=0x80222000,table=0x80223000;
 m.w32(sym(0x801d0690),0x80240000);
 const legacyPolicies=image.subarray(0x27c5100,0x27c5108).toString()==='LC05VPOL';
 let waveAPolicyBack=0;
 if(!legacyPolicies && image.subarray(0x27c4c00,0x27c4c08).toString()==='LC05ARTE'){
  const ver=image.readUInt32BE(0x27c4c08);
  const baseVer=ver>=5?ver-4:ver;
  if(baseVer>=3){
   const allocOff=image.readUInt32BE(0x27c4c0c), prefix=image.readUInt32BE(0x27c4c14);
   const handleStart=image.readUInt16BE(allocOff+4);
   waveAPolicyBack=handleStart-prefix;
  }
 }
 const policies=legacyPolicies||waveAPolicyBack>0;
 const policyBack=legacyPolicies?image.readUInt16BE(0x207a6c):waveAPolicyBack;
 const drteKey=image.subarray(0x27c4d00,0x27c4d08).toString()==='LC05DRTE'
  ?(image.readUInt32BE(0x27c4d0c)-0x594280):0x3b6cd0;
 const dirKeys=[0x3b6cd0,drteKey,image.readUInt32BE(0x2060e8)];
 let variants=[];
 m.trap(sym(0x801be138),c=>c.set('v0',1));m.trap(sym(0x801be18c),c=>c.set('v0',0));
 for(const p of [sym(0x801be0dc),0x8016f5e0])m.trap(p,c=>{variants.push(c.get('a0'));c.set('v0',c.get('a0'));});
 let heap;
 for(const p of [0x80071c04,0x80070f30])m.trap(p,c=>{const at=heap;heap+=(c.get('a0')+15)&~15;c.set('v0',at);});
 m.trap(0x8009daf4,c=>c.set('v0',dirKeys.includes(c.get('a0'))?4:16));
 m.trap(0x8009dbb8,c=>{if(dirKeys.includes(c.get('a1')))m.w32(c.get('a0'),1);else [1,2,3,4].forEach((v,i)=>m.w32(c.get('a0')+i*4,v));});
 for(const p of [0x8009dd38,0x8009df48])m.trap(p,c=>c.set('v0',({1:meta,2:poses,3:fields,4:table})[c.get('a0')]));
 m.trap(0x800712c4,()=>{});m.trap(0x80093380,c=>m.load(c.get('a0'),Buffer.alloc(c.get('a1'))));
 m.trap(0x80093060,c=>m.load(c.get('a1'),Buffer.from(m.ram.subarray(m.phys(c.get('a0')),m.phys(c.get('a0'))+c.get('a2')))));
 const fn=(bank,count,id=2,item=0,policy=511)=>{
  variants=[];if(policies)m.w16(0x80240000-policyBack+id*2,policy);
  // The real constructor derives count from directory[0], so fixtures use a
  // valid directory and cannot fake a conflicting count beside it.
  assert.equal(bank.readUInt32BE(0)>>>2,count);
  m.load(body-16,Buffer.alloc(208,0xa7));m.load(poses,bank);m.load(fields,Buffer.alloc(128));m.w32(meta,4);heap=0x80300000;
  m.set('sp',sp);[body,id,id,0].forEach((v,i)=>m.set('a'+i,v));m.w32(sp+0x10,0);m.w32(sp+0x14,item);
  m.call(sym(0x801c27f8),0x80000100,100000);assert.equal(m.get('v0'),body);assert.equal(m.get('sp'),sp);
  assert.deepEqual(Buffer.from(m.ram.subarray(m.phys(body-16),m.phys(body))),Buffer.alloc(16,0xa7));
  assert.deepEqual(Buffer.from(m.ram.subarray(m.phys(body+176),m.phys(body+192))),Buffer.alloc(16,0xa7));
  assert.deepEqual(Buffer.from(m.ram.subarray(m.phys(poses),m.phys(poses)+bank.length)),bank);
  fn.variants=variants;
  return [0xa8,0xaa,0xac,0xae].map(p=>m.r16(body+p));
 };
 return fn;
}
baselineFull=fullOwner(rom);
if(process.argv[4])full=fullOwner(image(process.argv[4]),process.argv[5]);
const routes=raw(0x315736),directory=raw(0x3b6cd0),keys=new Set();
for(let id=1;id<165;id++)for(let flags=0;flags<4;flags++){
 const handle=routes.readUInt16BE(routes.readUInt16BE(0)+id*8+flags*2)&4095;
 keys.add(directory.readUInt32BE((handle-1)*4));
}
let realCases=0;
for(const key of keys){
 const members=raw(key),bank=decode(members.readUInt32BE(4));const count=bank.readUInt32BE(0)>>>2; // Original205E30/205E3C/205E44 publishes this count.
 const original=baselineFull(bank,count);
 if(full)assert.deepEqual(full(bank,count),original,'unchanged descriptor '+key.toString(16));
 realCases++;
}
function bank(first,second,count=100){
 const programs=Array.from({length:count},()=>Buffer.from([0]));if(count>38)programs[38]=Buffer.from([first.length,...first.flat()]);if(count>88)programs[88]=Buffer.from([second.length,...second.flat()]);
 const bytes=Buffer.alloc(count*4);let cursor=count*4;programs.forEach((p,i)=>{bytes.writeUInt32BE(cursor,i*4);cursor+=p.length;});return Buffer.concat([bytes,...programs]);
}
function lastTwo(records,useWide){let last=65535,previous=65535;for(const r of records)if(r[0]===1||(useWide&&r[0]===21)){previous=last;last=r[1]+(r[0]===21?256*r[2]:0);}return [last,previous];}
const fixtures=[[],[[1,17,6]],[[21,44,1,2]],[[1,7,0],[3,4],[21,255,255,2],[4,0],[21,0,1,2]],widths.map((n,i)=>[i,...Array(n-1).fill(i)]),Array.from({length:255},(_,i)=>i%2?[1,i,2]:[21,i,2,2])];
let fullCases=0;
if(full)for(const first of fixtures)for(const second of fixtures)for(const count of [1,38,39,50,87,88,89,100]) {
 const bytes=bank(first,second,count),expected=[...(count>38?lastTwo(first,true):[65535,65535]),...(count>88?lastTwo(second,true):[65535,65535])];
 assert.deepEqual(full(bytes,count),expected);fullCases++;
}
let equipmentCases=0;
if(full)for(let id=0;id<256;id++)for(const item of [0,277]) {
 const bytes=bank([],[],100);
 baselineFull(bytes,100,id,item);const expected=baselineFull.variants;
 full(bytes,100,id,item,expected[0]);assert.deepEqual(full.variants,expected,`equipment class ${id} item ${item}`);equipmentCases++;
}
const report={fullCases,equipmentCases,realCases};
if(process.argv[3])fs.writeFileSync(process.argv[3],JSON.stringify(report,null,2)+'\n');
console.log(JSON.stringify(report));
