'use strict';
// Execute the retail Army card's identity load and the portrait token decoder.
// Only the image-cache fetch is substituted; selector decisions remain MIPS.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
assert.equal(require('node:crypto').createHash('sha256').update(rom).digest('hex'),
 '571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a');
const m=new Mips();m.load(0x8016af80,rom.subarray(0x40e80,0x66e10));
// Placement from accepted C6BEC's qualified ROM owner, not the boot mapping.
const part=require('../game/accepted/rom-owners.json').sources.flatMap(s=>s.parts).find(p=>p.code&&p.start===0xc6bec);
const delta=part.address-part.start;
assert.equal(delta,0x801135a0);
m.load(0xc77a8+delta,rom.subarray(0xc77a8,0xc77cc));
let selected=-1,member=-1;
m.trap(part.address,c=>{selected=c.get('a0');});
const cards=[];
for(let identity=0;identity<165;++identity)for(let current=0;current<165;++current){
 m.w8(0x80193bc0+56+17,identity);m.w8(0x80193bc0+56+18,current);
 m.set('s0',1);m.set('sp',0x803ffe00);selected=-1;
 m.call(0xc77a8+delta,0xc77cc+delta);assert.equal(selected,identity);
 cards.push([identity,current,selected]);
}
const image=0x80340000,out=0x80350000,portraits=[];
m.trap(0x8007938c,c=>{assert.equal(c.get('a0'),0x1dfb6ea);member=c.get('a1');c.set('v0',image);});
for(let identity=0;identity<186;++identity)for(let variant=0;variant<2;++variant){
 member=-1;m.w32(out,0);m.set('sp',0x803ffe00);m.set('a0',identity);m.set('a1',variant);m.set('a2',out);
 m.call(0x8016fcec);let token=0;
 if(m.get('v0')){assert.equal(m.get('v0'),image);const palette=(m.r32(out)-image-1920)/160;assert(Number.isInteger(palette));token=member*8+palette;}
 portraits.push([identity,variant,token]);
}
const candidatePortraits=[];
if(process.argv[4]) {
 const candPath=process.argv[4];
 const candidate=fs.readFileSync(candPath);if(candidate.readUInt32BE(0)===0x37804012)candidate.swap16();
 const layout=fs.existsSync(candPath+'.layout.json')?parseLayout(candPath+'.layout.json'):null;
 m.ram=new Uint8Array(0x800000);
 if(layout){
  loadScope(m,candidate,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
  loadOverflow(m,candidate,layout);
 }else{
  m.load(0x8016af80,candidate.subarray(0x40e80,0x66e10));
 }
 const fn45bec=layout?layout.sym(0x8016fcec,'slab:cold-boot-loader-00040e80'):0x8016fcec;
 assert.equal(candidate.subarray(0x5dc80,0x5dc88).toString(),'LC05CLAS');
 const data=candidate.readUInt32BE(0x5dc80+12),size=candidate.readUInt32BE(0x5dc80+16),base=candidate.readUInt32BE(0x5dc80+24);
 assert(data+size<=candidate.length);m.load(base,candidate.subarray(data,data+size));
 const expectedDirKey=candidate.subarray(0x27c4900,0x27c4908).toString('ascii')==='LC05AVTR'
  ?(candidate.readUInt32BE(0x27c4900+12)-0x594280)>>>0:0x1dfb6ea;
 // Only the image-cache allocation is substituted. Execute the exported resolver
 // instructions and load the exported table; compare NPCs to original MIPS above.
 m.trap(0x8007938c,c=>{assert.equal(c.get('a0')>>>0,expectedDirKey);member=c.get('a1');c.set('v0',image);});
 for(const [identity,variant,originalToken] of portraits) {
  member=-1;m.w32(out,0);m.set('sp',0x803ffe00);m.set('a0',identity);m.set('a1',variant);m.set('a2',out);
  m.call(fn45bec);let token=0;
  if(m.get('v0')){assert.equal(m.get('v0'),image);const palette=(m.r32(out)-image-1920)/160;assert(Number.isInteger(palette));token=member*8+palette;}
  if(identity>=165)assert.equal(token,originalToken,`NPC ${identity}, variant ${variant}`);
  candidatePortraits.push([identity,variant,token]);
 }
 // Use each real dialogue window constructor. Only window allocation, clearing
 // its argument buffer and fetching the cached image are supplied by the test.
 const loadOverlay = (descriptor, start, end) => {
  const row = 0x387c0 + descriptor * 40;
  const address = candidate.readUInt32BE(row) + start - candidate.readUInt32BE(row+8);
  m.load(address,candidate.subarray(start,end));
  return address;
 };
 const field = loadOverlay(3,0xec838,0xec9ec);
 const story = loadOverlay(16,0x27add4,0x27af88);
 const draw = loadOverlay(2,0xead04,0xead1c);
 const stack = 0x803ffe00;
 m.trap(0x8007f648,c=>c.set('v0',0));
 m.trap(0x80093380,c=>m.load(c.get('a0'),Buffer.alloc(c.get('a1'))));
 function windowFace(entry,id) {
  m.set('sp',stack);
  m.load(stack+16,Buffer.alloc(32));
  m.w32(stack+24,id);
  m.call(entry);
  return m.r16(0x800e835a);
 }
 function drawnToken(id,variant) {
  member=-1;
  m.set('sp',stack);m.set('a0',id);m.set('a1',variant);
  m.call(draw,draw+24);
  return m.get('v0') ? member*8+(m.r32(stack-32+16)-image-1920)/160 : 0;
 }
 const count=candidate.readUInt32BE(0x5dc80+20);
 const appearances=candidate.readUInt32BE(0x5dc80+32);
 for(let id=0;id<count;++id) {
  const face=windowFace(field,id);
  assert.equal(face,id ? 256+id : 0);
  for(const variant of [0,1])
   assert.equal(drawnToken(face,variant),m.r16(appearances+id*6+variant*2),'roster class '+id);
 }
 for(const [id,variant,token] of portraits.filter(row=>row[0]>=165))
  assert.equal(drawnToken(windowFace(story,id),variant),token,'literal NPC '+id);

 // The cutscene automatic-portrait getter's roster branch reads the primary
 // class from a 248-byte member row. Its ordinary scene-bank branch is separate.
 const actorGetter=0x80230744, actor=0x80318000, root=0x80310000, rows=0x80360000;
 m.load(actorGetter,candidate.subarray(0x29ff74,0x2a0088));
 m.w32(0x8022a974,root);m.w32(root+24,actor);m.w8(actor+0x147,0);m.w32(0x801ce8bc,rows);
 for(const id of [0,22,165,count-1,0xffffffff]) {
  m.w32(rows+524,id);m.set('a0',0);m.set('sp',stack);m.call(actorGetter);
  assert.equal(m.get('v0')|0,id===0||id===0xffffffff ? -1 : 256+id);
 }
}
fs.writeFileSync(process.argv[3],JSON.stringify({cards,portraits,candidatePortraits}));
console.log(`${cards.length} Army identity selections; ${portraits.length} portrait slots.`);
