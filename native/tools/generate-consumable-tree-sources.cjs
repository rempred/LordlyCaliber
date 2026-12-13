'use strict';
// Maintained adaptations of accepted complete item owners; originals stay intact.
const {member, authenticated, adaptation} = require('./lib/accepted-member.cjs');
const fs=require('fs'),path=require('path'),crypto=require('crypto');
const root=path.resolve(__dirname,'..'),dir=path.join(root,'game/consumables');
const digest=b=>crypto.createHash('sha256').update(b).digest('hex');
const catalog=require('../game/accepted/rom-owners.json');
const owners=[];
for (const prior of require('../game/consumables/tree-owners.json').owners) {
 const m=member(catalog,prior.parts[0].start);
 const g=adaptation(root,m,prior);
 authenticated(root,m.g.source,m.g.sourceSha256);
 const source=fs.readFileSync(path.join(root,'game',prior.source));
 if (!source.toString().includes(prior.name+'(')) throw Error('Missing item owner '+prior.name);
 for (const part of prior.parts)
  if(!g.parts.some(p=>p.start===part.start&&p.sha256===part.sha256))throw Error('Changed item region: '+prior.name);
 const headers=g.headers.filter(h=>h.path!=='include/game/scenario_item_views.h');
 owners.push({...prior,headers,sourceSha256:digest(source),bindings:g.bindings,
  originalSource:g.source,originalSourceSha256:g.sourceSha256.toLowerCase()});
}
fs.writeFileSync(path.join(dir,'tree-owners.json'),JSON.stringify({generator:'native/tools/generate-consumable-tree-sources.cjs',owners},null,2)+'\n');
