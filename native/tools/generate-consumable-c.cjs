'use strict';
// Qualify the maintained C adaptation against pinned compiler inputs. Carries
// no compiled payload: normal ROM export compiles the same authenticated C.
const {member, adaptation} = require('./lib/accepted-member.cjs');
const fs=require('node:fs'),path=require('node:path'),assert=require('node:assert/strict');
const compile=require('./lib/compile-owned-c.cjs');
const {digest}=require('./decomp-evidence.cjs');
const native=path.resolve(__dirname,'..'),tools=path.resolve(process.argv[2]||path.join(native,'.local/n64-toolchain'));
const read=p=>JSON.parse(fs.readFileSync(path.join(native,p)));
const spec=read('game/consumables/effects.json'),sources=read('game/accepted/rom-owners.json').sources;
const m=member({sources}, spec.start);
const original=adaptation(native,m,read('game/consumables/effects-c.json'));
assert.equal(digest(fs.readFileSync(path.join(native,original.source))),original.sourceSha256);
const source='consumables/effects.c',input=fs.readFileSync(path.join(native,'game',source));
const work=fs.mkdtempSync(path.join(require('node:os').tmpdir(),'lc-wave32b-consumables-'));
const shared = sources.flatMap(g => g.headers);
original.headers = ['common/types.h','game/character_record.h','game/battle_clash.h','game/member_sprite_count.h',
  'game/army_records.h','game/equipment_data.h'].map(name => shared.find(h => h.path === 'include/' + name));
original.bindings = {g_player_character_records:0x80193bc0, g_player_soldier_pool:0x80190f80,
  rand:original.bindings.rand, character_apply_level_up:original.bindings.character_apply_level_up};
const headers=original.headers.map(h=>({name:h.path.slice(8),source:h.file.slice(5),sha256:h.sha256.toLowerCase()}));
const size=spec.size-80;
const {linked,symbols}=compile(native,{...original,name:'effects',sections:{'.text':spec.address}},
  input,work,{lc_effect_parameters:spec.address+size+48},tools);
const text=linked['.text'];assert.equal(text.address,spec.address);assert(text.size<=size);
// Retail calls the beginning of this allocation directly, including when
// the independent tree runtime delegates an unedited item to the base effect.
const syms = linked['.symtab'].bytes, strings = linked['.strtab'].bytes;
let entry;
for (let at = 0; at < syms.length; at += 16) {
  const name = syms.readUInt32BE(at);
  if (strings.toString('utf8', name, strings.indexOf(0, name)) === 'func_00041098')
    entry = syms.readUInt32BE(at + 4);
}
assert.equal(entry, spec.address, 'The consumable entry must be first in its retail allocation');
const code=Buffer.alloc(size);text.bytes.copy(code);
const manifest={generator:'native/tools/generate-consumable-c.cjs',source,sourceSha256:digest(input).toLowerCase(),
  original:{source:original.source,sourceSha256:original.sourceSha256,start:spec.start,size:spec.size},
  address:spec.address,size,padToOwner:true,sha256:digest(code).toLowerCase(),symbols,headers,
  metadata:{magic:'LCCONS01',version:1,size:80,parametersOffset:48,parameterCount:15}};
fs.writeFileSync(path.join(native,'game/consumables/effects-c.json'),JSON.stringify(manifest,null,2)+'\n');
console.log(`Qualified consumable C: ${text.size} code bytes in ${size}; 80 metadata/data bytes; original ${spec.size}-byte allocation retained.`);
