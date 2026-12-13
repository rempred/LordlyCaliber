'use strict';
// Check native ESET framing with the independently implemented test codec.
const fs=require('node:fs'),assert=require('node:assert/strict');
if(process.argv.includes('--require-rom')&&!process.env.LORDLY_TEST_ROM) {
  console.log('Private ROM was not supplied for the native ESET corpus check.');process.exit(77);
}
const codec=require('./support/eset.cjs');
const fixtures=JSON.parse(fs.readFileSync(process.argv[2]));
for(const f of fixtures)for(const kind of ['raw','edited']) {
  const bytes=Buffer.from(f[kind],'hex'),model=codec.parseEset(bytes);
  assert.deepEqual(Buffer.from(codec.serializeEset(model)),bytes,f.name+' '+kind);
}
console.log(`PASS independent ESET codec: ${fixtures.length} original scenarios and ${fixtures.length} edited framing cases, including deployment/node growth and the shared final-row tail. Gameplay semantics and resource selection are outside this check.`);
