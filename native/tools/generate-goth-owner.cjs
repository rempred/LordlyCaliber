'use strict';
const {member, adaptation, retailOwner} = require('./lib/accepted-member.cjs');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const compile=require('./lib/compile-owned-c.cjs'),{digest}=require('./decomp-evidence.cjs');
const native=path.resolve(__dirname,'..'),manifest=require('../game/accepted/rom-owners.json');
const m=member(manifest,0x1390f0);
const g=adaptation(native,m,{headers:m.g.headers, symbols:m.g.bindings});
const part=m.text[0],headerOffset=part.start+part.size-16,settings=part.address+part.size-8;
const s=fs.readFileSync(path.join(native,'game/tools/goth-settlement.c'),'utf8');
const work=fs.mkdtempSync(path.join(require('node:os').tmpdir(),'lc-wave32a-settlement-'));
const targets=require('../game/scenarios/capacity-references.json').owners.find(o=>o.start===part.start).references.flatMap(r=>r.uses);
function qualify(name,text,extra,size,source){
 const b=compile(native,{...g,name:g.name+'_'+name},text,work,extra);
 let code=b.linked['.text'].bytes;
 if(code.length>size)assert(code.subarray(size).every(x=>x===0),'Settlement C exceeds its allocation: '+code.length);
 code=Buffer.concat([code.subarray(0,size),Buffer.alloc(Math.max(0,size-code.length))]);
 const tables=g.parts.filter(p=>!p.code).map(p=>{const bytes=b.linked[p.section].bytes.subarray(p.offset,p.offset+p.size);assert.equal(bytes.length,p.size);return {start:p.start,address:p.address,offset:p.offset,size:p.size,sha256:digest(bytes).toLowerCase()};});
 const capacityReferences=b.refs.flatMap(r=>{const t=targets.find(t=>t.address===((b.symbols[r.symbol]+r.addend)>>>0));return t?[{high:r.high,low:r.low,group:t.group,addend:t.addend,highWord:code.readUInt32BE(r.high),lowWord:code.readUInt32BE(r.low)}]:[];});
 if(name!=='retail')for(const t of targets)assert(capacityReferences.some(r=>r.group===t.group&&r.addend===t.addend),'Lost settlement capacity reference');
 const owner={start:part.start,size,address:part.address,source,sourceSha256:digest(Buffer.from(text)).toLowerCase(),sha256:digest(code).toLowerCase(),padToOwner:true,
  headers:g.headers.map(h=>({name:h.path.replace(/^include\//,''),source:h.file.replace(/^game\//,''),sha256:h.sha256.toLowerCase()})),symbols:b.symbols,tables,capacityReferences};
 return {owner,b};
}
const extra={
 ...Object.fromEntries(Object.entries(m.g.targetRanges).filter(([key])=>key!==m.symbol)
    .map(([key,rows])=>[key,rows[0].address])),
 lc_goth_settings:settings, lc_goth_drops:0x801936b8, lc_settlement_award:0x801dc720,
 lc_reserve_buffer:0x804c0000, lc_reserve_entry:0x804c0010,
 g_outcome:0x801f0de0, g_bounds:0x801f0d98, g_results:0x8021c740, g_payments:0x801e7e10,
 g_camera_owner:0x801ab850, g_stage_id:0x8018f481, g_stage_flags:0x801f365d,
 g_map_id:0x800e7ab9, g_tick_rate:0x800e9c13, g_chaos_frame:0x801936a9,
 g_camera_flags:0x801f0eba, g_site_flags:0x801952c8, g_cells:0x801f361c,
 g_site_members:0x801952c4, g_site_member_count:0x801952c1, g_event_pan:0x801f0d80,
 g_event_height:0x801f369c, g_event_camera:0x8018f58c, g_active_event:0x801f3610,
 g_result_audio:0x800eb0b0, g_result_audio_state:0x800eb0dc
};
const plain=qualify('plain',s,extra,part.size-16,'tools/goth-settlement.c');
const sy=plain.b.linked['.symtab'].bytes,st=plain.b.linked['.strtab'].bytes;let entry;
for(let i=0;i<sy.length;i+=16){const at=sy.readUInt32BE(i),name=st.toString('utf8',at,st.indexOf(0,at));if(name==='lc_reserve_loader')entry=sy.readUInt32BE(i+4);}
assert(entry>=part.address&&entry<part.address+part.size-16);
const reserve=qualify('reserve',s,{...extra,lc_settlement_award:entry},part.size-16,'tools/goth-settlement.c');
const retail={owner:retailOwner(m)};
assert.equal(retail.owner.sha256,part.sha256.toLowerCase());
fs.writeFileSync(path.join(native,'game/tools/goth-owner.json'),JSON.stringify({generator:'native/tools/generate-goth-owner.cjs',headerOffset,allocationSize:part.size,
 retail:retail.owner,plain:plain.owner,reserve:reserve.owner},null,2)+'\n');
console.log('Qualified complete settlement C, reserve loader, switch table and expanded-army data references.');
