'use strict';
// Executes the original and exported routines in private RAM. External event,
// pose, RNG and attribute services are deterministic traps, not a full console.
const fs = require('fs'), assert = require('assert/strict');
const { Mips } = require('./support/mips-interpreter.cjs');
const { FloatMips } = require('./float-mips.cjs');
const { parseLayout, loadScope, loadOverflow } = require('./support/linked-layout.cjs');
const origPath = process.argv[2], patchedPath = process.argv[3];
const original = fs.readFileSync(origPath), patched = fs.readFileSync(patchedPath);
for (const image of [original, patched]) {
  if (image.readUInt32BE(0) === 0x37804012) image.swap16();
  assert.equal(image.readUInt32BE(0), 0x80371240);
}
const patchedLayout = fs.existsSync(patchedPath + '.layout.json') ? parseLayout(patchedPath + '.layout.json') : null;
const record = 0x80700000, context = 0x80710000, stack = 0x807fe000;
function machine(image, layout, actualAttributes=false) {
  const sym = (a, sc) => layout ? layout.sym(a, sc) : a;
  const m = actualAttributes ? new FloatMips() : new Mips();
  m.ram = new Uint8Array(0x800000);
  m.sym = sym;
  loadScope(m, image, layout, 'slab:resource-loader-0022a280', 0x801e6fb0, 0x22a280, 0x23a3a0);
  loadOverflow(m, image, layout);
  m.load(0x801c8e30, original.subarray(0x20c2c0, 0x20c364)); // actual status predicates
  m.trap(0x801c8fe8, c => c.set('v0', record + c.get('a0') * 0x100));
  for (const [address, count] of [[0x801d9f30,3], [0x801d9f60,4], [0x801d9f8c,5], [0x801d9fbc,6], [0x801d9ff0,7]])
    m.trap(sym(address, 'slab:resource-loader-00213b10'), c => {
      const args = ['a0','a1','a2','a3'].slice(0, Math.min(count,4)).map(r => c.get(r));
      for (let i=4; i<count; i++) args.push(c.r32(c.get('sp')+i*4));
      c.events.push(args);
    });
  m.trap(sym(0x801df2ac, 'slab:resource-loader-00213b10'), c => { c.poses.push(c.get('a1')); c.set('v0', 3 + c.get('a1') % 11); });
  m.trap(0x8009c7cc, c => { c.set('v0', [0x123, 0x456, 0x789][c.random++ % 3]); });
  m.trap(sym(0x801df224, 'slab:resource-loader-00213b10'), c => c.set('v0', c.scan));
  m.trap(sym(0x801f67d4, 'slab:resource-loader-0022a280'), c => c.set('v0', c.scan === 1 ? 1 : 0));
  const addrPoison = sym(0x801da4fc, 'slab:resource-loader-00213b10');
  const addrPowUp = sym(0x801da4b4, 'slab:resource-loader-00213b10');
  const addrPowDn = sym(0x801da4d8, 'slab:resource-loader-00213b10');
  m.trap(addrPoison, c => {
    assert.equal(c.r32(c.get('a0')+0x40) & 0x10, 0x10, 'Poison flag precedes attribute rebuild');
    c.rebuilt++;
  });
  for(const [address, step] of [[addrPowUp,1],[addrPowDn,-1]])
    m.trap(address,c=>{c.power+=step;c.rebuilt++;});
  if(actualAttributes) {
    loadScope(m, image, layout, 'slab:resource-loader-00213b10', 0x801d0840, 0x213b10, 0x22a280);
    loadOverflow(m, image, layout);
    m.load(0x801c8b68,original.subarray(0x20bff8,0x20c050)); // side predicates
    for(const address of [addrPowUp,addrPowDn,addrPoison])m.traps.delete(address);
    const execute=m.exec.bind(m);
    m.exec=(pc,next)=>{
      if([addrPowUp,addrPowDn,addrPoison].includes(pc)) {
        m.rebuilt++;m.power+=pc===addrPowUp?1:pc===addrPowDn?-1:0;
      }
      return execute(pc,next);
    };
    m.load(0x801dd65c,original.subarray(0x22092c,0x220960));
    m.trap(0x801e34d8,c=>c.displayed.push(c.get('a1')));
    m.trap(0x801ddf10,c=>c.set('ra',0x80000100));
  }
  m.trap(0x801c8c74, c => c.set('v0', c.soldiers));
  m.trap(0x801c9fb4, c => c.set('v0', Math.ceil(c.get('a0') / c.get('a1'))));
  m.trap(sym(0x801e6fb0, 'slab:resource-loader-0022a280'), c => { c.killed++; c.w16(record+0x20,0); });
  m.trap(sym(0x801e7144, 'slab:resource-loader-0022a280'), () => { throw Error('Unexpected damage adjust path'); });
  m.trap(0x801c8fb8, c => c.set('v0', c.weapon));
  m.trap(sym(0x8016f580, 'slab:cold-boot-loader-00040e80'), c => c.set('v0', c.weaponFlags));
  m.trap(sym(0x8016f598, 'slab:cold-boot-loader-00040e80'), c => c.set('v0', c.equipmentImmunity[c.get('a0')] || 0));
  m.trap(0x801cd19c, c => c.set('v0', (c.classImmunity & c.get('a2')) ? 1 : 0));
  return m;
}
function setup(m, status=0, luck=0, scan=0, end=0) {
  m.r.fill(0); m.set('sp', stack);
  m.ram.fill(0, m.phys(record), m.phys(record)+0x2000);
  m.w32(0x801ce8bc, context); m.w16(context+0x606a, 0);
  for (let i=0; i<20; i++) {
    const p=record+i*0x100;
    m.w32(p,0x80720000); m.w32(p+0x40, i ? (i%3 ? 0:1) : status);
    m.w32(p+0x6c, 100+i); m.w32(p+0x70, 200+i);
  }
  m.w8(record+0x30, luck); m.w32(record+0x94,end); m.w16(record+0x20,30); m.w16(record+0x22,10);
  for(let i=0;i<6;i++) {m.w16(0x80193bc0+0x1c+i*2,200);m.w16(record+0x24+i*2,200);}
  m.w8(0x80193bc0+0x28,50);
  m.events=[]; m.poses=[]; m.random=0; m.rebuilt=0; m.killed=0; m.scan=scan; m.soldiers=0; m.power=0;m.displayed=[];
  m.weapon=1; m.weaponFlags=0; m.classImmunity=0; m.equipmentImmunity={};
}
function hit(m, flags, mode=1) {
  m.set('a0',record); m.set('a1',17); m.set('a2',mode); m.set('a3',0x17f);
  m.w32(stack+16,flags); m.call(m.sym(0x801e7694, 'slab:resource-loader-0022a280'));
  return {actors: Buffer.from(m.ram.subarray(m.phys(record),m.phys(record)+0x1400)),
    mask:m.r16(context+0x606a), events:m.events,poses:m.poses,random:m.random,rebuilt:m.rebuilt};
}
const retail=machine(original,null), built=machine(patched,patchedLayout);
let cases=0;
for(let flags=0;flags<256;flags++) {
  if(flags&0xe0)continue;
  for(let status=0;status<32;status++) for(const mode of [0,1]) for(const luck of [0,100]) {
    const scan=cases%3, end=cases%2 ? 1000 : 0;
    setup(retail,status|0x60,luck,scan,end); setup(built,status|0x60,luck,scan,end);
    assert.deepEqual(hit(built,flags,mode),hit(retail,flags,mode),`retail behavior flags=${flags} status=${status} mode=${mode} luck=${luck}`);
    cases++;
  }
}
let powerCases=0;
for(const [flag,step,event] of [[0x40,1,0x29],[0x80,-1,0x2a]])
  for(let status=0;status<32;status++)for(const mode of [0,1])for(const luck of [0,100]) {
    setup(retail,status,luck);setup(built,status,luck);
    const before=hit(retail,0,mode);hit(built,flag,mode);
    const allowed=!(status&1);
    assert.equal(built.power,allowed?step:0);
    assert.equal(built.rebuilt,allowed?1:0);
    assert.deepEqual(Buffer.from(built.ram.subarray(built.phys(record),built.phys(record)+0x1400)),before.actors);
    assert.deepEqual(built.poses,before.poses);
    const extra=built.events.filter(e=>e[0]===event);
    assert.equal(extra.length,allowed?1:0);
    if(allowed)assert.deepEqual(extra[0].slice(2),[record,0xff]);
    powerCases++;
  }
let poisonCases=0;
for(let status=0;status<32;status++) for(const mode of [0,1]) for(const luck of [0,100]) {
  setup(retail,status|0x60,luck); setup(built,status|0x60,luck);
  const before=hit(retail,0,mode); hit(built,0x20,mode);
  const expected=!(before.actors.readUInt32BE(0x40)&0x1f);
  assert.equal(built.rebuilt, expected?1:0);
  assert.equal(built.r32(record+0x40),before.actors.readUInt32BE(0x40)|(expected?0x10:0));
  assert.deepEqual(built.poses,before.poses);
  assert.deepEqual(built.events.slice(0,before.events.length),before.events);
  assert.equal(built.events.length,before.events.length+(expected?1:0));
  if(expected)assert.deepEqual(built.events.at(-1),[0x27,built.r32(record+0x94),record,0xff]);
  poisonCases++;
}
for(const [flag,immune] of [[2,4],[4,8],[8,2],[0x20,0x10],[0x40,0],[0x80,0]]) {
  for(const slot of [-2,-1,0,1,2,3]) {
    setup(built);built.weaponFlags=flag;
    if(slot===-1)built.classImmunity=immune;
    if(slot>=0){built.w16(record+0x36+slot*2,7);built.equipmentImmunity[7]=flag;}
    built.set('a0',record+0x100);built.set('a1',record);built.call(built.sym(0x801f45c0, 'slab:resource-loader-0022a280'));
    const allowed=slot===-2 || (slot===-1 && !immune);
    assert.equal(built.get('v0'),allowed?flag:0);
    hit(built,built.get('v0'));
    assert.equal(built.r32(record+0x40)&0x1e,allowed?immune:0);
    if(flag&0xc0)assert.equal(built.power,allowed?(flag===0x40?1:-1):0);
  }
}
for(const flag of [0x20,0x40,0x80])for(const soldiers of [0,1])for(const damage of [0,5,15,30,40]) {
  setup(built);built.soldiers=soldiers;
  built.set('a0',record);built.set('a1',0);built.set('a2',10);built.set('a3',damage);
  for(const [index,value] of [[4,0],[5,flag],[6,1],[7,0]])built.w32(stack+index*4,value);
  built.call(built.sym(0x801e7b2c, 'slab:resource-loader-0022a280'));
  assert.equal(built.rebuilt,damage<30?1:0,`damage=${damage} soldiers=${soldiers}`);
  assert.equal(built.killed,damage>=30?1:0);
}
const actual=machine(patched,patchedLayout,true), playback=machine(patched,patchedLayout,true);
let arithmeticCases=0;
for(const [flag,event,step] of [[0x40,0x29,1],[0x80,0x2a,-1]])for(const status of [0,0x10]) {
  setup(actual,status);setup(playback,status);
  const permanent=Buffer.from(actual.ram.subarray(actual.phys(0x80193bc0),actual.phys(0x80193bc0)+56));
  for(let count=1;count<=3;count++) {
    hit(actual,flag);
    const expected=200+step*20*count-(status?20:0);
    for(let i=0;i<6;i++)assert.equal(actual.r16(record+0x24+i*2),expected);
    assert.equal(actual.r8(record+0x30),50+step*5*count-(status?5:0));
    assert.equal(actual.r16(record+0x20),30);assert.equal(actual.r16(record+0x22),10);
    assert.deepEqual(Buffer.from(actual.ram.subarray(actual.phys(0x80193bc0),actual.phys(0x80193bc0)+56)),permanent);
    playback.set('s4',record);playback.call(event===0x29?0x801dd65c:0x801dd670);
    assert.equal(playback.displayed.at(-1),event===0x29?9:10);
    assert.deepEqual(Buffer.from(actual.ram.subarray(actual.phys(record)+0x24,actual.phys(record)+0x49)),
      Buffer.from(playback.ram.subarray(playback.phys(record)+0x24,playback.phys(record)+0x49)));
    arithmeticCases++;
  }
}
console.log(`${cases} retail comparisons, ${poisonCases} Poison and ${powerCases} Power eligibility cases, 36 immunity cases, 30 damage cases and ${arithmeticCases} real attribute/playback cases passed.`);
