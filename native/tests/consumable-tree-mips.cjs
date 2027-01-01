'use strict';
const fs=require('fs'),assert=require('assert/strict');
const {Mips}=require('./support/mips-interpreter.cjs');
const {parseLayout,loadScope,loadOverflow}=require('./support/linked-layout.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const layout=fs.existsSync(process.argv[2]+'.layout.json')?parseLayout(process.argv[2]+'.layout.json'):null;
const h=0x27c5400,offset=rom.readUInt32BE(h+12),address=rom.readUInt32BE(h+16),size=rom.readUInt32BE(h+20),characters=0x80193bc0;
const entries=[[0x41098,0x8016b198],[0xc4650,0x801d7bf0],[0xc9850,0x801dcdf0],[0x1ad8cc,0x802195bc],[0x1ad0e4,0x80218dd4],[0x1a9290,0x80214f80]];
function cpu(){
 const m=new Mips();m.ram=new Uint8Array(0x800000);
 loadScope(m,rom,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
 loadScope(m,rom,layout,'slab:loader-dma-00087200',0x8019a7a0,0x87200,0xddf60);
 loadScope(m,rom,layout,'slab:scenario-loader-001a9290',0x80214f80,0x1a9290,0x1b2670);
 loadOverflow(m,rom,layout);
 if(rom.subarray(0x5dc80,0x5dc88).toString('ascii')==='LC05CLAS'){
  const cOff=rom.readUInt32BE(0x5dc8c),cLen=rom.readUInt32BE(0x5dc90),cRam=rom.readUInt32BE(0x5dc98);
  m.load(cRam,rom.subarray(cOff,cOff+cLen));
 }
 m.load(address,rom.subarray(offset,offset+size));
 if(!layout)for(const [at,ram]of entries)m.load(ram,rom.subarray(at,at+8));
 m.set('sp',0x805ff000);return m;
}
function run(m,item,id,apply,value=0){m.set('a0',apply);m.set('a1',value);m.set('a2',item);m.set('a3',id);m.call(0x8016b198);assert.equal(m.get('sp'),0x805ff000);return m.get('v0');}
for(const cls of [5,12])for(const random of [0,1,20,21]){
 const m=cpu(),id=1,base=characters+id*56;m.load(base,Buffer.alloc(56,0));m.w8(base+0x12,cls);m.w16(base+0x16,200);m.w16(base+0x18,50);m.w16(base+0x1c,100);m.w8(base+0x32,35);let calls=0;m.trap(0x8009c7cc,c=>{calls++;c.set('v0',random);});
 const q=run(m,1,id,0);assert.equal(m.r16(base+0x18),50);assert.equal(m.r16(base+0x1c),100);assert.equal(m.r8(base+0x32),35);assert.equal(calls,1);
 run(m,1,id,1,q);assert.equal(calls,1);assert.equal(m.r16(base+0x18),cls===5?90+random%21:50);assert.equal(m.r16(base+0x1c),cls===5?100:102+random%2);assert.equal(m.r8(base+0x32),25);
 run(m,1,id,1,q);assert.equal(m.r8(base+0x32),25); // A consumed plan cannot apply twice.
}
{const m=cpu(),base=characters+56;m.w16(base+0x16,301);m.w16(base+0x18,0);m.w8(base+0x33,0x24);run(m,7,1,0);run(m,7,1,1,50);assert.equal(m.r16(base+0x18),175,'revive then heal must execute both actions in order');assert.equal(m.r8(base+0x33),0x20);}
// The untouched Heal Seed and Revive Stone retain their native effects while
// other items use authored trees. Soldier flags are separate from characters.
{const m=cpu(),base=characters+56;m.w16(base+0x16,500);m.w16(base+0x18,100);assert.equal(run(m,2,1,0),300);run(m,2,1,1,300);assert.equal(m.r16(base+0x18),400);m.w8(0x80191010+100,0x24);run(m,6,100,1);assert.equal(m.r8(0x80191010+100),0x20);}
// Both menu gates consult the authored effects rather than Heal Leaf's old rule:
// a full-health non-Knight can use the item for strength/fatigue; a capped one cannot.
for(const canUse of [true,false]){
 const m=cpu(),base=characters+56,ui=0x80520000;m.w8(base+0x12,12);m.w16(base+0x16,200);m.w16(base+0x18,200);m.w16(base+0x1c,canUse?100:999);m.w8(base+0x32,0);
 m.set('a0',1);m.set('a1',1);m.set('a2',0);m.call(0x802195bc);assert.equal(m.get('v0'),Number(canUse));
 m.w32(0x80196af8,ui);m.set('a0',1);m.call(0x801d7bf0);assert.equal((m.r8(ui+0x1872+2)&128)===0,canUse);
}
console.log('Exported item trees: both branches, combined effects, one-time random rolls, single commit and revival passed.');
// Army Org batches every non-character mode, including custom mode 3.
for(const mode of [2,3]){
 const m=cpu(),base=characters+56;let groups=0x801971f2;
 if(mode===3)m.trap(layout.sym(0x8016f540),c=>c.set('v0',3));
 for(let at=rom.indexOf('LC07CAPA',0x2800000);at>=0;at=rom.indexOf('LC07CAPA',at+8))if(at%16===0&&rom.readUInt32BE(at+12)===at){groups=rom.readUInt32BE(at+24)+0x3802;break;}
 m.w8(groups,1);m.w8(groups+1,100);m.w8(base+0x12,5);m.w16(base+0x16,200);m.w16(base+0x18,100);m.w8(base+0x32,20);m.w16(0x80190f82,900);m.w16(0x80190ebc+200,450);
 m.set('a0',3);m.set('a1',0);m.set('a2',0);m.call(0x802195bc);assert.equal(m.get('v0'),1);
 run(m,3,1,0);run(m,3,100,0);run(m,3,1,1);run(m,3,100,1);
 assert.equal(m.r16(base+0x18),190);assert.equal(m.r8(base+0x32),15);assert.equal(m.r16(0x80190ebc+200),540);
}
{
 const m=cpu();
 m.trap(layout.sym(0x8016f540),c=>c.set('v0',1));
 for(const id of [1,2]){
  m.w16(characters+id*56+0x16,200);m.w16(characters+id*56+0x18,100);
  run(m,10,id,0);
 }
 run(m,10,1,1);run(m,10,2,1);
 assert.equal(m.r16(characters+56+0x18),100,'new single use invalidates the abandoned plan');
 assert.equal(m.r16(characters+112+0x18),137);
}
console.log('Character transaction reset, squad targets and Soldier limits passed.');
// Retail Heal Pack internally probes Heal Leaf. That probe must remain native
// even when Heal Leaf has an independently authored tree.
for(const injured of [true,false]){
 const m=cpu(),base=characters+56;let groups=0x801971f2;
 for(let at=rom.indexOf('LC07CAPA',0x2800000);at>=0;at=rom.indexOf('LC07CAPA',at+8))if(at%16===0&&rom.readUInt32BE(at+12)===at){groups=rom.readUInt32BE(at+24)+0x3802;break;}
 m.w32(address+32+3*4,0);m.w8(groups,1);m.w8(base+0x12,12);m.w16(base+0x16,200);m.w16(base+0x18,injured?100:200);m.w16(base+0x1c,injured?999:100);m.w8(base+0x32,injured?0:20);
 m.set('a0',3);m.set('a1',0);m.set('a2',0);m.call(0x802195bc);assert.equal(m.get('v0'),Number(injured),'unchanged Heal Pack uses native healing eligibility');
}
console.log('Independent item trees preserve retail Heal Pack eligibility.');

// Revive units and percentage rounding use the authored amount.
for (const [item, expected] of [[4,250],[5,150]]) {
 const m=cpu(),target=characters+56;
 m.w16(target+0x16,600);m.w16(target+0x18,0);
 const query=run(m,item,1,0);
 assert.equal(query,expected);
 run(m,item,1,1,query);
 assert.equal(m.r16(target+0x18),expected);
 m.set('a0',item);m.set('a1',1);m.set('a2',0);m.call(0x802195bc);
 assert.equal(m.get('v0'),0,'living character cannot use an item that only revives');
}
for (const [maximum,allowed] of [[99,0],[100,1]]) {
 const m=cpu(),target=characters+56;
 m.w16(target+0x16,maximum);m.w16(target+0x18,20);
 m.set('a0',9);m.set('a1',1);m.set('a2',0);m.call(0x802195bc);
 assert.equal(m.get('v0'),allowed,'one-percent healing must restore at least one HP');
}
// The field panel shows the selected target and the real predicted total without preparing an effect.
{
 const m=cpu(), target=characters+56, draws=[];
 let groups=0x801971f2;
 for(let at=rom.indexOf('LC07CAPA',0x2800000);at>=0;at=rom.indexOf('LC07CAPA',at+8))
  if(at%16===0&&rom.readUInt32BE(at+12)===at){groups=rom.readUInt32BE(at+24)+0x3802;break;}
 m.w8(groups,1);m.w16(target+0x16,97);m.w16(target+0x18,25);
 for(const pc of [0x802027dc,0x802012d8,0x80200dd0,0x80179034])m.trap(pc,()=>{});
 m.trap(0x802028a4,c=>draws.push(['current',c.get('a2'),c.get('a3')]));
 m.trap(0x802001a8,c=>draws.push(['number',c.get('a2')]));
 m.set('a0',10);m.set('a1',180);m.set('a2',24);m.call(0x80218dd4);
 assert.deepEqual(draws,[['current',25,97],['number',62],['number',97]]);
 run(m,10,1,1);assert.equal(m.r16(target+0x18),25,'drawing cannot arm an application');
}
// A fixed custom stat change displays the delta the target can receive.
for (const [op,field,initial,amount,expected] of [[7,0x1c,998,10,1],[7,0x1c,3,-10,-3],[6,0x16,3,-10,-2]]) {
 const m=cpu(),target=characters+56,program=Buffer.alloc(32);
 program[0]=op;program.writeInt16BE(amount,2);program.writeInt16BE(amount,4);
 m.load(0x80500000,program);m.w32(address+32+4,0x80500000);
 m.w16(target+field,initial);m.w16(target+0x18,3);
 const shown=run(m,1,1,0);
 assert.equal(shown|0,expected);
 run(m,1,1,1,shown);
 assert.equal(m.r16(target+field),initial+expected);
 if(op===6)assert.equal(m.r16(target+0x18),1,'current HP cannot exceed the reduced maximum');
}
// Compare default item state and RNG with the unchanged accepted-C adaptation.
// Compare character/Soldier state and RNG/growth calls, not the preview number:
// custom previews intentionally cap that number to the actual HP/fatigue change.
const retailPrograms=JSON.parse(fs.readFileSync(process.argv[3],'utf8'));
const programAddress=0x80500000;
assert.ok(address+size<programAddress,'test program storage is outside the exported runtime');
for(const [key,hex] of Object.entries(retailPrograms)){
 const item=Number(key);
 for(const id of ([1,2,3,6].includes(item)?[1,100]:[1]))for(const random of [0,1,29]){
  const results=[];
  for(const authored of [false,true]){
   const m=cpu(),base=characters+id*56;let rolls=0,growths=0;
   for(let n=1;n<45;n++)m.w32(address+32+n*4,0);
   if(authored){m.load(programAddress,Buffer.from(hex,'hex'));m.w32(address+32+item*4,programAddress);}
   if(id<100){
    m.w8(base+0x12,5);m.w8(base+0x13,20);m.w16(base+0x16,500);m.w16(base+0x18,item===7?0:100);
    for(let stat=0;stat<6;stat++)m.w16(base+0x1c+stat*2,100);
    m.w8(base+0x1b,50);m.w8(base+0x28,50);m.w8(base+0x32,40);m.w8(base+0x33,[6,7].includes(item)?0x24:0x20);
   }else{m.w16(0x80190f82,900);m.w16(0x80190ebc+id*2,450);m.w8(0x80191010+id,item===6?0x24:0x20);}
   m.trap(0x8009c7cc,c=>{rolls++;for(const r of ['a0','a1','a2','a3','t0','t1','t2','t3','t4','t5','t6','t7','t8','t9','v1'])c.set(r,0xdeadbeef);c.set('v0',random);});
   m.trap(0x8016eba4,c=>{growths++;const character=c.get('a0');c.w8(character+0x13,c.r8(character+0x13)+1);c.w16(character+0x16,c.r16(character+0x16)+7);});
   const amount=run(m,item,id,0);run(m,item,id,1,amount);
   results.push({character:id<100?Array.from({length:56},(_,n)=>m.r8(base+n)):null,
    soldierHp:m.r16(0x80190ebc+id*2),soldierStatus:m.r8(0x80191010+id),rolls,growths});
  }
  assert.deepEqual(results[1],results[0],`retail tree parity: item ${item}, target ${id}, random ${random}`);
 }
}
console.log('All 18 base retail item trees match native outcomes and random/growth calls.');

// Squad-wide (targetMode == 2) items must apply per-member effects to every member
// while firing squad/campaign-global effects (Unity, Goth, Chaos, etc.) strictly ONCE per item use.
{
 const m=cpu();
 let squadRecs=0x801971f0;
 for(let at=rom.indexOf('LC07CAPA',0x2800000);at>=0;at=rom.indexOf('LC07CAPA',at+8))
  if(at%16===0&&rom.readUInt32BE(at+12)===at){squadRecs=rom.readUInt32BE(at+24)+0x3800;break;}
 // Angel Fruit (item 5, targetMode == 2):
 // pc=0: IF retail(5) (jump=5)
 // pc=1: fatigue 50..50 (per-member)
 // pc=2: changeUnity 10..10 (once per use!)
 // pc=3: changeGoth 500..500 (once per use!)
 // pc=4: jump 5
 // pc=5: END
 const prog=Buffer.alloc(6*16,0);
 prog[0]=128;prog.writeUInt16BE(5,2);prog.writeUInt16BE(5,4);
 prog[16]=2;prog.writeInt16BE(50,18);prog.writeInt16BE(50,20);
 prog[32]=31;prog.writeInt16BE(10,34);prog.writeInt16BE(10,36);
 prog[48]=25;prog.writeInt16BE(500,50);prog.writeInt16BE(500,52);
 prog[64]=127;prog.writeUInt16BE(5,68);
 m.load(0x80500000,prog);
 m.w32(address+32+5*4,0x80500000);
 // Build a 5-member squad: 3 characters (ids 1, 2, 3) + 2 soldier groups (ids 100, 101).
 const members=[1,2,3,100,101];
 for(let i=0;i<5;i++)m.w8(squadRecs+2+i,members[i]);
 m.w8(squadRecs+0x0c,40); // initial Unity = 40
 m.w32(0x80196a6c,1000); // initial Goth = 1000
 for(const id of [1,2,3]){
  const b=characters+id*56;
  m.w8(b+0x12,5);m.w16(b+0x16,200);m.w16(b+0x18,200);m.w8(b+0x32,80);
 }
 m.w16(0x80190f82,300);m.w16(0x80190ebc+200,300);m.w16(0x80190ebc+202,300);
 // Stage Map context (1): prepare all 5 members (including Soldiers), then apply all 5.
 m.set('a0',5);m.set('a1',0);m.set('a2',0);m.call(0x802195bc); // sets CONTEXT=1
 assert.equal(m.get('v0'),1);
 const qs=members.map(id=>run(m,5,id,0));
 members.forEach((id,idx)=>run(m,5,id,1,qs[idx]));
 for(const id of [1,2,3])assert.equal(m.r8(characters+id*56+0x32),30,'per-member fatigue must apply to all 3 characters');
 assert.equal(m.r8(squadRecs+0x0c),50,'changeUnity must fire ONCE (+10, not +50) on a 5-member squad');
 assert.equal(m.r32(0x80196a6c),1500,'changeGoth must fire ONCE (+500, not +2500) on a 5-member squad');
 // Consecutive second Angel Fruit on the same squad must fire ONCE again (+10 Unity, +500 Goth).
 const qs2=members.map(id=>run(m,5,id,0));
 members.forEach((id,idx)=>run(m,5,id,1,qs2[idx]));
 for(const id of [1,2,3])assert.equal(m.r8(characters+id*56+0x32),0,'second Angel Fruit drains remaining fatigue');
 assert.equal(m.r8(squadRecs+0x0c),60,'second Angel Fruit adds +10 Unity once');
 assert.equal(m.r32(0x80196a6c),2000,'second Angel Fruit adds +500 Goth once');
 // If the first member is excluded by IF alive, the first eligible member (id=2) must still fire global op ONCE.
 const progAlive=Buffer.alloc(4*16,0);
 progAlive[0]=128+1;progAlive.writeUInt16BE(1,2);progAlive.writeUInt16BE(3,4); // IF alive -> jump 3
 progAlive[16]=31;progAlive.writeInt16BE(10,18);progAlive.writeInt16BE(10,20); // changeUnity +10
 progAlive[32]=127;progAlive.writeUInt16BE(3,36);
 m.load(0x80500000,progAlive);
 m.w16(characters+1*56+0x18,0); // member 1 dead
 const qs3=[1,2,3].map(id=>run(m,5,id,0));
 [1,2,3].forEach((id,idx)=>run(m,5,id,1,qs3[idx]));
 assert.equal(m.r8(squadRecs+0x0c),70,'first living member claims once-per-use Unity (+10) cleanly');
 console.log('Squad-wide once-per-use deduplication (Unity, Goth, consecutive uses, dead-leader fallback) passed.');
}
