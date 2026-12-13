'use strict';
const fs=require('node:fs');
const {Mips}=require('./support/mips-interpreter.cjs');
const {decoded:readPack}=require('./support/resources.cjs');
function rgba5551(word){
 const channel=shift=>Math.round(((word>>>shift)&31)*255/31);
 return [channel(11),channel(6),channel(1),(word&1)*255];
}
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const refs=[[0x2093dc,0x2093e4],[0x2093dc,0x2093ec],[0x20942c,0x209434],[0x20942c,0x209438],[0x2093f4,0x2093fc],[0x2093f4,0x209400]],atlases=[];
for(let atlas=0;atlas<6;++atlas){
 const site=refs[atlas],key=(rom.readUInt32BE(site[0])&65535)*65536+(rom.readUInt32BE(site[1])&65535);
 const decoded=readPack(rom,key),pixels=atlas<4?384:896,count=(decoded.length-1024-(atlas===1?512:0))/pixels,images=[];
 for(let model=0;model<count;++model)for(let palette=0;palette<2;++palette){
  const indices=decoded.subarray(1024+model*pixels,1024+(model+1)*pixels),words=Buffer.alloc(indices.length*2),rgba=Buffer.alloc(indices.length*4);
  for(let pixel=0;pixel<indices.length;++pixel){const word=decoded.readUInt16BE(palette*512+indices[pixel]*2);words.writeUInt16BE(word,pixel*2);rgba.set(rgba5551(word),pixel*4);}
  images.push({model,palette,indices:indices.toString('base64'),words:words.toString('base64'),rgba:rgba.toString('base64')});
 }
 // Execute the actual original branch/delay-slot sequence up to its resource call.
 const machine=new Mips(),delta=0x7ffbcb70;
 machine.load(0x20934c+delta,rom.subarray(0x20934c,0x2094f8));machine.set('s4',atlas%2?0:1);
 machine.call([0x2093d8,0x2093d8,0x209428,0x209428,0x2093f0,0x2093f0][atlas]+delta,0x801ad60c,30);
 if(machine.get('a0')!==key)throw Error('Original side selector did not select the atlas key');
 atlases.push({key,count,decoded:decoded.toString('base64'),images});
}
fs.writeFileSync(process.argv[3],JSON.stringify({atlases}));
console.log('Checked six original-MIPS side branches and '+atlases.reduce((n,a)=>n+a.images.length,0)+' palette images');
