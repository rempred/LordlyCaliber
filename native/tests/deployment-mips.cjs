'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const romPath=process.argv[2],limit=Number(process.argv[3]);
const rom=fs.readFileSync(romPath);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const layout=fs.existsSync(romPath+'.layout.json')?parseLayout(romPath+'.layout.json'):null;
const sym=(a,sc)=>layout?layout.sym(a,sc):a;
let cases=0;
function cpu(count,legion=false){
 const m=new Mips();m.ram=new Uint8Array(0x800000);
 loadScope(m,rom,layout,'ovl_07',0x801ad5a0,0x101ce0,0x145210);
 loadOverflow(m,rom,layout);
 m.set('sp',0x807ff000);m.w32(0x801f367c,50);
 for(let i=0;i<50;i++){const p=0x80700000+i*192;m.w32(0x801f0cb0+i*4,p);m.w8(p+4,i);
  m.w32(p,i<count?0x39|(legion?0x40:0):i<30?0x38:0x31);}
 m.trap(0x801f69fc,()=>{});m.trap(sym(0x801dd244,'ovl_07'),c=>c.set('v0',1));return m;
}
for(let count=0;count<=30;count++)for(const legion of [false,true]) {
 const m=cpu(count,legion);m.call(sym(0x801b8aa8,'ovl_07'));assert.equal(m.get('v0'),Math.max(0,limit-count));assert.equal(m.get('sp'),0x807ff000);
 const opened=[];m.trap(sym(0x801b8780,'ovl_07'),c=>c.set('v0',0x80740000));m.trap(sym(0x801dc910,'ovl_07'),()=>{});
 m.trap(0x80205dc8,()=>opened.push(true));m.trap(0x8020cda0,()=>{});m.trap(0x800712c4,()=>{});
 m.call(sym(0x801b8b70,'ovl_07'));assert.equal(opened.length,count<limit?1:0);assert.equal(m.get('sp'),0x807ff000);cases++;
 // The Legion confirmation also checks the total number of constituent squads.
 for(let group=1;group<=5;group++) {
  const c=cpu(count,true),strings=[];
  c.w32(0x80700000,c.r32(0x80700000)|0x40);
  c.w8(0x80213780,1);c.w8(0x80213781,0);c.w8(0x80213782,0);c.w32(0x801f39a8,0);
  c.w16(0x801f36d0,0);c.w8(0x801f3680,0);
  c.trap(0x800712c4,()=>{});
  c.trap(sym(0x801da1ac,'ovl_07'),x=>x.set('v0',group));
  c.trap(sym(0x801da228,'ovl_07'),x=>x.set('v0',0));
  c.trap(sym(0x801da0a8,'ovl_07'),x=>x.set('v0',0x80750000));
  c.trap(0x8020cda0,()=>{});
  c.trap(sym(0x801d9474,'ovl_07'),x=>strings.push(x.get('a0')));
  c.call(sym(0x801cb940,'ovl_07'));
  const remaining=Math.max(0,limit-count);
  const allowed=c.r16(0x801f36d0)===0x7c;
  assert.equal(allowed,remaining>=group);
  if(!allowed){assert.equal(c.r16(0x801f36d0),0x19);assert.deepEqual(strings,[group,limit-remaining,remaining]);}
  cases++;
 }
}
console.log(`PASS ${cases} deployment cases at limit ${limit}: capacity, full/overfull maps, enemy exclusion, individual Legion squads, menu entry and rejection-message counts.`);
