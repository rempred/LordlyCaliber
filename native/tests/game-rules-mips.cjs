'use strict';
// Execute exported clock and cycle instructions, with native service calls trapped.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
function rom(p){const b=fs.readFileSync(p);if(b.readUInt32BE(0)===0x37804012)b.swap16();return b;}
const editedPath=process.argv[2],originalPath=process.argv[3];
const edited=rom(editedPath),original=rom(originalPath);
const editedLayout=fs.existsSync(editedPath+'.layout.json')?parseLayout(editedPath+'.layout.json'):null;
let clocks=0,cycles=0,clockSaveLoads=0;
for(const [image,layout,day,night,period,rest] of [[original,null,60,60,180,180],[edited,editedLayout,90,30,90,360]]) {
 const sym=(a,sc)=>layout?layout.sym(a,sc):a;
 const m=new Mips();m.ram=new Uint8Array(0x800000);
 m.load(0x80070c00,image.subarray(0x1000,0x2f000));
 loadScope(m,image,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
 loadOverflow(m,image,layout);
 const clock=0x80196a2c,sp=0x807ff000;let dates=0;
 const phaseAt=layout?(layout.byName.get('lc_clock_phase')||0x8016c8fd):0x8016c8fd;
 const stepClock=sym(0x8016c81c,'slab:cold-boot-loader-00040e80');
 m.trap(sym(0x8016c5bc,'slab:cold-boot-loader-00040e80'),c=>{assert.equal(c.get('a0'),clock+4);dates++;});
 for(const hour of [0,5,6,17,18,23]) for(const minute of [0,59]) for(const speed of [0,1,4]) {
  const length=hour>=6&&hour<18?day:night;
  for(const second of (image===edited?[0,58,59,60,63]:[0,58,59]))for(const sub of [0,3]) {
   m.r.fill(0);m.set('sp',sp);m.set('s0',0xabcdef01);m.w16(clock,hour);m.w8(clock+2,minute);
   m.w8(clock+3,second);m.w8(clock+8,speed);m.w8(clock+9,sub);m.w8(clock+10,0xa5);dates=0;
   const phase=image===edited?length-15:0;
   if(image===edited)m.w8(phaseAt,phase);
   let h=hour,min=minute,sec=second,tick=sub+1,date=0;
   if(tick>=speed){
    tick=0;
    if(sec>=60)sec=0;
    const total=(h*60+min)*60+sec+Math.floor((phase+60)/length);
    sec=total%60;min=Math.floor(total/60)%60;h=Math.floor(total/3600)%24;date=Math.floor(total/86400);
   }
   m.call(stepClock);
   assert.equal(m.r16(clock),h);assert.equal(m.r8(clock+2),min);assert.equal(m.r8(clock+3),sec);
   assert.equal(m.r8(clock+9),tick);assert.equal(dates,date);assert.equal(m.r8(clock+10),0xa5);
   assert.equal(m.get('sp'),sp);assert.equal(m.get('s0'),0xabcdef01);clocks++;
  }
 }
 if(image===edited)for(const [hour,length] of [[12,day],[20,night]]){
  m.w16(clock,hour);m.w8(clock+2,0);m.w8(clock+3,0);m.w8(clock+8,1);m.w8(clock+9,0);m.w8(phaseAt,0);
  for(let elapsed=1;elapsed<=length;++elapsed){
   m.call(stepClock);
   const expected=Math.floor(elapsed*60/length);
   assert.equal(m.r8(clock+2),Math.floor(expected/60));
   assert.equal(m.r8(clock+3),expected%60); // exact whole seconds fit the native six-bit save field
   if(elapsed===length-1) {
    const data=0x80720000,descriptor=0x80187444;
    const saved=[m.r16(clock),m.r8(clock+2),m.r8(clock+3)];
    m.set('a0',data);m.set('a1',descriptor);m.call(0x80074494,0x80000100,10000000);
    m.w16(clock,0);m.w8(clock+2,0);m.w8(clock+3,0);
    m.set('a0',data);m.set('a1',descriptor);m.call(0x800742f4,0x80000100,10000000);
    assert.deepEqual([m.r16(clock),m.r8(clock+2),m.r8(clock+3)],saved);
    clockSaveLoads++;
   }
  }
 }
 const unit=0x80700000;
 loadScope(m,image,layout,'ovl_07',0x801ad5a0,0x101ce0,0x145210);
 loadOverflow(m,image,layout);
 const tickFatigue=sym(0x801df204,'ovl_07');
 const tickRest=sym(0x801defc0,'ovl_07');
 for(const hour of [5,6,17,18])for(const hasItem of [0,1])for(const phase of [0,1]) {
  const nightTime=hour<6||hour>=18;
  for(const before of [0,1,2,3,6,period-3,period-1,period,period+1]) {
   m.r.fill(0);m.set('sp',sp);m.set('a0',unit);m.w32(unit,0x40001);m.w8(unit+4,0);
   m.w32(unit+0x70,phase);m.w16(unit+0xb6,before);m.w8(0x801f0e0a,hour);m.w32(0x801f0de0,0);
   let gains=0;m.trap(sym(0x801dcd40,'ovl_07'),c=>{assert.equal(c.get('a1'),26);c.set('v0',hasItem);});
   m.trap(sym(0x801df34c,'ovl_07'),c=>{assert.equal(c.get('a0'),unit);gains++;c.set('v0',40);});
   let step=phase===1?3:2;if(hasItem)step>>=1;
   let counter=before+step,expected=0;if(counter>period){counter-=period;expected++;}
   if(nightTime&&++counter>period){counter-=period;expected++;}
   m.call(tickFatigue);assert.equal(m.r16(unit+0xb6),counter);assert.equal(gains,expected);
   assert.equal(m.get('sp'),sp);cycles++;
  }
 }
 // Enter stage_unit_tick_rest_recovery cleanly via func_00131984() -> 1.
 for(const hour of [5,6,17,18])for(const hasItem of [0,1])for(const before of [0,1,2,3,6,rest-1,rest]) {
  m.r.fill(0);m.set('sp',sp);m.set('a0',unit);
  m.w32(unit,0x8);m.w8(unit+4,0);m.w16(unit+0xb6,before);m.w32(unit+0x8c,-1);
  m.w8(0x801f0e0a,hour);m.w32(0x801f0de0,0);let healed=0;
  m.trap(sym(0x801dd244,'ovl_07'),c=>c.set('v0',1));
  m.trap(sym(0x801dcd40,'ovl_07'),c=>{assert.equal(c.get('a1'),27);c.set('v0',hasItem);});
  m.trap(sym(0x801df4a0,'ovl_07'),c=>{assert.equal(c.get('a0'),unit);healed++;c.set('v0',20);});
  let counter=before,expected=0,step=hasItem?6:3;
  if(counter<step){counter=rest;expected++;}else counter-=step;
  if(hour<6||hour>=18){if(counter<2){counter=rest;expected++;}else counter-=2;}
  m.call(tickRest);assert.equal(m.r16(unit+0xb6),counter);assert.equal(healed,expected);cycles++;
 }
}
const tm=new Mips();tm.ram=new Uint8Array(0x800000);
loadScope(tm,edited,editedLayout,'slab:resource-loader-0022a280',0x801e6fb0,0x22a280,0x23a3a0);
const tacBase=editedLayout?editedLayout.sym(0x801f6a00,'slab:resource-loader-0022a280'):0x801f6a00;
assert.deepEqual([0,1,2,3].map(i=>(tm.r8(tacBase+i)<<24)>>24),[-5,2,5,-2]);
console.log(`PASS ${clocks} clock boundary cases, ${clockSaveLoads} native clock save-codec round trips and ${cycles} movement/rest cycle cases; tactic signed values verified. Whole-console timing and calendar helper internals are outside this check.`);
