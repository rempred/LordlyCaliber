'use strict';
// Qualify the complete C callers, ignoring only relocated imports and policy data.
const fs = require('node:fs'), path = require('node:path'), crypto = require('node:crypto');
const assert = require('node:assert/strict');
const {build, bindings} = require('./lib/compile-member.cjs');
const {member} = require('./lib/accepted-member.cjs');
const {patch} = require('./lib/encounter-patches.cjs');
const catalog = require('../game/accepted/rom-owners.json');
const root = path.resolve(__dirname, '../game/encounters');
const hash = bytes => crypto.createHash('sha256').update(bytes).digest('hex');
const rom = fs.readFileSync(process.env.LORDLY_TEST_ROM);
if (rom[0] === 0x37) rom.swap16();
assert.equal(hash(rom), '571e83396bc81e70da4c0a20313d82dbd7dfe685f2c37418c8e27f927e2cc67a');
const generator = 'native/tools/generate-encounter-source.cjs';
function save(file, data) {
  fs.writeFileSync(path.join(root, file+'.json'), JSON.stringify({generator, ...data}, null, 2)+'\n');
}
function part(start, size) {
  return {start, size, sha256:hash(rom.subarray(start,start+size))};
}
function qualify(name, start, imports = {}) {
  const {g, symbol, text, tables} = member(catalog, start);
  const size = text.reduce((n,p) => n+p.size, 0), address = text[0].address;
  const source = name === 'dispatcher' ? fs.readFileSync(path.join(root,'dispatcher.c')) : patch(start);
  const symbols = {...bindings(g,symbol), ...imports};
  const entries = [...new Set([...source.toString().matchAll(/\b(lc_\w+)\s*\(/g)].map(m=>m[1]))];
  const targets = new Map();
  for (const [i, entry] of entries.entries()) {
    symbols[entry] = 0x80189000 + i*16;
    targets.set(symbols[entry],entry);
  }
  const code = build(source, address, size, symbols, '.text', tables);
  const calls = [];
  for (let offset = 0; offset < size; offset += 4) {
    const word = code.readUInt32BE(offset);
    const entry = targets.get((((word & 0x3ffffff) << 2) | 0x80000000) >>> 0);
    if ((word >>> 26) !== 3 || !entry) continue;
    calls.push({offset, entry});
    code.fill(0, offset, offset+4);
  }
  if (name === 'rewards') code.writeUInt16BE(0,0x10245e-start);
  if (name === 'dispatcher') assert.ok(!code.subarray(size-28).some(Boolean));
  return {name, start, size, address, tables:!!tables.length, calls,
    retailSha256:part(start,size).sha256, compiledSha256:hash(code)};
}
const owners = Object.entries({
  card_text:0xe5968, card_message:0x10ddb4, materializer:0x23b048, persuasion:0x21495c,
  retreat:0x214bdc, recruit:0x2142c4, talk_results:0x219a14, action_budget:0x215cf0,
  menu_iterator:0x2159d0, round:0x21ebbc
}).map(([name,at]) => qualify(name,at));
save('custom-owners/catalog', {owners,dependencies:[2,7].map(id=>part(0x387c0+id*40,40))});
const dma = part(0x2de50,164), overlay = part(0x388d8,40);
save('dispatcher', {...qualify('dispatcher',0x13c060,{func_0002de50:0x8009da50,lc_rates:0x801e7d40}),
  dma,overlay,random:part(0x22e60,44)});
save('rewards', {...qualify('rewards',0x101ddc,{lc_reward_rows:0x2800000}),dma,overlay});
