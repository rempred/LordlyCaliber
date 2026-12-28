'use strict';
const romSymbols = require('./support/attack-symbols.cjs');
const { parseLayout, loadScope, loadOverflow } = require('./support/linked-layout.cjs');
// Execute the native battle playback consumer (event11), including the real
// inverse spell/name readers. Rendering, actor discovery and timing are sinks.
const fs=require('node:fs'),assert=require('node:assert/strict');
const {FloatMips}=require('./float-mips.cjs');
const rom=fs.readFileSync(process.argv[2]);if(rom.readUInt32BE(0)===0x37804012)rom.swap16();
const layoutPath=process.argv[2]+'.layout.json';
const layout=fs.existsSync(layoutPath)?parseLayout(layoutPath):null;
const sym=a=>layout?layout.sym(a):a;
const h=rom.subarray(0x27c5300,0x27c5360),records=h.readUInt32BE(28),settings=h.readUInt32BE(32);
const m=new FloatMips();m.ram=new Uint8Array(0x800000);
const rawTrap=m.trap.bind(m);m.trap=(pc,fn)=>rawTrap(sym(pc),fn);
m.load(0x80070000,rom.subarray(0x400,0x2f000));
loadScope(m,rom,layout,'slab:cold-boot-loader-00040e80',0x8016af80,0x40e80,0x66e10);
loadScope(m,rom,layout,'ovl_10',0x801ad5a0,0x1f0a30,0x213b10);
loadScope(m,rom,layout,'slab:resource-loader-00213b10',0x801d0840,0x213b10,0x22a280);
loadScope(m,rom,layout,'slab:resource-loader-0022a280',0x801e6fb0,0x22a280,0x23a3a0);
const p=rom.subarray(0x5dc80,0x5dd00),base=p.readUInt32BE(24),at=p.readUInt32BE(12),end=p.readUInt32BE(48);
m.load(base,rom.subarray(at,at+end-base));
loadOverflow(m,rom,layout);
const stack=0x807ff000,actor=0x807c0000,stream=0x807d0000;
m.set('sp',stack);m.w32(romSymbols.g_battle_command_stream,stream);
function call(pc,args=[]){args.forEach((v,i)=>m.set(['a0','a1','a2','a3'][i],v));m.call(sym(pc));assert.equal(m.get('sp'),stack);return m.get('v0');}
function text(at){let result='';while(m.r8(at)){assert(result.length<512);result+=String.fromCharCode(m.r8(at++));}return result;}
let displayed='',logged=-1;
m.trap(romSymbols.battle_roster_lookup_actor,c=>c.set('v0',actor));
m.trap(romSymbols.func_0020BFE4,c=>c.set('v0',0)); // training/event predicate
m.trap(romSymbols.battle_actor_is_side_zero,c=>c.set('v0',1)); // caster side
m.trap(romSymbols.battle_effect_spawn,c=>{assert.equal(c.get('a1'),14);logged=c.get('a2');});
m.trap(romSymbols.battle_show_attack_name_panel,c=>{displayed=text(c.get('a0'));});
m.trap(romSymbols.battle_command_next_offset,c=>c.set('v0',32));
const rows=[];
// Include a renamed/replaced retail Gaze as well as independent new attacks.
// The retail name token comes from the actual exported forward reader.
for(const id of [25,...Array.from({length:Math.max(0,h.readUInt32BE(36)-159)},(_,i)=>159+i)]) {
 if(m.r8(records+id*16+4)<2)continue;
 // The copied spell produces a direct-name token while its effect program
 // remains its retail animation. Test the same command bytes as that producer.
 const token=id>=159?id:call(romSymbols.battle_attack_id_to_effect_id,[id]);
 m.w32(stream+4,0);m.w32(stream+0x810,0);m.w8(stream+0x32,255);
 m.load(stream+0x10,Buffer.from([11,8,0,0,0,0,token,0,0,0]));
 displayed='';logged=-1;
 call(romSymbols.lc_attack_playback);
 const expected=text(m.r32(records+id*16));
 assert.equal(displayed,expected,`battle name ${id}`);assert.equal(logged,id);
 rows.push(`${id}: ${displayed} (visual donor ${m.r8(settings+id*32+1)})`);
}
assert(rows.length>0);
console.log('PASS native event11 battle labels and action-log IDs: '+rows.join('; '));
