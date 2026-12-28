'use strict';
const fs=require('node:fs');
const {Mips}=require('./support/mips-interpreter.cjs');
const {decoded:readPack}=require('./support/resources.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
function rgba5551(word){
 const channel=shift=>Math.round(((word>>>shift)&31)*255/31);
 return [channel(11),channel(6),channel(1),(word&1)*255];
}
const romPath=process.argv[2];
const rom=fs.readFileSync(romPath);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const layoutPath=romPath+'.layout.json';
const layout=fs.existsSync(layoutPath)?parseLayout(layoutPath):null;
const waveADesc=rom.length>=0x27c4a00+160&&rom.subarray(0x27c4a00,0x27c4a08).toString('ascii')==='LC05ARMY'&&rom.readUInt32BE(0x27c4a08)===2;
const refs=[[0x2093dc,0x2093e4],[0x2093dc,0x2093ec],[0x20942c,0x209434],[0x20942c,0x209438],[0x2093f4,0x2093fc],[0x2093f4,0x209400]],atlases=[];
for(let atlas=0;atlas<6;++atlas){
 let key;
 if(waveADesc){
  const baseOff=rom.readUInt32BE(0x27c4a00+12);
  key=(baseOff+rom.readUInt32BE(0x27c4a00+32+atlas*4)-0x594280)>>>0;
 }else{
  const site=refs[atlas];key=(rom.readUInt32BE(site[0])&65535)*65536+(rom.readUInt32BE(site[1])&65535);
 }
 const decoded=readPack(rom,key),pixels=atlas<4?384:896,count=(decoded.length-1024-(atlas===1?512:0))/pixels,images=[];
 for(let model=0;model<count;++model)for(let palette=0;palette<2;++palette){
  const indices=decoded.subarray(1024+model*pixels,1024+(model+1)*pixels),words=Buffer.alloc(indices.length*2),rgba=Buffer.alloc(indices.length*4);
  for(let pixel=0;pixel<indices.length;++pixel){const word=decoded.readUInt16BE(palette*512+indices[pixel]*2);words.writeUInt16BE(word,pixel*2);rgba.set(rgba5551(word),pixel*4);}
  images.push({model,palette,indices:indices.toString('base64'),words:words.toString('base64'),rgba:rgba.toString('base64')});
 }
 const machine=new Mips();
 if(waveADesc&&layout){
  machine.ram=new Uint8Array(0x800000);
  loadScope(machine,rom,layout,'ovl_10',0x801c5000,0x208490,0x20e000);
  loadOverflow(machine,rom,layout);
  const panelVar=layout.sym(0x801cfa70,'ovl_10');
  const fn=layout.sym(0x801c6068,'ovl_10');
  let captured=0;
  machine.w32(panelVar,0x80350000);
  machine.trap(0x80070f30,c=>c.set('v0',0x80360000));
  machine.trap(0x801ad60c,c=>{captured=c.get('a0')>>>0;c.set('v0',0x80370000);});
  machine.trap(0x80093060,()=>{});
  machine.set('sp',0x803ffe00);
  machine.set('a0',atlas>>1);machine.set('a1',atlas%2?0:1);machine.set('a2',1);
  machine.call(fn,0x80000100,200);
  if(captured!==key)throw Error(`Wave A side selector returned 0x${captured.toString(16)}, expected 0x${key.toString(16)}`);
 }else{
  const delta=0x7ffbcb70;
  machine.load(0x20934c+delta,rom.subarray(0x20934c,0x2094f8));machine.set('s4',atlas%2?0:1);
  machine.call([0x2093d8,0x2093d8,0x209428,0x209428,0x2093f0,0x2093f0][atlas]+delta,0x801ad60c,30);
  if(machine.get('a0')!==key)throw Error('Original side selector did not select the atlas key');
 }
 atlases.push({key,count,decoded:decoded.toString('base64'),images});
}
fs.writeFileSync(process.argv[3],JSON.stringify({atlases}));
console.log('Checked six MIPS side branches and '+atlases.reduce((n,a)=>n+a.images.length,0)+' palette images');
