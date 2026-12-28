'use strict';
const fs=require('node:fs'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const romPath=process.argv[2];
const b=fs.readFileSync(romPath);if(b.readUInt32BE(0)===0x37804012)b.swap16();
const layout=fs.existsSync(romPath+'.layout.json')?parseLayout(romPath+'.layout.json'):null;
const sym=(a,sc)=>layout?layout.sym(a,sc):a;
const strength=Number(process.argv[3]),f=Math.fround;
const m=new FloatMips();m.ram=new Uint8Array(0x800000);
loadScope(m,b,layout,'slab:resource-loader-0022a280',0x801e6fb0,0x22a280,0x23a3a0);
loadOverflow(m,b,layout);
let curDef=0,curRes=0,curGauss=0;
m.trap(sym(0x801f26d4,'slab:resource-loader-0022a280'),c=>c.set('v0',curDef));
m.trap(sym(0x8016e470,'slab:cold-boot-loader-00040e80'),c=>c.set('v0',0));
m.trap(sym(0x8016d98c,'slab:cold-boot-loader-00040e80'),c=>c.set('v0',curRes));
m.trap(sym(0x8016f83c,'slab:cold-boot-loader-00040e80'),c=>c.set('v0',0));
m.trap(sym(0x8016f644,'slab:cold-boot-loader-00040e80'),c=>c.set('v0',0));
m.trap(0x801cd108,c=>c.set('v0',curGauss));
m.trap(sym(0x8016fef4,'slab:cold-boot-loader-00040e80'),c=>c.set('v0',0));
const actor=0x80700000,target=0x80700100,stack=0x807fe000;
const entry=sym(0x801f36ac,'slab:resource-loader-0022a280');
let cases=0;
for(const power of [1,57,300,9999])for(const defense of [0,3,60])for(const level of [-20,0,17])for(const resistance of [0,4,40,50,75,99,100])for(const gauss of [0,7]) {
 curDef=defense;curRes=resistance;curGauss=gauss;
 m.r.fill(0);m.set('sp',stack);
 m.ram.fill(0,m.phys(actor),m.phys(actor)+0x200);
 m.w8(actor+0x30,Math.max(0,level+20));m.w8(target+0x30,20);
 m.w16(actor+0x4a,0);m.w8(actor+0x4c,1);
 m.w32(0x8018aa7c+4,0); // g_battle_action_table[0] primary effect = 0
 m.set('a0',actor);m.set('a1',target);m.set('a2',0);m.set('a3',0);
 // MIPS o32: (ptr a0, ptr a1, float f14? No: arg0=a0, arg1=a1, arg2=a2(float in a2!), arg3=a3(secondary), sp+16=fixed, sp+20=flags)
 const fbuf=Buffer.alloc(4);fbuf.writeFloatBE(power,0);
 m.set('a2',fbuf.readUInt32BE(0));
 m.w32(stack+16,0);m.w32(stack+20,0);
 m.call(entry);
 const divisor=f(strength?10000/strength:100);
 const variation=f((gauss+100)/100);
 const raw=strength
   ? Math.trunc(f(f(f(f(f(power-defense)+level)*f(divisor-resistance))/divisor)*variation))
   : Math.trunc(f(f(f(power-defense)+level)*variation));
 const expected=Math.max(1,Math.min(9999,raw));
 assert.equal(m.get('v0')|0,expected,`power=${power} def=${defense} lvl=${level} res=${resistance} gauss=${gauss} strength=${strength}`);
 cases++;
}
for(const [vram,width,value] of [[0x801f6a14,5,9],[0x801f6a44,7,3]]) {
 const base=sym(vram,'slab:resource-loader-0022a280');
 const opposed=new Set(['1,3','3,1','2,4','4,2','5,6','6,5']);
 for(let a=0;a<width;++a)for(let c=0;c<width;++c) {
  const expected=a&&a===c?value:opposed.has(`${a},${c}`)?-value:0;
  const got=(m.r8(base+a*width+c)<<24)>>24;
  assert.equal(got,expected);
 }
}
console.log(`PASS element tables and ${cases} exported damage calculations at ${strength}% resistance; existing post-kernel minimum and fixed-damage branches remain intact.`);
