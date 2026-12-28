'use strict';
const resources=require('./support/resources.cjs');
const linkedLayout=require('./support/linked-layout.cjs');
// Execute the exported menu instructions. Renderer/eligibility services are
// doubles; this verifies lists, counts, paging, clip coordinates and ABI, not RDP playback.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const ctx=JSON.parse(fs.readFileSync(process.argv[3]));
const parsed=ctx.layout?linkedLayout.parseLayout(ctx.layout):null;
const key=rom.subarray(0x27c5440,0x27c5448).toString('ascii')==='LC05CATS'
  ?(rom.readUInt32BE(0x27c5440+12)-0x594280)
  :(((rom.readUInt32BE(0xaed4c)&65535)*65536)+(rom.readUInt32BE(0xaed54)&65535));
const pack=resources.decoded(rom,key);
// The promotion container records one optional alignment NOP separately.
const menuRom=Buffer.from(rom);menuRom.writeUInt32BE(rom.readUInt32BE(0x27d0000+65536-64+8)+4,0x27d0000);
const promotion=resources.decoded(menuRom,0x27d0000-0x594280);
const owner=0x80300000,resource=0x80280000,texture=0x80260000,palette=0x80350000,gfx=0x80380000;
const scopeId='slab:loader-dma-00087200',delta=0x801135a0;
const sym=(addr)=>parsed?parsed.sym(addr,scopeId):addr;
const symSize=(addr,fallback)=>{
  if(!ctx.layout||!ctx.layout.symbols) return fallback;
  const v=sym(addr)>>>0;
  for(const row of ctx.layout.symbols)
    if((row[7]>>>0)===v && row[9]>0) return row[9];
  return fallback;
};
const list=sym(0x801cf65c),counts=sym(0x801cf34c),drawTabs=sym(delta+0x9bc80);
const canChange=sym(0x801d2358),loadTex=sym(0x8019b38c);
const drawTabsSize=symSize(delta+0x9bc80,require('../game/promotion/owners.json').expandedOwners.find(o=>o.start===0x9bc80).size);
const REGS=['zero','at','v0','v1','a0','a1','a2','a3','t0','t1','t2','t3','t4','t5','t6','t7','s0','s1','s2','s3','s4','s5','s6','s7','t8','t9','k0','k1','gp','sp','fp','ra'];
function cpuForMenu() {
  const c=new FloatMips();c.ram=new Uint8Array(0x400000);c.set('sp',0x80060000);
  linkedLayout.loadScope(c,rom,parsed,scopeId,0x8019a7a0,0x87200,0xde1a0);
  linkedLayout.loadOverflow(c,rom,parsed);
  for(let off=0;off<drawTabsSize;off+=4) {
    const op=c.r32(drawTabs+off);
    if(op>>>26===3) c.trap(0x80000000+(op&0x3ffffff)*4, () => {});
  }
  c.load(owner,Buffer.alloc(ctx.ownerBytes+16,0x6a));
  c.w32(0x80196af8,owner);c.w32(owner+0x80,resource);c.w32(owner+4,texture);c.w32(owner+8,palette);
  c.load(texture,pack);c.load(resource,promotion);
  c.load(ctx.aliases,Buffer.alloc(ctx.classCount));c.load(ctx.classes,Buffer.alloc(ctx.classCount*72));
  c.load(ctx.discovery,Buffer.alloc(32));
  for(let id=1;id<=12;id++) c.w8(ctx.discovery+(id>>3),c.r8(ctx.discovery+(id>>3))|(1<<(id&7)));
  c.load(0x80193bf8,Buffer.alloc(99*56));
  for(let actor=0;actor<3;actor++) {c.w8(0x80193bf8+actor*56+17,actor<2?1:2);c.w8(0x80193bf8+actor*56+18,actor<2?1:2);}
  c.trap(0x80093380,x=>x.load(x.get('a0'),Buffer.alloc(x.get('a1'))));
  c.trap(canChange,x=>x.set('v0',1));
  return c;
}
const c=cpuForMenu();c.call(list,0x80000100,3000000);
assert.equal(c.get('v0'),12);
assert.deepEqual(Array.from({length:12},(_,i)=>c.r8(owner+ctx.tabs+i)),Array.from({length:12},(_,i)=>i+9));
assert.equal(c.r8(owner+ctx.tabs+12),0);
assert.equal(c.r32(owner+ctx.ownerBytes),0x6a6a6a6a,'owner allocation canary');
for(const [category,id,now] of [[9,1,2],[10,2,1],[20,12,0]]) {
  c.set('a0',category);c.call(counts,0x80000100,3000000);
  assert.equal(c.get('v0'),1);assert.equal(c.r16(owner+ctx.entries),id);
  assert.equal(c.r16(owner+ctx.entries+2),0);
  assert.equal(c.r16(owner+ctx.current),now);assert.equal(c.r16(owner+ctx.eligible),3);
  assert.equal(c.r32(owner+ctx.ownerBytes),0x6a6a6a6a);
}
// None of the original eight categories includes a class moved to its own family tab.
for(let category=1;category<=8;category++) {c.set('a0',category);c.call(counts,0x80000100,3000000);assert.equal(c.get('v0'),0);}
const browse=sym(delta+0xcc828);
const browseSize=symSize(delta+0xcc828,0xbc0);
const tabLoads=[];
for(let off=0;off<browseSize;off+=4) {
  const w=c.r32(browse+off);
  if((w>>>26)===36 && (w&0xffff)===ctx.tabs) tabLoads.push({addr:browse+off,rs:(w>>>21)&31,rt:(w>>>16)&31});
}
assert.ok(tabLoads.length>=3,'expected at least 3 tab selection lbu instructions in browse menu, found '+tabLoads.length);
for(const ld of tabLoads) {
  c.set(REGS[ld.rs],owner+11);c.set(REGS[ld.rt],0);
  c.call(ld.addr,ld.addr+4);assert.equal(c.get(REGS[ld.rt]),20);
}
for(const [selected,first,n,x] of [[0,0,8,24],[8,8,4,24],[11,8,4,24],[0,0,8,-5]]) {
  c.w8(owner+0x1dff,12);c.w8(owner+0x9d,selected);c.w32(0x800e9ba0,gfx);
  c.load(gfx,Buffer.alloc(8192));const window=0x80360000;
  c.w32(window+12,x);c.w32(window+16,40);c.w16(window+0xe0,255);
  c.w16(owner+0x1bdc,1);c.w16(owner+0x1be0,0);
  c.set('a1',window);c.set('a2',0);
  for(const reg of ['s0','s1','s2','s4','s6','s7']) c.set(reg,0x12345678);
  const calls=[],commands=[];
  c.trap(loadTex,r=>{
    commands.push(r.r32(0x800e9ba0));
    calls.push([r.get('a0'),r.get('a1'),r.get('a2'),r.get('a3')]);
    for(const reg of ['v0','v1','a0','a1','a2','a3','t0','t1','t2','t3','t4','t5','t6','t7','t8','t9']) r.set(reg,0xcccccccc);
  });
  c.call(drawTabs);
  assert.equal(calls.length,n);
  calls.forEach((args,i)=>{
    assert.deepEqual(args,[palette+0x5e0,texture+23496+528+(8+first+i)*224,16,14]);
    const at=commands[0]+i*40;
    assert.equal(commands[i],at);
    assert.equal(c.r32(at),0xfa000000);assert.equal(c.r32(at+4),selected===first+i?0xffffffff:0x606060ff);
  });
  if(x<0) {assert.equal(c.r32(commands[0]+12)>>>12,0);assert.equal(c.r32(commands[0]+20),32<<16);}
  for(const reg of ['s0','s1','s2','s4','s6','s7']) assert.equal(c.get(reg),0x12345678,'callee-saved '+reg);
}
c.load(ctx.discovery,Buffer.alloc(32));c.call(list,0x80000100,3000000);assert.equal(c.get('v0'),0);assert.equal(c.r8(owner+ctx.tabs),0);
console.log('Exported family tabs: discovery, separate linked-family lists, current/eligible counts, selection readers, four paged/clipped draws and bounds passed.');
