'use strict';
// Parser widths come from the maintained recovered C, semantic labels from the
// existing Editor feature reference. Neither input contributes game payloads.
const fs=require('node:fs'),path=require('node:path'),vm=require('node:vm'),assert=require('node:assert/strict');
const root=path.resolve(__dirname,'../..');
const {buildModel}=require(path.join(root,'tools/generate-cutscene-director-parser-model.js'));
const catalog=require('../game/accepted/rom-owners.json');
const dispatcher=catalog.sources.find(owner=>owner.name==='func_00284288');
const source='native/'+dispatcher.source,model=buildModel(path.join(root,source));
assert.equal(model.source.sha256,dispatcher.sourceSha256);
const context={window:{OB64:{}}};vm.createContext(context);
vm.runInContext(fs.readFileSync(path.join(root,'cutscene-data.js'),'utf8'),context);
const data=context.window.OB64.cutsceneData,grammar=data.directorGrammar;
const nameOverrides = {
  0x5e: 'scene_background_channel_replace'
};
const actorFields = {
  0x05: ['window_slot'],
  0x06: ['window_slot'],
  0x07: ['actor_slot','start_x_milliunits','start_z_milliunits','target_x_milliunits','target_z_milliunits','duration','speed'],
  0x08: ['resource_index','sequence_index','duration'],
  0x1c: ['actor_slot','channel_index'],
  0x26: ['resource_index','actor_slot','path_index','sample_count'],
  0x28: ['actor_slot','prim_r','prim_g','prim_b','env_r','env_g','env_b','mode'],
  0x29: ['actor_slot'],
  0x2a: ['actor_slot','class_id','variant','animation_key','facing','equipment_mode'],
  0x2b: ['compare_mode_and_actor_slot', 'target', 'unused_word'],
  0x39: ['lifecycle_mode'],
  0x3b: ['width_or_a','height_or_b','x_or_c','y_or_d','param_e','param_f'],
  0x3d: ['duration'],
  0x3f: ['presentation_mode'],
  0x49: ['ribbon_slot','path_group','path_entry','percent','selected','tip','color','extended','shade'],
  0x4a: ['ribbon_slot','start_limit','end_limit'],
  0x4b: ['ribbon_slot','keep_trail'],
  0x4d: ['left','top','right','bottom','target_x','target_y','limit','mode','unused'],
  0x50: ['echo_mode','duration','value'],
  0x59: ['target_label'],
  0x5d: ['unit_mode','count_override','group_selector'],
  0x5e: ['channel_slot','member_index','group_selector'],
  0x5f: ['x1','y1','x2','y2','mode_0','mode_1'],
  0x60: ['aux_slot','program_id'],
  0x61: ['actor_slot','program_id'],
  0x62: ['panel_slot','preset_id'],
  0x63: ['sprite_slot','bank','animation','loop_flag','x','y','angle','path_group','path_entry','reuse_flag'],
  0x64: ['sprite_slot','bank','animation','loop_flag'],
  0x66: ['sprite_slot'],
  0x6b: ['panel_slot'],
  0x6c: ['control_kind'],
  0x70: ['audio_context','command'],
  0x71: ['audio_context','duration','pan','pitch'],
  0x76: ['start_x','start_y','unused','target_x','target_y','reverse','duration'],
  0x7c: ['channel_index'],
  0x80: ['actor_slot'],
  0x83: ['panel_slot'],
  0x88: ['suppress_board'],
  0x8b: ['panel_slot'],
  0x8c: ['cursor_latch'],
  0x90: ['compare_mode','signed_target','actor_slot'],
  0x92: ['actor_slot','class_id'],
  0x94: ['presentation_mode'],
  0x95: ['actor_slot','battle_grid_cell'],
  0x96: ['rebuild_mode'],
  0x99: ['substream_selector'],
  0x9b: ['ground_mesh_slot'],
  0x9c: ['actor_slot','enable_ground_height'],
  0x9d: ['actor_slot','height_units'],
  0xa1: ['compare_mode','signed_target','actor_slot'],
  0xa4: ['filter_mode'],
  0xa6: ['actor_slot','unit_member_index'],
  0xa7: ['actor_slot'],
  0xaa: ['signal_selector'],
  0xae: ['panel_slot','help_section_0_to_9'],
  0xb4: ['audio_route','gain_index','step','duration'],
  0xb6: ['signed_delta'],
  0xc2: ['anchor_actor_slot', 'initial_body_pose'],
  0x80000003: ['next_scene_selector'],
  0x80000005: ['label_id'],
  0x80000006: ['background_selector'],
  0x80000008: ['transition_mode','duration'],
  0x80000009: ['controller_selector','x_milliunits','y_milliunits','z_milliunits'],
  0x8000000a: ['effect_command','actor_slot_0','actor_slot_1','actor_slot_2','actor_slot_3']
};
const rows=model.entries.map(entry=>{
 const semantic=grammar.find(g=>g.opcodeU32===entry.opcodeU32);assert(semantic);
 const actorOperands = entry.opcodeU32 === 0x14
   ? ['actor_slot','art_bank','animation_key','facing','x_milliunits','y_milliunits','z_milliunits','depth_flag','variant']
   : entry.opcodeU32 === 3
   ? ['actor_slot','art_bank','animation_key','facing','x_milliunits','y_milliunits','z_milliunits','variant'] : null;
 // Runtime-qualified corrections to the older browser feature reference.
 const descriptions={
  0x26:'Loads sampled coordinate catalog 0x019A856A[resource_index], builds a linear (2-point) or natural cubic spline (3+ points) path for path_index across sample_count frames, and assigns it to actor_slot (func_002a3bc0 / cutscene_actor_update_paths).',
  0x27:'Returns 1 while the sampled catalog path on actor slot producer_input is active, or 0 once all samples finish and the path slot clears (func_002a3efc).',
  0x30:'Queries the combat presentation lifecycle state byte at 0x801CFC70, returning 1 when negative or the signed byte value otherwise (func_0029C19C).',
  0x54:'Returns 1 during image interpolation, -1 while echo trails drain, and 0 when finished.',
  0x5e:'Replaces or clears background channel slot channel_slot in g_cutscene_scene_manager->field_1C04 from background group directory 0x016B3D18[group_selector][member_index]. Passing member_index = -1 frees and clears the channel (func_002B0E8C).',
  0x82:'Initializes the People / Army Management board state and loads its subject layout and sprites (func_0028B264).',
  0x86:'Destroys the People / Army Management board state and frees its allocated subjects and panels (func_0028B348).',
  0x87:'Returns 1 when the Army Management board cursor latch byte (+0x23C) is not 1, or 0 when latched to 1 (func_002907F8).',
  0x88:'Writes the Army Management board suppression byte (+0x23B) (func_002907E8).',
  0x8c:'Writes the Army Management board cursor latch byte (+0x23C) (func_00290810).',
  0x90:'Compares the signed actor profile. A vacant slot or zero art key gives -1. Other actors use their roster gender and alignment band, with story-class overrides.',
  0x94:'Switches the People / Army Management board focus and subject alpha highlighting mode (mode 1 highlights linked subjects/paths; func_0028F918).',
  0x9b:'Loads LZSS ground mesh 0x01890AFE[ground_mesh_slot] into g_cutscene_scene_manager->field_0010 (func_002B19D8; unused in retail scenes, where the retail plane loop swaps vertex and triangle pointers).',
  0x9c:'Sets bit 0 of actor +0x145 to enable or disable ground-height snapping on actor_slot, or on all 28 occupied actors when actor_slot = -1 (func_002B20C4).',
  0xa1:'Compares the signed roster result: 0 for a vacant or unlinked slot, 1 for a persistent character, 2 for a deployed character.',
  0xae:'Replaces the text of an open Army panel. Help 7 expands the scene subject. Help 8 and 9 expand the selected name.',
  0xc2:'The first eligible briefing row uses the occupied anchor. Each later component copies the preceding actor after its first pose. The two operands use their signed low 16 bits.',
  0x80000009:'Starts the selected mode-2 controller (0 through 5). The script divides each signed coordinate by 1000. The launcher passes the three float words unchanged and the scene keeps the handle returned by the scheduler.',
  0x8000000a:'Binds up to four actor slots (actor_slot_0..3) into battle roster slots and dispatches combat effect effect_command via func_0025FC94 (func_0029BEF4).'
 };
 const span=entry.widthKind==='terminal-with-trailer'?2:entry.staticWordSpan;
 assert.equal(span,semantic.sourceWordSpan);assert.equal(span-1,semantic.operandRoles.length);
 assert.equal(entry.queryRecordKind,semantic.queryRecordKind);
 const operands = actorFields[entry.opcodeU32] || actorOperands || semantic.operandRoles;
 assert.equal(operands.length, span - 1, `Operand count mismatch for 0x${entry.opcodeU32.toString(16)}`);
 return {opcode:entry.opcodeU32,words:span,name:nameOverrides[entry.opcodeU32] || semantic.name,description:descriptions[entry.opcodeU32] || semantic.semanticSummary,
  operands,query:entry.queryRecordKind,mode:entry.directorModeRequirement};
});
const names={};for(const scene of data.scenes){
 const key=parseInt(scene.directorKey,16);if(!Number.isInteger(key))continue;
 names[key]={name:scene.friendlyName||scene.technicalName||scene.assetId,decodedSha256:scene.source.decodedSha256};
}
const selectorNames={};
for(const scene of data.scenes){
 const key=parseInt(scene.directorKey,16);
 if(!names[key])continue;
 for(const row of scene.source && scene.source.directorSelectorRows || [])selectorNames[row]=names[key].name;
}
fs.writeFileSync(path.join(root,'native/game/director/grammar.json'),JSON.stringify({
 generator:'native/tools/generate-director-grammar.cjs',source,
 sourceSha256:model.source.sha256,sourceCommit:catalog.revision,rows,names,selectorNames,
 claimedSelectors:[...new Set(data.scenes.flatMap(s=>s.source && s.source.directorSelectorRows || []))].sort((a,b)=>a-b),
 continuations:data.directorContinuationStreams.map(s=>({selector:s.selector,key:s.resourceKey,decodedSha256:s.decodedSha256}))},null,2)+'\n');
console.log(`Generated ${rows.length} C-checked opcode descriptions and ${Object.keys(names).length} scene labels.`);
