'use strict';
// Check the maintained loader and module across overlay reloads. DMA is controlled.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const catalog=require('../game/tools/high-attack.json');
const code=require('../tools/lib/battle-code.cjs');
const work=fs.mkdtempSync(require('node:os').tmpdir()+'/lordly-high-lifetime-');
let bootstrap, payload;
try { ({loader:bootstrap,module:payload}=code.highAttack(work)); } finally { fs.rmSync(work,{recursive:true,force:true}); }
for(const [name,bytes] of [['loader',bootstrap],['module',payload]])
 assert.equal(code.hash(bytes),catalog.sites.find(s=>s.name===name).nativeSha256);
assert.equal(payload.readUInt32BE(4),catalog.version);
const results=[];
for(const wrongAddressMarker of [false,true])for(const initialVersion of [0,20,21,22,catalog.version]){
 const m=new Mips(),base=0x80440000,entry=base+0x40,boot=0x800a4b00;
 let dmaRequests=0;
 m.load(boot,bootstrap);
 if(wrongAddressMarker)m.load(0xa0400000,payload);
 if(initialVersion){
  m.load(base,payload);m.w32(base+4,initialVersion);
  m.w32(base+0x20,1);m.w32(base+0x24,0x2000);
 }
 m.trap(0x800a020c,c=>{++dmaRequests;c.load(base,payload);});
 m.set('sp',0x807ff000);m.call(boot);
 const row={wrongAddressMarker,initialVersion,dmaRequests,
  finalVersion:m.r32(base+4),installed:m.r32(base+0x20),highWater:m.r32(base+0x24)};
 assert.equal(dmaRequests,initialVersion===catalog.version?0:1);
 assert.equal(row.finalVersion,catalog.version);
 assert.equal(row.installed,dmaRequests?0:1);
 assert.equal(row.highWater,dmaRequests?0:0x2000);
 results.push(row);
}
const references=[];
for(let i=0;i<payload.readUInt32BE(0x10);++i){
 const at=payload.readUInt32BE(0x14)+i*8,pc=payload.readUInt32BE(at),word=payload.readUInt32BE(at+4);
 const immediate=word&65535;
 assert((immediate>=0x810&&immediate<=0x8ff)||(immediate>=0x5ff0&&immediate<=0x60df));
 references.push({pc,word,shifted:((word&0xffff0000)|((immediate-0x7000)&65535))>>>0});
}
assert.equal(references.length,546);
const contexts=[];
for(const initial of [
 {name:'first overflow',alreadyFree:false,installed:0,shiftedCode:false,length:0x7f0},
 {name:'fresh context after reload',alreadyFree:false,installed:1,shiftedCode:false,length:0x100},
 {name:'fresh context with cleared flag',alreadyFree:false,installed:0,shiftedCode:true,length:0x100},
 {name:'same context after reload',alreadyFree:true,installed:1,shiftedCode:false,length:0x100},
 {name:'same context with cleared flag',alreadyFree:true,installed:0,shiftedCode:true,length:0x100},
]){
 const m=new Mips(),base=0x80440000,free=0x80450000,owner=initial.alreadyFree?0x8044a820:0x80300000;
 const current=initial.alreadyFree?free:owner+0x57e0;
 m.load(base,payload);m.w32(base+0x20,initial.installed);
 m.w32(0x801ce8bc,owner);m.w32(0x801ce8c0,current);
 m.w32(current+(initial.alreadyFree?-0x67ec:0x814),initial.length);
 for(const row of references)m.w32(row.pc,initial.shiftedCode?row.shifted:row.word);
 m.w32(0x801d9744,initial.shiftedCode?1:0);
 m.set('s3',0x20);m.set('s0',0x100);m.set('s1',0x200);
 m.set('sp',0x807ff000);m.set('a0',0x20);m.call(base+0x40);
 const relocated=m.r32(0x801ce8c0)===free;
 const shifted=references.filter(row=>m.r32(row.pc)===row.shifted).length;
 const coherent=shifted===(relocated?546:0);
 contexts.push({...initial,relocated,shiftedReferences:shifted,installedAfter:m.r32(base+0x20),coherent});
}
for(const row of contexts){
 assert(row.coherent,row.name);
 assert.equal(row.relocated,true,row.name);
 assert.equal(row.installedAfter,1,row.name);
}
if(process.argv[2])fs.writeFileSync(process.argv[2],JSON.stringify({results,contexts},null,2)+'\n');
console.log(JSON.stringify({results,contexts},null,2));
