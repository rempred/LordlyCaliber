'use strict';
// Compile the current C owners and exercise the game ABI with modeled PI DMA.
const fs=require('node:fs'),crypto=require('node:crypto'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const {animation,hash}=require('../tools/lib/battle-code.cjs');
const config=require('../game/art/animation-overrides.json'),L=config.layout;
const work=fs.mkdtempSync(require('node:os').tmpdir()+'/lordly-animation-');
let compiled;
try { compiled=animation(work); } finally { fs.rmSync(work,{recursive:true,force:true}); }
for(const site of config.sites)assert.equal(hash(compiled[site.name]),site.activeSha256,site.name);
assert.equal(hash(compiled.combined),config.sites[0].combinedSha256);
assert.equal(hash(compiled.module),config.moduleTemplateSha256);
assert.equal(hash(compiled.loader),config.bootstrapSha256);
const moduleBytes=compiled.module;
const rows=[
  [2,2,5,2,0,43,44,1], // body-specific row takes precedence over wildcard
  [2,2,5,0,0,41,42,0],
  [200,200,30,3,40,44,45,2], // new IDs, exact original and exact body flags
  [200,200,30,1,41,46,47,0],
];
// Fill the complete 128-record table and include a match at its final slot.
while(rows.length<127)rows.push([254,253,rows.length,0,0,50,51,0]);
rows.push([1,99,200,0,0,52,53,0]);
rows.forEach((r,i)=>moduleBytes.set(r,0x400+i*8));moduleBytes.writeUInt16BE(rows.length,12);
crypto.createHash('sha256').update(moduleBytes.subarray(0x400)).digest().copy(moduleBytes,0x20);
const cpu=new Mips(),actor=0x80280000,stack=0x80060000;
cpu.load(L.moduleRam,moduleBytes);cpu.w32(0x801CE8C0,0x12345678);
function expected(op,source,owner,action,original,mode,flags,present=true){
  if(!present||![6,7,11].includes(op)||mode>2)return original;
  for(const r of rows)if(r[0]===source&&r[1]===owner&&r[2]===action&&(!(r[3]&1)||r[4]===original)&&(!(r[3]&2)||r[7]===flags))return r[mode===2?6:5];
  return original;
}
function lookup(c,op,source,owner,action,original,mode,flags,present=true){
  c.set('sp',stack);c.set('a0',op);c.set('a1',present?actor:0);
  c.set('a2',action);c.set('a3',mode<<8|original);
  c.w32(actor+0x48,source);c.w32(actor+0x4C,owner);c.w32(actor+0x7C,op===11?0:action);
  c.w32(actor+0x40,((flags>>1)<<10)|((flags&1)<<8));
  c.load(stack,Buffer.alloc(48,0x59));
  c.call(L.moduleRam+0x40);
  assert.equal(c.get('sp'),stack);
  assert.deepEqual(Buffer.from(c.ram.slice(c.phys(stack),c.phys(stack)+48)),Buffer.alloc(48,0x59));
  assert.equal(c.get('v0')>>>8,mode);
  return c.get('v0')&255;
}
let cases=0;
for(const op of [6,7,11,1])for(const source of [2,200,1,254])for(const owner of [2,200,99])
for(const action of [5,30,200])for(const original of [0,40,41,255])for(const mode of [0,1,2,3])for(let flags=0;flags<4;flags++){
  const got=lookup(cpu,op,source,owner,action,original,mode,flags);
  assert.equal(got,expected(op,source,owner,action,original,mode,flags),
    `${op}/${source}/${owner}/${action}/${original}/${mode}/${flags}`);cases++;
}
for(const op of [6,7,11])assert.equal(lookup(cpu,op,2,2,5,40,2,1,false),40);
cpu.load(0x801be308,compiled.battle_art_get_action_pose_selector);
cpu.w32(0x801d0694,0x802c0000);cpu.w16(0x802c0000,8);
for(const mode of [0,1,2,255])for(const original of [0,40,255,0xdead]){
  cpu.w8(0x802c0008,5);cpu.w8(0x802c0009+mode,original);
  cpu.set('a0',0);cpu.set('a1',0);cpu.set('a2',5);cpu.set('a3',mode);
  cpu.call(0x801be308);assert.equal(cpu.get('v0'),(mode<<8)|(original&255));
}

// Exercise both builder variants with cold and already resident modules.
function bootstrap(high,preloaded){
  const c=new Mips(),stream=0x80300000;
  c.load(L.bootstrapRam,compiled.loader);c.w32(0x801ce8c0,stream);
  c.load(config.sites[0].ram,high?compiled.combined:compiled.insert);
  if(preloaded)c.load(L.moduleRam,moduleBytes);
  const io={},base=0xA4600000;let dma=0,cache=0;
  const oldRead=c.r32.bind(c),oldWrite=c.w32.bind(c);
  c.r32=a=>((a>>>0)>=base&&(a>>>0)<base+32)?0:oldRead(a);
  c.w32=(a,v)=>{
    a>>>=0;if(a<base||a>=base+32)return oldWrite(a,v);
    io[a-base]=v;
    if(a-base===12){assert.equal(io[0],L.moduleRam&0x1FFFFFFF);assert.equal(io[4],0x10000000+L.moduleZ64);assert.equal(v,L.moduleSize-1);c.load(L.moduleRam,moduleBytes);dma++;}
  };
  for(const address of [0x800900C0,0x80090010])c.trap(address,x=>{assert.equal(x.get('a0'),L.moduleRam);assert.equal(x.get('a1'),L.moduleSize);x.set('v0',0xFFFFFFFF);cache++;});
  c.trap(0x800a4b00,()=>{});
  c.trap(0x80440040,t=>t.set('v0',stream));
  c.trap(0x801c8f00,()=>{});
  const tu=require('../game/accepted/rom-owners.json').sources.find(x=>x.targetRanges.func_0021CBC4);
  c.trap(tu.bindings.battle_copy_bytes_backward,t=>assert.equal(t.get('a2'),0));
  c.trap(tu.bindings.battle_roster_find_actor_index,t=>{assert.equal(t.get('a0'),actor);t.set('v0',9);});
  c.w32(actor+0x48,2);c.w32(actor+0x4c,2);c.w32(actor+0x7c,5);c.w32(actor+0x40,256);
  function insert(op,args){
    c.set('sp',stack);c.set('a0',op);c.set('a1',0);c.set('a2',actor);c.set('a3',17);
    args.forEach((v,i)=>c.w32(stack+16+4*i,v));c.w32(stream+0x814,0);
    c.call(config.sites[0].ram);assert.equal(c.get('sp'),stack);
    return [...c.ram.slice(c.phys(stream)+16,c.phys(stream)+16+c.r32(stream+0x814))];
  }
  c.w8(0x801e5c76,7);c.w8(0x801e5c7b,8);
  assert.deepEqual(insert(6,[0x228,5]),[6,0,0,9,17,44,5]);
  assert.deepEqual(insert(11,[5,23,0x128]),[11,0,0,9,17,5,23,43]);
  const lists=0x80240000;
  [2,4,-1,8,9,-1,0x80,1].forEach((v,i)=>c.w32(lists+i*4,v));
  assert.deepEqual(insert(22,[lists,lists+12,lists+24]),[22,0,0,10,17,2,4,255,8,9,255,128,1,255]);
  assert.equal(dma,preloaded?0:1);assert.equal(cache,preloaded?0:2);
}
for(const high of [false,true])for(const preloaded of [false,true])bootstrap(high,preloaded);
console.log(cases+' C lookup cases, 16 selector returns, null actors, both builders and list payloads passed.');
// Optional current-project snapshot: compare the desktop selector with the
// cartridge selector followed by the compiled override lookup.
if(process.argv[2]) {
  const input=JSON.parse(fs.readFileSync(process.argv[2],'utf8'));
  const rom=fs.readFileSync(input.rom);
  if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
  else if(rom.readUInt32BE(0)===0x40123780)rom.swap32();
  const data=Buffer.from(input.resource,'hex');
  cpu.load(0x801BE308,rom.subarray(0x201798,0x201838));
  cpu.load(0x80187C14,Buffer.from(input.classes,'hex'));
  cpu.load(0x802C0000,data);
  cpu.w32(0x801D0694,0x802C0000+data.readUInt16BE(14));
  const nativeTable=Buffer.from(input.table,'hex');
  cpu.load(L.moduleRam+0x400,nativeTable);cpu.w16(L.moduleRam+12,input.count);
  for(const row of input.cases) {
    const [source,owner,action,mode,flags,want]=row;
    cpu.set('sp',stack);cpu.set('a0',source);cpu.set('a1',owner);cpu.set('a2',action);cpu.set('a3',mode);
    cpu.call(0x801BE308);
    const original=cpu.get('v0');
    assert.equal(lookup(cpu,6,source,owner,action,original,mode,flags),want,'desktop preview '+row.join('/'));
  }
  console.log(`${input.cases.length} project action previews match the original selector and compiled override patch.`);
}
