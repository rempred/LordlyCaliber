'use strict';
// Static cross-feature ownership audit. ROM addresses are normalized z64.
// Authentication/bypass spans count as claims too: disjoint hook words can
// still discard each other's behavior when one replaces the enclosing function.
const fs=require('node:fs'),path=require('node:path');
const root=path.resolve(__dirname,'../game');
const read=name=>JSON.parse(fs.readFileSync(path.join(root,name),'utf8'));
function claims(){
 const result=[];
 const add=(group,name,start,size)=>{
  if(!Number.isSafeInteger(start)||!Number.isSafeInteger(size)||start<0||size<=0||start+size>0x4000000)
   throw Error(`Invalid ROM claim: ${group}:${name}`);
  result.push({group,name,start,end:start+size});
 };
 for(const file of ['tools/high-attack.json','tools/chaos.json','art/animation-overrides.json','attacks/effect-targets.json'])
  for(const row of read(file).sites)add(file,row.name||'',row.rom??row.offset,row.size??row.original.length/2);
 const animation=read('art/animation-overrides.json').layout;
 add('art/animation-overrides.json','OBSO loader',animation.bootstrapZ64,animation.bootstrapSize);
 add('art/animation-overrides.json','OBSO module',animation.moduleZ64,animation.moduleSize);
 add('animation-routes','class animation copy',0x6e810,152);
 add('animation-routes','scenario animation copy',0x1b902c,244);
 add('pose-runtime','battle pose interpreter',0x1f1218,1892);
 add('pose-runtime','battle pose dispatch',0x213180,88);
 add('pose-runtime','battle pose duration',0x1f197c,992);
 add('pose-runtime','battle pose duration dispatch',0x2131d8,88);
 for(const at of [0x1f1608,0x1f1610])add('capacity-references','wide pose member reference',at,4);
 add('tools/experience.json','battle XP owner',0x2190ac,964);
 for(const feature of read('tools/displays.json').features)
  for(const row of feature.sites)add('display-'+feature.name,row.name,row.rom,row.size);
 for(const file of ['tools/game-rules.json','tools/status-effects.json'])
  for(const [name,row] of Object.entries(read(file))){
   if(name==='trainingXp')continue;
   if(name==='goth'){
    const owner=read('tools/goth-owner.json').retail;
    add(file,name,owner.start,owner.size);
    for(const table of owner.tables)add(file,'settlement switch table',table.start,table.size);
   }else add(file,name,row.offset,row.size);
  }
 for(const file of ['encounters/custom-owners/catalog.json','classes/save-owners.json','shops/owners.json','scenarios/capacity/owners.json'])
  for(const row of read(file).owners)add(file,row.name||row.symbol||'',row.start,row.size);
 // Movement replaces entire native owners, including maintained capacity
 // variants. Recording only its entry jumps would miss discarded inner hooks.
 const movementParts=new Set();
 for(const owner of read('movement/owners.json').owners)for(const part of owner.parts){
  if(owner.name.toLowerCase()==='func_00101ddc')continue;
  const key=`${part.start}:${part.size}`;
  if(!movementParts.has(key)){add('movement',owner.name,part.start,part.size);movementParts.add(key);}
 }
 // Scenario setup also owns rewards/artwork. Movement replaces only its
 // table-copy/storm block, including every skipped instruction.
 add('movement','scenario movement setup',0x102db0,0x84);
 for(const name of ['fatigue','recovery']){
  const row=read('tools/game-rules.json')[name];
  add('movement',name+' cycle',row.offset,row.size);
 }
 const cursorSource=fs.readFileSync(path.resolve(root,'../engine/cursor_boundary.cpp'),'utf8');
 const cursorOffsets=cursorSource.match(/const quint32 offsets\[\]\{([^}]+)\}/);
 if(!cursorOffsets)throw Error('Cursor boundary hook declarations changed');
 for(const at of cursorOffsets[1].matchAll(/0x[\da-f]+/gi))
  add('cursor-boundary','ground/control query',parseInt(at[0],16),4);
 for(const file of ['classes/relocations.json','items/relocations.json','attacks/relocations.json'])
  for(const row of read(file).owners){
   for(const ref of row.references)for(const key of ['high','low'])add(file,row.start.toString(16),row.start+ref[key],4);
   for(const ref of row.calls||[])add(file,row.start.toString(16),row.start+ref.offset,4);
  }
 for(const row of read('classes/text-owners.json').routingOwners)
  add('classes/text-owners.json','class description routing',row.start,row.extent);
 for(const file of ['classes/text-owners.json','items/text-owners.json'])
  for(const row of read(file).owners)
   for(const key of ['high','low','word'])if(key in row)add(file,row.start.toString(16),row.start+row[key],4);
 for(const row of read('attacks/hooks.json').hooks)
  add('attacks/hooks.json',row.entry,row.rom,row.original?(row.sharedOwnerSize||8):row.size);
 add('consumable-trees','item executor',0x41098,1380);
 for(const owner of read('consumables/tree-owners.json').owners)
  for(const part of owner.parts)if(part.code)add('consumable-trees',owner.name,part.start,part.size);
 // The C variants retain the same data imports at these additional locations.
 for(const at of [0x13c2ac,0x13c2b0,0x2163d0,0x2163d8,0x2163e4,0x2163ec])
   add('capacity-references','configured encounter pool reference',at,4);
 for(const row of read('scenarios/capacity-references.json').owners)
  for(const ref of row.references){
   add('capacity-references',row.start.toString(16),ref.high,4);
   for(const use of ref.uses)add('capacity-references',row.start.toString(16),use.low,4);
  }
 for(const row of read('scenarios/capacity-bounds.json').owners)
  for(const ref of row.patches)add('scenarios/capacity-bounds.json',row.start.toString(16),ref.site,4);
 for(const row of read('scenarios/capacity-save-owners.json').owners)
  add('scenarios/capacity-save-owners.json',row.symbol||row.start.toString(16),row.start,row.size);
 for(const row of read('scenarios/capacity/patches.json').owners)
  add('capacity-c',row.symbol,row.start,row.size);
 for(const row of read('campaign/owners.json').owners)add('campaign',row.start.toString(16),row.start,row.end-row.start);
 const affinity=fs.readFileSync(path.resolve(root,'../engine/leader_affinity.h'),'utf8')
  .match(/offset\s*=\s*(0x[\da-f]+),\s*size\s*=\s*(0x[\da-f]+)/i);
 if(!affinity)throw Error('Combat-affinity owner declaration changed; update the ownership reader');
 add('combat-affinity','native eligibility and compiled group lookup',parseInt(affinity[1],16),parseInt(affinity[2],16));
 const flagSlots=fs.readFileSync(path.resolve(root,'../engine/class_data.h'),'utf8')
  .match(/flagGetterSlot\s*=\s*(0x[\da-f]+),\s*flagSetterSlot\s*=\s*(0x[\da-f]+)/i);
 if(!flagSlots)throw Error('Primary custom story flag slot declarations changed');
 for(const slot of flagSlots.slice(1))add('custom-story-flags','primary VM service12',parseInt(slot,16),4);
 const locationText=fs.readFileSync(path.resolve(root,'../engine/location_text.h'),'utf8')
  .match(/directoryWord\s*=\s*(0x[\da-f]+)/i);
 if(!locationText)throw Error('Location description directory declaration changed');
 add('location-descriptions','help resource directory',parseInt(locationText[1],16),4);
 const actionTextH=fs.readFileSync(path.resolve(root,'../engine/action_text.h'),'utf8');
 const actionDir=actionTextH.match(/directoryWord\s*=\s*(0x[\da-f]+)/i);
 const actionFunc=actionTextH.match(/funcOwnerOffset\s*=\s*(0x[\da-f]+)/i);
 const actionPairs=fs.readFileSync(path.resolve(root,'../engine/action_text.cpp'),'utf8')
  .match(/funcPairs\{\{([^;]+)\}\}/);
 if(!actionDir||!actionFunc||!actionPairs)throw Error('Action description relocation declarations changed');
 add('action-descriptions','help resource directory',parseInt(actionDir[1],16),4);
 const actionFuncBase=parseInt(actionFunc[1],16);
 for(const pair of actionPairs[1].matchAll(/\{\s*(\d+)\s*,\s*(\d+)\s*\}/g)){
  add('action-descriptions','55b28',actionFuncBase+Number(pair[1]),4);
  add('action-descriptions','55b28',actionFuncBase+Number(pair[2]),4);
 }
 const fieldSource=fs.readFileSync(path.resolve(root,'../engine/battlefield_clone.cpp'),'utf8');
 const modelLoads=fieldSource.match(/modelLoads\[\]\s*\{([^}]+)\}/);
 const rootUses=fieldSource.match(/resourceUses\[\]\s*\{([\s\S]+?)\};/);
 if(!modelLoads||!rootUses)throw Error('Independent battlefield native hook declarations changed');
 for(const address of modelLoads[1].matchAll(/0x[\da-f]+/gi))
  add('scenario-battlefields','native model table reference',parseInt(address[0],16),4);
 let rootPairs=0;
 for(const use of rootUses[1].matchAll(/\{\s*\d+\s*,\s*(0x[\da-f]+)\s*,\s*(0x[\da-f]+)\s*,\s*0x[\da-f]+\s*,\s*0x[\da-f]+\s*\}/gi)){
  rootPairs++;
  for(const address of use.slice(1))add('scenario-battlefields','native resource directory reference',parseInt(address,16),4);
 }
 if(!rootPairs)throw Error('Independent battlefield resource hook declarations were not collected');
 const vm=read('accepted/rom-owners.json').sources.find(t=>t.targetRanges.story_event_run_program);
 for(const part of vm.parts.filter(p=>p.symbol==='story_event_run_program'))
  add('story-event-vm',part.code?'story event interpreter':'opcode dispatch table',part.start,part.size);
 const settlementOwners=read('tools/goth-owner.json'),settlement=settlementOwners.retail;
 const settlementWords=new Set();
 for(const variant of [settlementOwners.plain,settlementOwners.reserve])
  for(const ref of variant.capacityReferences)
   for(const offset of [ref.high,ref.low])settlementWords.add(settlement.start+offset);
 for(const at of settlementWords)add('capacity-references','configured settlement pool reference',at,4);
 add('authored-missions','complete accepted mission settlement owner',settlement.start,settlement.size);
 const dispatcher=fs.readFileSync(path.resolve(root,'../engine/encounter_rate.h'),'utf8')
  .match(/romOffset\s*=\s*(0x[\da-f]+),\s*codeSize\s*=\s*(\d+)/i);
 if(!dispatcher)throw Error('Encounter dispatcher extent changed');
 add('encounter-dispatcher','scenario and global rates',Number(dispatcher[1]),Number(dispatcher[2]));
 const missionSource=fs.readFileSync(path.resolve(root,'../engine/mission_tables.cpp'),'utf8');
 const missionRefs=missionSource.match(/constexpr Reference references\[\] = \{([\s\S]+?)\n\};/);
 if(!missionRefs)throw Error('Extended mission table reference declarations changed');
 for(const ref of missionRefs[1].matchAll(/\{\s*(0x[\da-f]+),\s*(0x[\da-f]+),/gi))
  for(const at of ref.slice(1))add('mission-tables','native table reference',parseInt(at,16),4);
 const modelLimit=missionSource.match(/modelSearchLimit\s*=\s*(0x[\da-f]+)/i);
 if(!modelLimit)throw Error('Extended mission model search declaration changed');
 add('mission-tables','model lookup bound',parseInt(modelLimit[1],16),4);
 // The payout and rebuilt shop constructors are located inside authenticated
 // complete C owners, whose instruction scheduling can change with settings.
 add('mission-tables','configured settlement table reference',settlement.start,settlement.size);
 for(const at of [0x19be8c,0x19be90,0x19be94,0x19be98])
  add('mission-tables','qualified retail/rebuilt shop table reference',at,4);
 const capacitySource=fs.readFileSync(path.resolve(root,'../rebuild/capacity_runtime.cpp'),'utf8');
 const shopCapacity=capacitySource.match(/void linkShopCapacity\([\s\S]+?constexpr Reference references\[\] = \{([\s\S]+?)\};/);
 if(!shopCapacity)throw Error('Rebuilt shop capacity references changed');
 for(const ref of shopCapacity[1].matchAll(/\{\s*0x[\da-f]+,\s*0x[\da-f]+,\s*(0x[\da-f]+),\s*(0x[\da-f]+),/gi))
  for(const at of ref.slice(1))add('capacity-references','rebuilt shop pool reference',parseInt(at,16),4);
 const eventSource=fs.readFileSync(path.resolve(root,'../engine/scene_program_resources.cpp'),'utf8');
 const eventRefs=eventSource.match(/eventReferences\[\] = \{([\s\S]+?)\};/);
 if(!eventRefs)throw Error('Extended event directory references changed');
 for(const at of eventRefs[1].matchAll(/0x[\da-f]+/gi))
  add('event-directory','native event directory reference',parseInt(at[0],16),4);
 const dayNightH=fs.readFileSync(path.resolve(root,'../engine/day_night_transforms.h'),'utf8');
 const dnStageOff=dayNightH.match(/ownerOffset\s*=\s*(0x[\da-f]+)/i);
 const dnStageSz=dayNightH.match(/ownerSize\s*=\s*(\d+)/i);
 const dnWorldOff=dayNightH.match(/worldCleanupOffset\s*=\s*(0x[\da-f]+)/i);
 const dnWorldSz=dayNightH.match(/worldCleanupSize\s*=\s*(\d+)/i);
 if(!dnStageOff||!dnStageSz||!dnWorldOff||!dnWorldSz)throw Error('Day/night transform owner declarations changed');
 add('day-night-transforms','stage day/night transform owner',parseInt(dnStageOff[1],16),Number(dnStageSz[1]));
 add('day-night-transforms','world map day/night cleanup owner',parseInt(dnWorldOff[1],16),Number(dnWorldSz[1]));
 return result;
}
const family=name=>/^(capacity|scenarios\/capacity)/.test(name)?'capacity':name;
function overlaps(rows){
 const found=[];
 const sorted=[...rows].sort((a,b)=>a.start-b.start);
 for(let i=0;i<sorted.length;i++)for(let j=i+1;j<sorted.length&&sorted[j].start<sorted[i].end;j++){
  const a=sorted[i],b=sorted[j];
  // Internal relocation maps already reject conflicting writes. This gate
  // covers the missing boundary between independently implemented features.
  if(family(a.group)===family(b.group))continue;
  found.push({pair:[a.group,b.group].sort().join(' + '),start:Math.max(a.start,b.start),end:Math.min(a.end,b.end),a,b});
 }
 return found;
}
function check(rows,policies){
 const found=overlaps(rows),failures=[];
 for(const hit of found){
  const policy=policies[hit.pair];
  if(!policy||!policy.reason||!policy.ranges.some(([start,end])=>hit.start>=parseInt(start,16)&&hit.end<=parseInt(end,16)))
   failures.push(`${hit.pair} at z64 0x${hit.start.toString(16)}..0x${hit.end.toString(16)} (${hit.a.name}, ${hit.b.name})`);
 }
 if(failures.length)throw Error('Unreviewed runtime sharing. Compose both behaviors and add a combination regression before accepting:\n'+failures.join('\n'));
 return found;
}
// Use actual exported patch records as well as catalogs. A passing overlap
// scan is meaningless for an exporter whose writes were never collected.
function checkClaimCoverage(writes,rows,group){
 for(const write of writes)
  if(!rows.some(row=>row.group===group&&row.start<=write.start&&row.end>=write.end))
   throw Error(`Uncatalogued ${group} write at z64 0x${write.start.toString(16)}..0x${write.end.toString(16)}`);
}
function fixedStorage(){
 const rom=[],ram=[],engine=path.resolve(root,'../engine');
 for(const name of fs.readdirSync(engine).filter(n=>n.endsWith('.h'))){
  const text=fs.readFileSync(path.join(engine,name),'utf8');
  for(const match of text.matchAll(/descriptor(?:Rom)?Offset\s*=\s*(0x[\da-f]+),\s*descriptorSize\s*=\s*(\d+)/gi))
   rom.push({group:name,name:'descriptor',start:parseInt(match[1],16),end:parseInt(match[1],16)+Number(match[2])});
 }
 const add=(name,start,size,address)=>{
  rom.push({group:name,name,start,end:start+size});
  if(address>=0x80400000)ram.push({group:name,name,start:address,end:address+size});
 };
 for(const file of ['tools/high-attack.json','tools/chaos.json'])
  for(const row of read(file).sites)if(row.rom>=0x2700000)add(file,row.rom,row.size,row.ram);
 for(const feature of read('tools/displays.json').features)
  for(const row of feature.sites)if(row.rom>=0x2700000)add(feature.name,row.rom,row.size,row.ram);
 const animation=read('art/animation-overrides.json').layout;
 add('animation override',animation.moduleZ64,animation.moduleSize,animation.moduleRam);
 ram.push({group:'tools/high-attack.json',name:'High Attack scene and command stream',
           start:0x80449810,end:animation.moduleRam});
 const reserve=read('tools/game-rules.json').reserve;
 add('reserve XP',reserve.offset,reserve.size,reserve.address);
 const promotion=fs.readFileSync(path.join(engine,'expanded_promotion_resource.h'),'utf8').match(/romOffset\s*=\s*(0x[\da-f]+),\s*slotSize\s*=\s*(\d+)/i);
 if(!promotion)throw Error('Expanded promotion storage declaration changed; update the ownership reader');
 add('promotion artwork',parseInt(promotion[1],16),Number(promotion[2]));
 const item=fs.readFileSync(path.join(engine,'class_text.h'),'utf8').match(/itemDescriptorOffset\s*=\s*(0x[\da-f]+)/i);
 if(!item)throw Error('Item description storage declaration changed; update the ownership reader');
 add('item description descriptor',parseInt(item[1],16),64);
 const mission=fs.readFileSync(path.join(engine,'mission_tables.h'),'utf8').match(/descriptorOffset\s*=\s*(0x[\da-f]+)/i);
 const missionSize=fs.readFileSync(path.join(engine,'mission_tables.cpp'),'utf8').match(/headerSize\s*=\s*(\d+)/);
 const eventDirectory=fs.readFileSync(path.join(engine,'scene_program_resources.h'),'utf8').match(/expandedEventDirectory\s*=\s*(0x[\da-f]+)/i);
 const eventHeader=fs.readFileSync(path.join(engine,'scene_events.h'),'utf8');
 const retailRows=eventHeader.match(/retailRowCount\s*=\s*(\d+)/),customRows=eventHeader.match(/customRowCapacity\s*=\s*(\d+)/);
 if(!mission||!missionSize||!eventDirectory||!retailRows||!customRows)throw Error('Expanded mission storage declarations changed');
 add('mission table descriptor',parseInt(mission[1],16),Number(missionSize[1]));
 add('expanded event directory',parseInt(eventDirectory[1],16),4+4*(Number(retailRows[1])+Number(customRows[1])));
 return {rom,ram};
}
function checkStorage(storage){
 for(const [space,rows] of Object.entries(storage)){
  for(const row of rows)
   if(row.start<0||row.end<=row.start||row.end>(space==='ram'?0x80800000:0x2800000))
    throw Error(`${space} allocation exceeds its reserved area: ${row.name}`);
  const sorted=[...rows].sort((a,b)=>a.start-b.start);
  for(let i=1;i<sorted.length;i++)if(sorted[i].start<sorted[i-1].end)
   throw Error(`${space} allocation collision: ${sorted[i-1].group} and ${sorted[i].group}`);
 }
}
module.exports={claims,overlaps,check,checkClaimCoverage,fixedStorage,checkStorage};
if(require.main===module){
 const rows=claims(),policies=JSON.parse(fs.readFileSync(path.join(__dirname,'runtime-sharing.json'),'utf8'));
 const hits=check(rows,policies);
 if(process.argv[2]==='--export'){
  if(!process.argv[3])throw Error('Missing export catalog path');
  checkStorage(fixedStorage());
  fs.writeFileSync(process.argv[3],JSON.stringify({claims:rows,sharing:policies}));
  process.exit(0);
 }
 console.log(`${rows.length} catalogued ROM claims checked; ${hits.length} cross-feature intersections have explicit composition contracts.`);
 const storage=fixedStorage();checkStorage(storage);
 console.log(`${storage.rom.length} fixed ROM storage regions and ${storage.ram.length} extension RAM modules are disjoint.`);
 console.log('Scope: native catalogued writes/bypasses and fixed storage. Dynamic sizes, overlay lifetimes, imported legacy arenas and gameplay require exporter/instruction tests too.');
}
