'use strict';
// Execute each compiled gate with controlled state-flag/RNG services.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const fixture=JSON.parse(fs.readFileSync(process.argv[2]));
const rom=fs.readFileSync(fixture.rom);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const ram=offset=>(offset+0x800ab8c0)>>>0;
let count=0;
let rngChecks=0;
for(const seed of [0,1,2,3,42,65535,123456789,0x3fffffff,0xffffffff]){
  const m=new Mips();m.ram=new Uint8Array(0x400000);m.load(0x80092a60,rom.subarray(0x22e60,0x22e8c));
  let expected=BigInt(seed);m.w32(0x800aa740,seed);
  for(let step=0;step<64;step++){
    expected=(4n*expected*expected+5n*expected+1n)%(1n<<30n);
    m.call(0x80092a60);assert.equal(m.get('v0'),Number(expected));
    assert.equal(m.r32(0x800aa740),Number(expected));assert(m.get('v0')<0x40000000);rngChecks++;
  }
}
for(const variant of fixture.variants)for(const flag of [0,1]){
  const d=variant.rate.divisor,pass=variant.rate[flag?'normalPassCount':'alternatePassCount'];
  const inputs=[0,1,Math.max(0,pass-1),pass,d-1,d,(d+1)>>>0,0x7fffffff,0xffffffff];
  for(const value of inputs){
    const random=value>>>0,m=new Mips();m.ram=new Uint8Array(0x400000);
    m.load(ram(0x13c060),Buffer.from(variant.code,'hex'));
    let flags=0,randoms=0;
    m.set('sp',0x803ffe00);
    m.w8(0x801e7e18,4);
    m.trap(0x801dc054,c=>c.set('v0',0));
    m.trap(0x80186210,c=>{assert.equal(c.get('a0'),17);c.set('v0',flag);flags++;});
    m.trap(0x80092a60,c=>{
      for(const r of ['v1','a0','a1','a2','a3','t0','t1','t2','t3','t4','t5','t6','t7','t8','t9'])c.set(r,0xcccccccc);
      c.set('v0',random);randoms++;
    });
    m.call(ram(0x13c060));
    const outcome=randoms>1;
    assert.equal(outcome,random%d<pass,`${variant.name}, flag${flag}, RNG${random}`);
    assert.equal(flags,1);assert.equal(randoms,outcome?31:1);count++;
  }
}
// Verify 1-based D_801ED760.kind lookup: kind=0 skips, kind=1 -> pair 0..1 (Highway), kind=10 -> pair 18..19 (Snowy Highlands), kind=11 -> pair 20..21 (Added pool).
{
  const v0=fixture.variants[0];
  let kindChecks=0;
  for(const [kind,side,expectVal,expectPair] of [[0,0,0,-1],[1,0,61,0],[1,1,62,1],[10,0,71,18],[10,1,72,19],[11,0,0,20]]) {
    const m=new Mips();m.ram=new Uint8Array(0x400000);
    m.load(ram(0x13c060),Buffer.from(v0.code,'hex'));
    const unit=0x80260000;
    m.set('sp',0x803ffe00);
    m.w8(0x8018f481,1);m.w8(0x801e7e18+12,4); // scenario 1 -> row 4 -> pool 1
    m.w32(0x801f0cb0,unit);m.w32(unit,0x40011);m.w32(0x800e7a90,0x80270000);
    m.w8(0x801ed740,100);m.w8(0x801ed760,kind);
    m.w8(0x801ed77e+1*20+2+0,61);m.w8(0x801ed77e+1*20+2+1,62);
    m.w8(0x801ed77e+1*20+20+0,71);m.w8(0x801ed77e+1*20+20+1,72);
    m.trap(0x801dc054,c=>c.set('v0',0));
    m.trap(0x80186210,c=>c.set('v0',1));
    m.trap(0x801d935c,c=>c.set('v0',0));
    m.trap(0x801dcd90,c=>c.set('v0',0));
    m.trap(0x801d92d0,c=>c.set('v0',1));
    let camera=0;m.trap(0x801b8d44,()=>camera++);
    let draw=0;
    m.trap(0x80092a60,c=>{
      // draw 0: global rate pass (0); draw 1: candidate index (0); draw 2: terrain weight pass (0); draw 3: side bit (side)
      c.set('v0',draw===3?side:0);
      draw++;
    });
    m.call(ram(0x13c060));
    assert.equal(camera,expectVal?1:0,`kind=${kind} side=${side} camera`);
    if(expectVal) assert.equal(m.r32(0x801f0e04),expectVal+0x100,`kind=${kind} side=${side} class`);
    kindChecks++;
  }
  count+=kindChecks;
}
console.log(`PASS global encounter gate: ${fixture.variants.length} compiled variants, ${count} flag/RNG/kind boundary cases, ${rngChecks} original RNG steps in 4 MiB RAM. RNG distribution over a full period and full dispatch remain outside this check.`);
