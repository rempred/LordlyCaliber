'use strict';
const resources=require('./support/resources.cjs');
const fs=require('node:fs'),assert=require('node:assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const m=new Mips();m.ram=new Uint8Array(0x400000);m.load(0x80178e60,rom.subarray(0x4ed60,0x4ef10));
const output=0x80300010,sp=0x803ffe00;let heap,program;
const read=(p,n)=>Buffer.from(m.ram.subarray(m.phys(p),m.phys(p)+n));
const bytes=words=>{const b=Buffer.alloc(words.length*4);words.forEach((v,i)=>b.writeUInt32BE(v>>>0,i*4));return b;};
m.trap(0x8009daf4,c=>c.set('v0',c.get('a0')===0x19a8804?4:program.length));
m.trap(0x80071c04,c=>{c.set('v0',heap);heap+=(c.get('a0')+15)&~15;assert(heap<0x803f0000);});
m.trap(0x8009dbb8,c=>m.load(c.get('a0'),c.get('a1')===0x19a8804?bytes([0x123456]):program));
m.trap(0x800712c4,c=>c.set('v0',0));
m.trap(0x8007a7e0,c=>c.set('v0',program.length));
m.trap(0x8007a110,c=>m.load(c.get('a0'),read(c.get('a1'),program.length)));
const cases=[];
function run(words,key=0){
 program=bytes(words);heap=0x80310000;
 const initial=Buffer.from('0000ffffffff0000','hex');m.load(output-16,Buffer.alloc(40,0xa7));m.load(output,initial);
 m.set('sp',sp);m.set('a0',0);m.set('a1',output);m.call(0x80178e60);assert.equal(m.get('sp'),sp);
 assert(read(output-16,16).equals(Buffer.alloc(16,0xa7)));assert(read(output+8,16).equals(Buffer.alloc(16,0xa7)));
 cases.push({key,words,record:read(output,8).toString('hex')});
}
for(const words of [
 [0x80000001,0xff000004],
 [0x80000007,1,0x80000001,0xff000004],
 [0x80000007,0x10002,0x80000006,0x1ffff,0x80000001,0xff000005],
 [0x80000007,0xffff,0x80000007,5,0x80000001,0xff000004],
 [0x80000008,0,0x80000007,2,0x80000001,0xff000004],
 [0x80000006,0,0x80000008,0,0x80000007,2,0x80000001,0xff000004],
 [0x14,0,0x80000007,2,0,0,0,0x80000001,0xff000004],
 [0x80000001,0x80000007,3,0xff000004],
 [0x80000006,5,0],
 [0xff0012fe]
])run(words);
// Qualified oversized-image streams and the corresponding US Rev 0 row assignments.
const launchKeys=[
 0x19ab48a,0x19af9dc,0x19afe2e,0x19b0392,0x19b0710,0x19b1308,0x19b1b96,0x19b903c,0x19b9ec6,
 0x19ba742,0x19bf67e,0x19c0542,0x19c0ae2,0x19c45ac,0x19c4886,0x19c4e2a,0x19c4f36,0x19c51fa,
 0x19c5772,0x19c5852,0x19c5b16,0x19c60b0,0x19c61a0,0x19c63de,0x19c697e,0x19c7842,0x19c8060,
 0x19c8876,0x19cbae0,0x19ccf78,0x19cd754,0x19ce032,0x19ce0f4,0x19ce4ac,0x19cf358,0x19d073a,
 0x19d1e34,0x19d8740,0x19db766,0x19e1852,0x19e7fd4,0x19e8598,0x19eba3a,0x19ec8fe,0x19f6678,
 0x19f6b16,0x19f7068,0x19f7690,0x19f7cf8,0x19f823a,0x19f8706,0x19f8bde,0x19f9186,0x19f963e,
 0x19f9b02,0x19f9fd4,0x19fa476,0x19fa918,0x19fadba,0x19fb2ea,0x19fb7b8,0x19fbc8c,0x19fc184,
 0x19fc672,0x19fcb6c,0x19fd06e,0x19fd546,0x19fda52,0x19fdf14,0x19fe420,0x19fe8f2,0x19fee52,
 0x19ff312,0x1a297bc,0x1a29c68,0x1a2a04a,0x1a2a4ca,0x1a2a8f6,0x1a2ad4c,0x1a2b21e,0x1a2b68e,
 0x1a2baca,0x1a2bf02,0x1a2c2e0,0x1a2c704,0x1a2cb3e,0x1a2cf18,0x1a2d348,0x1a2d77c,0x1a2dbba,
 0x1a2dfc8,0x1a2e3e4,0x1a2e87c,0x1a2ed44,0x1a2f128,0x1a2f578,0x1a2f94c,0x1a2fd38,0x1a30120,
 0x1a304f6,0x1a3090e,0x1a30d24,0x1a31134,0x1a31546,0x1a3196c,0x1a31d5e,0x1a32190,0x1a32596,
 0x1a329e4,0x1a32dec,0x1a331c4,0x1a3360a,0x1a33a72,0x1a33e74,0x1a34334,0x1a346f8,0x1a34b3c
];
for(const key of launchKeys){
 const decoded=resources.decoded(rom,key);
 const words=Array.from({length:decoded.length/4},(_,i)=>decoded.readUInt32BE(i*4));run(words,key);
}
const rows=[
 154,124,122,121,128,120,123,127,126,125,null,121,128,138,
 136,137,137,139,140,142,153,153,null,126,129,131,133,145,
 134,134,135,132,132,130,135,null,129,151,151,157,149,147,
 150,144,143,148,148,155,155,146,141,156,142,142,null,149,
 147,150,144,152,155,155,null,null,null,null,null,null,152
].map((id,row)=>({row,image:id===null?null:'archive:'+id}));
let backgroundSelections=0;
if(process.argv[4])for(const row of JSON.parse(fs.readFileSync(process.argv[4],'utf8'))){
 run(row.words);assert.equal(read(output,8).readInt16BE(2),row.selector);++backgroundSelections;
}
fs.writeFileSync(process.argv[3],JSON.stringify({cases,rows,backgroundSelections}));
console.log(`${cases.length} original launch scans including all117 image-launch streams;69 retained independently researched launch-row expectations. Resource transfer/decompression/allocation controlled.`);
