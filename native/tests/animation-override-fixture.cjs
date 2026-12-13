'use strict';
// Read the current pose directory for each class and all four body routes.
const fs=require('node:fs'),{stored,decoded}=require('./support/resources.cjs');
const candidates=require('../game/art/animation-overrides.json').classes.map(({id})=>({id}));
const rom=fs.readFileSync(process.argv[3]);
if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
else if(rom.readUInt32BE(0)===0x40123780)rom.swap32();
const raw=key=>stored(rom,key);
const handles=raw(0x315736),directory=raw(0x3b6cd0),base=handles.readUInt16BE(0),cache=new Map();
for(const row of candidates){
  row.currentSelectors=[];
  for(let selector=40;selector<50;selector++){
    let valid=true;
    for(let flags=0;flags<4;flags++){
      const handle=handles.readUInt16BE(base+row.id*8+flags*2),descriptor=directory.readUInt32BE(((handle&4095)-1)*4);
      if(!cache.has(descriptor))cache.set(descriptor,decoded(rom,raw(descriptor).readUInt32BE(4)));
      const poses=cache.get(descriptor),count=poses.readUInt32BE(0)/4;
      if(selector>=count){valid=false;break;}
      const start=poses.readUInt32BE(selector*4),end=selector+1<count?poses.readUInt32BE(selector*4+4):poses.length;
      if(start===end||!poses[start]){valid=false;break;}
    }
    if(valid)row.currentSelectors.push(selector);
  }
}
fs.writeFileSync(process.argv[2],JSON.stringify({candidates}));
