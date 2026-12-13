'use strict';
const {member, adaptation} = require('./lib/accepted-member.cjs');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const compile=require('./lib/compile-owned-c.cjs'),{digest}=require('./decomp-evidence.cjs');
const native=path.resolve(__dirname,'..'),base=JSON.parse(fs.readFileSync(path.join(native,'game/accepted/rom-owners.json')));
const catalog=JSON.parse(fs.readFileSync(path.join(native,'game/shops/owners.json'))),owners=[];
const relocations=['classes','items'].map(n=>JSON.parse(fs.readFileSync(path.join(native,'game',n,'relocations.json'))));
const guard=0x80219700;
const work=fs.mkdtempSync(path.join(require('node:os').tmpdir(),'lc-wave32b-shops-'));
const shared=base.sources.flatMap(g=>g.headers);
for(const name of ['func_001977E0','func_001989C4','func_001994B4','func_0019A294']){
 const m=member(base,parseInt(name.slice(5),16));
 const prior=require('../game/shops/consumers.json').owners.find(o=>o.start===m.text[0].start);
 const g=adaptation(native,m,prior);
 const source='shops/'+name+'.c',s=fs.readFileSync(path.join(native,'game',source),'utf8');
 for (const header of ['game/character_record.h','game/equipment_data.h','game/class_entry.h']) {
  const key='include/'+header;
  if (s.includes(header) && !g.headers.some(h=>h.path===key)) g.headers.push(shared.find(h=>h.path===key));
 }
 const bindings={lc_shop_can_buy:guard};
 if (s.includes('g_equipment_table')) bindings.g_equipment_table=0x8018c40c;
 if (s.includes('g_consumable_table')) bindings.g_consumable_table=0x8018e6cc;
 if (s.includes('lc_shop_category_names')) bindings.lc_shop_category_names=0x80187bd4;
 const built=compile(native,g,s,work,bindings);
 const original=g.parts.find(p=>p.code),size=catalog.owners.find(o=>o.start===original.start).size;
 let bytes=built.linked['.text'].bytes;
 if(bytes.length>size)assert.ok(bytes.subarray(size).every(b=>b===0),'C exceeds owner');
 bytes=Buffer.concat([bytes.subarray(0,size),Buffer.alloc(Math.max(0,size-bytes.length))]);
 const targets=relocations.flatMap(j=>(j.owners.find(o=>o.start===original.start)?.references||[]).map(r=>({...r,address:(j.originalBases[r.group]+r.addend)>>>0})));
 const refs=built.refs.flatMap(r=>{const t=targets.find(t=>t.address===((built.symbols[r.symbol]+r.addend)>>>0));return t?[{high:r.high,low:r.low,group:t.group,addend:t.addend}]:[];});
 for(const t of targets)assert.ok(refs.some(r=>r.group===t.group&&r.addend===t.addend),'Lost class/item reference');
 const tables=g.parts.filter(p=>!p.code).map(p=>{const b=built.linked[p.section].bytes.subarray(p.offset,p.offset+p.size);assert.equal(b.length,p.size);return {start:p.start,address:p.address,offset:p.offset,size:p.size,sha256:digest(b).toLowerCase(),retailSha256:p.sha256.toLowerCase()};});
 owners.push({start:original.start,size,address:original.address,source,sourceSha256:digest(Buffer.from(s)).toLowerCase(),sha256:digest(bytes).toLowerCase(),cSourceSha256:digest(bytes).toLowerCase(),padToOwner:true,
  headers:g.headers.map(h=>({name:h.path.replace(/^include\//,''),source:h.file.replace(/^game\//,''),sha256:h.sha256.toLowerCase()})),symbols:built.symbols,tables,cReferences:refs});
}
fs.writeFileSync(path.join(native,'game/shops/consumers.json'),JSON.stringify({generator:'native/tools/generate-shop-consumers.cjs',owners},null,2)+'\n');
console.log('Qualified four complete C shop consumers, switch tables and class/item references.');
