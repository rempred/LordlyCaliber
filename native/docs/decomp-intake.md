# Using newly accepted Decomp C

## Wave 7.1 verification (4a7b150a)

All five catalogs use fingerprint `C2FCF979927F2754CA78F4912B31BA1580194827E8E18CF65E289E9E434A201D`.
The 868 producers (844 KMC, 24 IDO) cover 4,792 pure C targets and 4,939 functions.
The portable build compiles KMC sources and retains the IDO sources for inspection.
The header review covered 122 changed headers, 37 added headers and eight changed included C fragments.
KMC prototype checks caught calls that needed explicit declarations, including the day/night character initializer.
Attack callbacks use the upstream prototypes so floating-point arguments keep their declared widths.

| Input and check | Expected result | Observed |
| --- | --- | --- |
| Import whole rows and shared rows with named TU slices | Each claim matches one physical section. Unclaimed intervals remain available. | 491 whole rows and 31 slices in seven shared rows matched. Nine sibling intervals remained unclaimed. |
| Recompile KMC data references, including omitted addends | Each relocation agrees with the assembler object and every linked block matches retail. | All 4,109 relocations matched, including 336 nonzero named addends omitted across eight TUs. All 5,593 KMC blocks matched retail. |
| Run the retail and rebuilt actor pose interpreters with a distinct sound origin | Both pass all three coordinates from 0x80239240 to the projector. | Both passed the origin check and produced matching results for 2,275 programs and 54,600 invocations each. The projector and audio services were simulated. |
| Extract sources from a clean US Rev 0 ROM | The portable CLI authenticates the complete library without a Decomp checkout. | 1,241 source and include files, 5,626 placed C parts, zero changed parts and 828 named archive members. |

## December 11 Super-Waves 16-21 and Semantic Naming Pass 2 intake (`565cdf82`)

The editor and portable CLI use Decomp revision `565cdf82` (verified state `FF65E7D2`). The library retains **4,704 accepted targets** (`4,699` pure C and `5` hybrid C across `4,573` producer C files and `4,846` functions; `+421` targets since `c36988e8`) and `334` shared headers (`4,907` source and header files). The compiled ROM baseline authenticates `4,974` exact blocks (`4,742` code and `232` read-only data), and the effect preview baseline compiles `541` accepted owners (`550` blocks).

| Editor area | What the new code and tooling changed |
| --- | --- |
| Discarded literal padding in ROM baseline | `generate-accepted-owners.cjs` and `build-accepted-rom.cjs` now honor `discardedTrailingZeroPadding` / `trailingZeroPaddingBytes` on `retainedLiteralBinding` proofs (such as `func_000cc460`'s 8-byte literal at `0x000DCB80` followed by 8 zero padding bytes discarded before `func_000cc828`'s jump table at `0x000DCB88`), authenticating the full compiler payload SHA-256 and zero padding before emitting exact ROM extents. |
| Newly matched whole-owner promotion C (`owners.json`: 35 -> 38) | Migrated all three newly matched promotion menu owners (`func_000c3900`, `func_000cc828`, `func_000cd3e8`) from generated instruction assembly to compiled accepted C (`acceptedC: true`) in `game/promotion/owners.json`, `rebuild/compiler.cpp`, `rebuild/promotion_runtime.cpp`, `generate-accepted-owners.cjs`, and `CMakeLists.txt`. `func_000bbd50` also graduated from `HYBRID_C` to `PURE_C`. `audit-source-selection.cjs --require-whole-owners` reports `0` whole-owner assembly gaps and `0` unclassified assembly files. |
| Semantic Naming Pass 2 & Angel Knight / Zombie renames | Upstream renamed `188` functions (including `3` `nativeTextTail` v2 targets via `ownerSymbol`) and `28` globals, plus the scenario-end Angel Knight / Zombie chain (`scenario_end_update_sequence`, `scenario_end_prepare_fallen_transformations`, `scenario_end_update_fallen_transformations`, `scenario_end_draw_transformation_panel`, `scenario_end_has_spare_angel_knight_equipment`, `scenario_end_revive_undead_units`). Updated `generate-accepted-owners.cjs`, `CMakeLists.txt`, `generate-enemy-capacity-adapters.py`, `generate-movement-c.cjs`, `rebuild/movement_runtime.cpp`, `tests/enemy-capacity-mips.cjs`, `tests/capacity-linked-mips.cjs`, `tests/movement-types-mips.cjs`, `tests/settlement-mips.cjs`, `tests/consumable-visual-mips.cjs`, `tests/portrait-selection-mips.cjs`, and `docs/mechanics-*.md` / `docs/game-systems.md`. |
| Refreshed derived C patch catalogs | Regenerated all derived C patch catalogs (`body-policy-c.json`, `campaign/flag-owners.json`, `consumables/effects-c.json`, `consumables/tree-owners.json`, `director/story-logic.json`, `movement/owners.json`, `scenarios/capacity/owners.json`, `scenarios/capacity-save-owners.json`, `scenarios/squad-member.json`, `shops/consumers.json`, `tools/chaos-call.json`, `tools/goth-owner.json`) against `565cdf82` and removed the 8 retired legacy-named enemy-capacity `.c` copies and 5 legacy-named movement `.c` copies. |

## December 7 semantic naming and shared domain headers intake (`c36988e8`)

The editor and portable CLI use Decomp revision `c36988e8` (verified state `31773BFF`). The library retains **4,283 accepted targets** (`4,277` pure C and `6` hybrid C across `4,152` producer C files and `4,365` functions) and now includes `276` shared headers (`4,428` source and header files: `+5` new domain headers `equipment_data.h`, `map_unit.h`, `army_records.h`, `battle_clash.h`, and `army_org.h`; retired `scenario_source_record.h`). The compiled ROM baseline authenticates `4,493` exact code and read-only blocks, and the effect preview baseline compiles `541` accepted owners (`550` blocks).

| Editor area | What the new code and tooling changed |
| --- | --- |
| Semantic function and global renames | Upstream renamed `137` standalone functions (`ownerSymbol` retains original `func_XXXXXXXX` assembly names in `config/matching-c-targets.json`) and `36` global symbols (`g_class_records`, `g_player_character_records`, `g_scenario_character_records`, `g_squad_records`, `g_legion_records`, `g_army_org_workspace`, `g_map_unit_ptrs`, `g_map_unit_active_count`, `g_battle_scene_context`, `g_cutscene_scene_manager`, `g_item_inventory`, `g_player_soldier_hp_table`, etc.). |
| CLI dual-name symbol resolution | `AgentSymbolIndex` (`app/agent_xrefs.cpp`) aliases physical `func_XXXXXXXX` region names to their renamed C targets when entry ROM offsets match, and populates `region` metadata when queried by semantic name. Both legacy `func_XXXXXXXX` names and new semantic names resolve cleanly in `symbol`, `read`, `xrefs`, `assembly`, and `routine.check`. `accepted-c-coverage.cjs` and `decomp-interest.cjs` also honor `ownerSymbol`. |
| Host preview and CMake wiring | Updated `CMakeLists.txt` and `game/director/actor_roster.c` for `class_ids_are_equivalent` (formerly `func_00045e5c`), and updated `CMakeLists.txt` and `generate-accepted-owners.cjs` for the four renamed `owners.json` targets (`battle_recruit_side_one_member`, `battle_update_persuasion_sequence`, `battle_actor_apply_stat_modifier`, and `battle_compute_attack_amount`). |
| Refreshed C patch catalogs and adapters | Regenerated all derived C catalogs (`body-policy-c.json`, `campaign/flag-owners.json`, `consumables/effects-c.json`, `consumables/tree-owners.json`, `director/story-logic.json`, `movement/owners.json`, `scenarios/capacity/owners.json`, `scenarios/capacity-save-owners.json`, `shops/consumers.json`, `tools/chaos-call.json`, and `tools/goth-owner.json`) for renamed globals, `SquadRecord` / `MapUnit` / `CharacterClassRecord` shared headers, and retired `scenario_source_record.h`. Updated `rebuild/movement_runtime.cpp` for `class_get_movement_type` and `0x80187c14` base (`CharacterClassRecord`). |
| Config schema v5 check | Confirmed zero Editor scripts parse `config/matching-c-linkage.json` directly; all intake scripts read only `build/current/state.json` and hash-bound proof artifacts. |

## December 6 matching-C intake (`bb27b022`) and zero-partial-ASM C rebuilds

The editor and portable CLI use Decomp revision `bb27b022` (verified state `CFB8F1C6`). The library contains **4,283 accepted targets** (`4,277` pure C and `6` hybrid C — `+773` new owners, `+802` pure C including `29` hybrid-to-pure conversions, and `0` symbol renames), represented by `4,152` producer C files (`4,365` functions) and `272` headers (`4,424` source and header files). The compiled ROM baseline authenticates `4,493` exact code and read-only blocks, and the effect preview baseline compiles `541` accepted owners (`550` blocks).

| Editor area | What the new code and tooling changed |
| --- | --- |
| Section-assigned assembly baseline | `generate-accepted-owners.cjs` and `build-accepted-rom.cjs` preserve Decomp's `section-assigned` text mode (`.section .ob64.text,"ax",@progbits`) so functions beginning with `mult` (such as `func_002B2174`) match retail bit-for-bit without GNU `as` 2.6 inserting a leading `.text` hazard NOP. `func_000c37ec` graduated from `HYBRID_C` to `PURE_C`. |
| Whole-owner C patches (`0` whole-owner ASM gaps) | All 6 newly-matched whole-owner ASM patches now compile from accepted C: custom encounter `materializer` (`func_0023B048`), `persuasion` (`func_0021495C`), and `retreat` (`func_00214BDC`); persuasion table lookup (`func_00214750` via `game/encounters/persuasion-lookup.c`, `LCPERS02`, with legacy `LCPERS01` readback preserved); `fatigue` (`func_00133944`); and `soldierMinimum` (`func_00127C50`). |
| Raw instruction patches eliminated (`0` partial ASM adapters over C) | Battle XP scaling and training bonus now compile together from accepted-derived `game/tools/experience.c` (`func_002190AC`, `LCXP` footer, legacy readback preserved). `deployment` (`func_0010D1E8`), `deploymentMenu` (`func_0010D2B0`), `deploymentMessage` (`func_00120080`), `resistance` (`func_0023697C`), `statusPowerUp` (`func_0021D784`), and `statusPowerDown` (`func_0021D7A8`) all compile from accepted C. |
| Newly-covered hook migrations | Controller Pak import (`func_00074a9c`) and export (`func_00074f90`) compile from `game/classes/pak-import.c` and `pak-export.c` (clearing `save-owners` ASM hooks to `0`). Expanded-army `func_00153898` and `func_0023B048` moved into compiled-C `game/scenarios/capacity/owners.json` (25 adapters). Battle caption renderer `func_001F265C` (`lc_caption_draw`) compiles directly in `game/attacks/attack-caption.c` without `captionSearch` instruction patching. |
| Refreshed C catalogs | Regenerated `body-policy-c.json`, `campaign/flag-owners.json`, `scenarios/capacity/owners.json`, `scenarios/squad-member.json`, `shops/consumers.json`, `tools/chaos-call.json`, and `tools/goth-owner.json` against `bb27b022`. |

## December 3 editor priority batch, battle renames and whole-owner C patches

The editor and portable CLI use Decomp revision `73590409` (verified state `7C8EEA5D`). The library contains **3,510 accepted targets** (3,475 pure C and 35 hybrid, `+859` pure C since `d59faaf2`), represented by 3,379 producer C files (3,584 functions) and 142 headers (`3,521` source and header files). The compiled ROM baseline authenticates 3,528 code regions and 95 read-only data regions (`3,623` blocks), and the effect preview baseline compiles 541 accepted owners (`550` blocks).

| Editor area | What the new code and tooling changed |
| --- | --- |
| Build and ELF read-only tables | `Compiler::compileAtLayout` and `build-accepted-effects.cjs` normalize `.rodata` section flags (`SHF_ALLOC`) and alignment (`4`) before linking, matching Decomp’s `switch-table-with-literals` layout (`fc2382e7`), and allow `< 16` zero-padding bytes at `.rodata` tails. `generate-effect-owners.cjs` reads the bundled `game/accepted/effect-inventory.json` and matches renamed symbols by normalized ROM start. |
| Whole-owner C patches (`owners.json`: 11 -> 18) | Seven previously assembly-backed whole-function patches now compile from accepted C with bounded operand/hook updates: custom encounter recruitment (`func_002142C4`, retaining delay-slot instructions where flagged) and talk results (`func_00219A14`), movement/rest recovery (`func_00133700`), kill alignment cap (`func_00233210`), rest healing (`func_00133BE0`), status attribute scaling (`func_0021D450`), and combat leader affinity (`func_002347B8`). |
| Expanded-army suspend/restore | Mission suspend load (`func_0005b008`) and save (`func_0005b864`) now compile in-place from maintained C adaptations (`game/scenarios/capacity-suspend-load.c` and `capacity-suspend-save.c`) at `0x80185108` and `0x80185964`, verifying that zero instructions change outside the 246 and 239 declared count, offset and pool-reference words. |
| Cutscene sound requests | Director command `0x6E` (`func_0028308C`) executes its compiled accepted C in `EffectMachine` during `SceneAudio::service`, matching command `0x6F`. |
| Battle status application and renamed interfaces | `lc_attack_status` in `game/attacks/attack-runtime.c` matches `func_00222E50.c` (`0, 0` trailing operands on `0x1A`, sleep/paralysis idle-pose resume when `!(flags & 2)`, `+ 22` ticks on petrification, and gated `0x2C` emission). Attack, capacity, movement, consumable, shop, Goth, Chaos Frame, campaign flag, body-policy and scene-logic generators were refreshed for the 33 renamed `battle_*` symbols, `BattleDispatchDescriptor`, `ScenarioCharacter` fields and shared headers. |

The portable editor reproduced all 41,943,040 bytes of US Rev 0 and passed whole-owner source selection (`0` whole-owner assembly gaps, `63` assembly files, `0` unclassified), runtime ownership, custom encounter installation, leader affinity, status/alignment/rest/recovery execution, expanded-army public export and SRAM suspend/restore, consumable trees, body policies, movement types, battlefields, Director scenes, 133 retail effects and 282 + 34 battle playback cases.

## November 23 character growth and map-unit distance

The editor and portable CLI use Decomp revision `d59faaf2` (verified state `261CEEE6`). The library contains **2,651 accepted targets** (2,616 pure C and 35 hybrid), represented by 2,520 C files and 114 headers.

For recruitment, consumable or battle patches, search for `character_apply_level_up`, previously `func_00044aa4`. Its argument is a pointer to the character to advance. The character initializer, level-up consumables and battle command `0x37` call the same routine at resident RAM `0x8016EBA4`. It retains retail growth rolls and the level-99 cap. Projects with ordinary feature edits pick up the binding automatically. If your project replaces a C module and its source guard reports a mismatch, compare your replacement with a fresh CLI build plan and update the call and guard together.

Connor (Cosburn, `cosburn92`) supplied the matching source for `func_0012EC6C`. It checks whether a map unit is strictly less than 0.5 units from site `-1` in the horizontal plane. The CLI source workspace links it to its assembly and normalized ROM offset `0x0012EC6C`. The original repository, function name and commit credit are preserved in the [bundled source](../game/accepted/library/src/lib/func_0012EC6C.c).

The portable editor reproduced all 41,943,040 bytes of US Rev 0 and reopened the export with zero edits. Exported instructions advanced the selected character in battle, applied both the stock one-level item and an authored two-level item, and stopped at level 99. Army initialization, reserve XP, expanded-army movement and seven positions around the map-unit distance boundary also passed their checks.

## November 23 boot resource calls and diagnostic declarations

The editor bundles Decomp revision `662d6b24`, verified state `922C8E4D`. It updates 28 matching C files and three headers. Another 13 C files depend on a revised header. Decomp’s interface checker can now read all 2,519 C inputs with zero exceptions. The matching total remains 2,650 accepted targets. The portable CLI’s source workspace includes all 2,519 C files and 114 headers. [Published Decomp revision](https://github.com/rempred/OB64-Decomp/commit/662d6b24fd1b63554ef162dc0370a15c045f1ee2)

For patches that load or release game resources, use `game/boot_command_stream.h` in the extracted matching-C library. The first word selects the resource or operation. Further words depend on that operation. The custom shop stock builder now uses this header for both its archive lookups and its cleanup call. Movement and expanded-army builds also use the revised declarations. For patches that call the retail diagnostic stubs, `common/syncprintf.h` declares the format string and optional arguments. The US Rev 0 stubs produce no text.

If your project replaces the `shop_stock` C module itself, compare your replacement with the source from a fresh CLI build plan before updating its `expectedSourceSha256`. Ordinary shop inventory edits use the updated builder automatically.

The portable editor reproduced all 41,943,040 retail bytes. Exported game instructions passed checks for shop stock and cleanup, custom encounters, movement and expanded armies. Dialogue initialization and scene panels agreed with the retail instruction references. The saved Flarebrass project reproduced its previously played ROM.

## November 23 shared C interfaces

The editor uses published Decomp revision `87530794`, verified state `6B883163`. The 2,650 accepted targets comprise 2,615 pure C and 35 hybrid C targets. Upstream revised 863 of the 2,519 bundled C files. Another 277 use a changed set of headers or changed header contents. The library gained 63 headers and refreshed 16 existing ones. The separate parser follow-up is outside this revision. [Published Decomp revision](https://github.com/rempred/OB64-Decomp/commit/87530794db28903f4d21a6a215518c286aceca55)

The export compiler and the effects preview use the same source revision. The editor also carries the new declarations into its story dispatcher, class artwork, movement, expanded-army, consumable, shop and Goth settlement patches. For example, the dispatcher now uses the shared battle-panel declarations, while movement and class artwork read the identified words in the battle roster record. The preview still needs the active overlay to identify a fixed-address effect callback.

The cutscene cast and party preview now calls the game's class-equivalence function through its shared declaration. The function returns an unsigned byte. The host caller previously declared an integer result, which could make it read bits outside that byte when choosing a cast member.

The portable editor exported and reopened all 41,943,040 US Rev 0 bytes unchanged. Its source workspace contains 2,519 matching C files, 113 headers and 6,184 assembly files. The effect preview drew all 133 retail effects in the existing playback test. The authored story dispatcher passed its 31 original-instruction and custom-command checks. A saved Flarebrass project also exported identically to its previously played ROM.

## November 21 unit panels, squad information and cutscene effects

Connor (`cosburn92`) contributed 40 source files in PR #3. The merged build links 39 new pure-C targets, bringing the editor to **2,650 accepted targets** (2,615 pure C and 35 hybrid). The boot display-list setup still links from assembly. The editor also incorporates 15 revised existing sources and the shared audio-channel header. Its export baseline compiles 2,519 translation units covering 2,665 code regions and 78 data regions at fingerprint `A448B537`. [Merged Decomp revision](https://github.com/rempred/OB64-Decomp/commit/fa42b5e8465332ffd9731acbfd37c3fbdf3791cc) · [Maintainer’s notes and attribution](https://github.com/rempred/OB64-Decomp/pull/3#issuecomment-7068054145)

| Editor feature | What the new code establishes |
| --- | --- |
| Hugo’s Report panel labels | The upper half of the content key selects one of four labelled images from the resident sheet. The drawing callback determines whether that key draws this label. The preview uses the original pixels, palette and placement for the applicable report panels. The separate category badges still use their own atlas. |
| Save Editor and scenario squads | The squad window draws the first member’s name and reads the tactic through four pointers. Both editors use the open US Rev 0 ROM’s tactic names. Save squads store choices 0–3 and scenario deployments store 1–4. Hovering a saved squad shows its tactic alongside its leader. |
| Cutscene environment colors | The preview executes the compiled `func_0029C404` for the twenty fade slots and reads back the RGB published by slot zero. Actor opacity uses its separate 28-slot rule. |
| Positioned cutscene effects | Both dispatchers retain the scheduler’s returned handle. The command editor names the selector and the three signed coordinates, in thousandths. The launcher forwards all three float words unchanged. The body of the selected effect still depends on the active overlay and scheduler. |
| Mission title images | The title drawer reads the palette after the last padded row and passes the image to the draw service at (0, 0). The existing mission title decoder and base-layer placement follow those rules. |

The [39-function inventory](accepted-c-20261121.tsv) links each new owner to its ROM range, available source and reviewed editor consumers. The expanded-army hooks retain their relocated storage. A fixed call address alone cannot identify the loaded overlay. To inspect these owners offline, run `--rom ROM --extract-sources NEW_FOLDER` and search `matching-c.tsv` for the symbol or ROM offset.

For the next intake, run `import-accepted-c.cjs --decomp CHECKOUT --state STATE --write`, then `generate-accepted-owners.cjs CHECKOUT STATE`. Use the exact published checkout and its sealed state file. The second command refreshes the complete ROM catalog, the eleven retail owners recompiled by individual patches, the effect-preview catalog, and the assembly and asset map used by the portable CLI. Packaging checks all five revisions. Regenerate affected patch sources with the generator named in each patch catalog and exercise their export paths.

## November 20 audio argument corrections

Decomp `b4278919` makes the gain and request arguments explicit in both matching sources.
The owner count stays at 2,611. The source-export fingerprint is `81B60388`.
Cutscenes executes the compiled gain wrapper and resident gain setters. Index 7 uses
the default channel. The other indices read the scene's channel table. The registered
request router forwards all 32 bits for a null channel outside mode 12. Its resident
callee submits the low 16 bits to the queue. A non-null registration keeps the full word.

A scene-entry RAM image supplies channel addresses, voice counts, deferred requests
and the volume envelope when its script takes control. In Project64, Paul’s
confrontation started with 18 voices on channel 0. The editor reproduced the fade
from 24,576 to 15,036 over 30 updates, issued controller 120 and reached scene release.
Playing that music requires advancing the resident sequencer and mixing its voices.
The sound-effect audition uses the corrected request router and renders stereo audio.

## November 20 contributor matches

Connor (GitHub `cosburn92`) contributed 926 matching-C targets from his
`vibe_ogre_decomp` project, bringing the editor’s total to **2,611 verified
targets** (2,576 pure C and 35 hybrid C). His matches helped the editor reproduce retail
cutscene input and actor selection, stereo sound panning, expanded-army
cleanup, the mission clock and mission reward handling.
[OB64-Decomp PR #1](https://github.com/rempred/OB64-Decomp/pull/1) ·
[Connor’s per-target provenance](https://github.com/rempred/OB64-Decomp/issues/2)

Decomp accepted the 926 pure-C owners between `43a49d01` and `7177de63`.
All 926 participate in ordinary ROM export. The complete library spans 2,480
producer sources.
The export compiler reproduced 2,626 code regions and 78 read-only regions.
An unedited US Rev 0 export reopened and compared byte for byte with the
original 40 MiB input in its native byte order.

| Editor behavior | What the matching C established or changed |
| --- | --- |
| Cutscene controller queries | Director command `0x57` returns the pressed buttons when the mask is zero. A nonzero mask succeeds when none of its buttons were pressed. The title script uses this distinction for A and B. Preview handles the normal controller path. The alternate native directional-input mode still needs an input source in preview. |
| Actor identity | Story cast and army roster selection call the same accepted `func_00045e5c` predicate for the five groups of interchangeable identities. |
| Sound preview | Mixed and solo voices read the current ROM’s 128-entry stereo pan table in opposite directions for left and right. This also respects an edited table. The cutscene player displays requests, controllers and volume changes. Playing inherited story music still needs the sequencer and mixer. |
| Expanded armies | The native reset clears enemy sources and flagged deployment rows. The expanded version now does both for its relocated army and preserves player records and unflagged rows. |
| Day and night duration | At retail settings export uses the exact accepted clock. Custom durations pace the native second and date helpers while keeping the saved seconds in 0–59. Previously a long day could exceed the six-bit save field. The earlier custom-clock format still reopens. |
| Mission rewards and expanded armies | The export ownership check follows the complete compiled settlement function, its switch tables, and the actual operand locations per build variant. This covers authored missions combined with custom Goth and expanded armies. |

The [initial per-function inventory](accepted-c-20261120.tsv) (updated with renamed `battle_*` symbols in [accepted-c-20261121.tsv](accepted-c-20261121.tsv)) gives each new owner’s
physical ROM location, export role, editor consumers and references. It
identifies 170 owners with a separate editor consumer and 756 used in the
exact game baseline with no separate consumer identified. Of the 926, 515
are eligible through a known preview instruction loader. That number overlaps
the other categories. The generator records actual instruction entry separately
for the bounded sound replays. A loaded range alone cannot establish which
branches executed.

To reproduce the inventory from an editor checkout, supply the matching
Decomp checkout and a local retail ROM. For an intake whose verified build
lives in a different worktree, pass the sealed schema-7 state file to the
source audit. The audit authenticates the build reports and the source and
dependency bytes in the chosen checkout.

```powershell
node native/tools/accepted-c-coverage.cjs --native native --decomp $decomp --base 43a49d01 --head 7177de63 --rom $rom --output $inventoryJson --table $inventoryTsv
node native/tools/audit-source-selection.cjs --decomp $decomp --state $verifiedState --require-whole-owners
```

The initial contributor intake used fingerprint `43DEDF47`. The audio argument
corrections above supersede the original gain prototype in that intake.

## November 18 Liedel text renderer

Decomp `e82db7aa` supplies the text renderer `func_0004fe04`, compact glyph
helper `func_0004f86c` and their shared declarations. The editor compiles
1,554 accepted sources and authenticates 1,776 ROM regions at verified
fingerprint `033E541F`.

Liedel's offer uses the ordinary renderer for the heart after “Please.”
The bytes are `87 6A` in primary archive 75, entry 7. Project64 returned
glyph 793, directory index 281, with an advance of 11 pixels. The compact
helper handles a separate encoded span. A single compact line sits four
pixels below the baseline origin. Two compact lines use the original top
and a second line seven pixels below it, with an encoded horizontal indent.
Dialogue and menu labels now use the same positioning rules. A wide space
advances the cursor without painting a glyph.

## November 18 graduation dialogue

At Decomp commit `88369c7c`, Director commands `0x10`, `0x06` and `0x05`
have accepted C for querying, resuming and closing a dialogue window. Their
shared header also supplies the declarations used by the Director dispatcher.
The source build uses verified fingerprint `0A7096D7`.

Query and resume pass the low byte of the operand to the dialogue overlay.
Close first searches 28 actor tracking slots. It frees the first entry whose
signed window ID equals the full operand, then passes the low byte to the
overlay to request closure. The frame can remain visible while that request
is pending. An authored spoken line waits for its window to disappear before
the scene moves on. See the [scene authoring guide](scene-authoring.md).

## November 18 story event entry

Decomp commit `ed57a210` supplies the world event dispatcher
(`func_00047dd8`), the event-context loader (`func_00048294`) and the
caller-selected entry routine (`func_00047ee0`). The editor export build
compiled 1,545 accepted producers and verified 1,766 code and data regions.

For a world-map arrival, the dispatcher selects the primary program. Area
Investigation selects the secondary program. With no active mission the
loader obtains rows 0 and 70. With a newly selected mission it stores that
row as active and loads it alongside row 65. In training, group 3 handles
encounters and group 4 handles defeats. Logic shows these triggers separately
and stops reading rule indices when the instructions begin.

Hugo's Report and the calendar use a different entry path. The caller selects
one pointer by index and the game restores the surrounding event context
after the call. Logic identifies what invokes each of row 67's six routines
from the current entry pointers. **Edit cutscene** on a town visit uses the
request instruction even when the return to gameplay shares its line.

Campaign and Logic find a battlefield's missions from the scenario assignment
in each current program. Editing a retail assignment or creating a mission
updates that lookup. Empty expansion slots are skipped.

Run `node native/tests/story-event-entry-mips.cjs <ROM>` from the editor
checkout to check 167 training continuations and the six indexed report
entries. Training runs the resident loader, encounter request and completion
wrapper using event resources decoded from the supplied ROM. The report
comparison stops at the interpreter boundary to verify selection and context
restoration.

## November 18 story request mapper

The editor imports `func_00046738`, its unsigned 16-bit declaration in
`game/story_event.h`, and the updated scheduler declaration from Decomp
`17cb2e9d`. The export build compiles the mapper and its switch table as part
of 1,542 accepted producers and verifies 1,763 code and data regions. Logic
runs that compiled code to identify the game operation and its subtype. The
three opening journeys share a request code and select different route maps.
The name-entry screen likewise uses a subtype to select the question it asks.

The operation picker shows 19 choices. Opening a project that uses another
encoding for “return to previous game mode” also shows its stored value. Under
“Next operation,” the exact transition token 1 finishes the event. Under a
request that resumes at the next step, operand 1 requests a cutscene. The
description tells the author when control returns. Cutscene decision outcomes
use the same Logic projection.

## November 18 cutscene services

The editor imports all 46 functions from Decomp `2447f1d5` under fingerprint
`8412D50E`. The ROM baseline now compiles 1,541 producers containing 1,672
accepted targets and 1,718 compiler-recorded functions. It verifies 1,685
code regions and 76 read-only data regions. An unchanged US Rev 0 export
matched the input, including byte order. The source-selection audit counts 34
existing extension hooks within accepted C, zero whole-owner assembly gaps
and zero unclassified assembly files.

| Editor consumer | What changed |
| --- | --- |
| Actor questions | The third operand selects the actor. The signed profile result uses the member's roster, gender and alignment, followed by story-art overrides. The roster-source question distinguishes a vacant slot, a persistent character and a deployed character. A visiting unit can come from Save. |
| Hugo's Report | Scene 0 uses its own panel creation, input, help and close handlers. A verified report RAM dump supplies player history, page data and names. The preview executes the original report handlers against an isolated copy. Project edits still control the Director script. |
| Chapter titles | Selectors 1073–1077 share one script. The chapter picker selects the artwork and preserves the original selector through the reveal. Desktop playback calls the accepted reveal initialization, progress query and pixel update routines. |
| Mission title | Selector 1078 uses the scenario and mission number from preview setup. The ROM supplies the crest layers, label, digits and scenario title. Different scenarios can share a title image. |
| Town briefings | The recorded Zemio visit below remains the reference for the visiting squad and both construction calls. The new actor profile and roster-source questions are separate from briefing actor construction. |

The retail report and the exported edit were exercised through the world map.
On the edited visit, word 14 displayed the authored help section. The Tips list
and both pages of **25. Critical Attacks** agreed with the preview. See the
[Cutscenes controls and limits](scene-authoring.md#visiting-units-hugos-report-and-titles).

## November 17 actor placement and briefing

The editor imports all 13 matching functions from Decomp `d66e1450`, verified
CURRENT `25FDAD0F`. The ROM baseline compiles 1,495 producers into 1,712
authenticated code and data blocks. Three existing callers have updated
declarations. When these callers change, regenerate the body-policy adaptations
with `node native/tools/generate-body-policy-c.cjs`, the story dispatcher with
`node native/tools/generate-scene-logic.cjs <normalized-z64-ROM>`, and review the
command descriptions in `game/director/grammar.json` against the updated dispatcher.
The body-policy adapters still emit the same instructions and tables as the
previous editor.

| Recovered source | What the editor can use |
| --- | --- |
| `2A98C4`, `29E218` | The scene preview now answers Director command 0x2B. It reads the body pose even for an ordinary actor. At the final frame followed by a jump and end, the actor stays busy until its timer drops below two. The ROM build includes the sequencer's exact 88-byte switch table. |
| `2A9364`, `2AB0F8`, `2ACFD8`, `2AD224` | The initializer and placement callers confirm that linked children resolve inherited arguments from their own records. The editor retains the private-pose mapping used by expanded projects. |
| `20D870`, `20C120`, `2AB574`, `2AD434`, `2AD574` | Art and owner come from separate character bytes. Paired-body classification uses the owner. Leader normalization and explicit member binding are different slot operations. The availability filter now covers one expanded-capacity hook. |
| `2B88C8`, `2B867C` | The Cutscene timeline shows command 0xC2 as **Start briefing actors**. Its fields edit the low halfwords and preserve the other bits. Preview scans the launch's first 20 actor rows. Each clone copies its predecessor after its immediate pose, shifts X by −8 and Z by +8, and uses the same auxiliary slot. |

For a briefing with active components, import playback inputs with the caller's
actor rows, slot state and `subordinateServices` outcomes for the reached
command and occurrence. A known empty result continues to the next command.
Missing outcomes, a failed allocation or an unavailable pose stop the preview
at that word. The displayed actors retain their state from before the command.
In-game construction can leave partial writes on a failure.

The [Zemio playback inputs](../tests/fixtures/zemio-briefing-inputs.json) reproduce
one observed US Rev 0 visit. Select **Hugo repeats the Southern Reaches briefing**
in Cutscenes, open **Stage → Playback details…** and choose
**Import playback inputs…**. Magnus takes slot 5 in pose 13 at both briefing
commands. Repeat and Yes return to the tactical explanation. End and Yes rebuild
the room for Hugo's farewell. The regression check is
`SceneWorkspaceTests::zemioBriefingVisit`. Each visiting unit has its own roster.
The [source-selection audit](source-selection-audit.md) records the export impact.

## November 1 complete matching library

The current importer includes accepted `PURE_C` and `HYBRID_C`, preserving both
source forms exactly. CURRENT04E67D51 supplies1604 accepted targets/1650 compiler
functions in1473 producers. Schema7 proof authentication remains mandatory.
After importing, regenerate both adoption manifests:

```powershell
node native/tools/generate-accepted-owners.cjs '../OB64 Decomp'
node native/tools/generate-effect-owners.cjs '../OB64 Decomp'
```

The normal native build compiles all accepted producers for the ROM baseline and
the selected effect producers for previews, verifying qualified code/data hashes.
Read-only table projection preserves retained data gaps. Exports reuse the full
C baseline without replacing modded regions; editable runtimes compile afresh.
The library's README and `rom-owners.json` describe active ROM use; older interest
entries marked merely imported describe historical portable-adaptation status.

## October 17 library intake

The full seven-wave library batch from Decomp `17e07534` is imported: 212 new
functions, with no previously imported function lost. The current manifest has
1,102 compiler-recorded functions from 1,057 PURE_C targets in 926 complete
producer files, plus 24 included source/header dependencies. Its acceptance
fingerprint is `171A02BF`. Six retired single-function files were replaced by
their complete upstream producers. Existing adaptation baselines are unchanged.

Graphics/math, audio, Controller Pak and system-service sources are available
for future consumers. This intake does not switch the renderer, add audio output,
or alter gameplay/export behavior. The native selection audit authenticates
1,057 PURE_C and 45 HYBRID_C targets / 995 source-and-header files and reports
zero catalogued whole-owner assembly gaps and zero unclassified assembly files.

The importer, audit and interest lookup share `tools/decomp-evidence.cjs`.
It supports report versions 5 and 6. Version 6 also authenticates each explicitly
named source-object proof, joins its source/class/dependencies to the fresh and
linked reports, verifies representation identities and exact physical owners,
and retains complete-producer membership and compiler provenance. It does not
run upstream tools or reproduce upstream matching acceptance.

`node --test native/tools/tests/decomp-evidence.test.cjs` exercises intake and
failure paths using synthetic evidence, including multiple functions/physical
owners, complete producers, changed reports/sources/headers/proofs, and safe
retirement of prior imports. It is also registered as CTest `decomp_intake`.
Real intake separately checks all imported file bytes against accepted hashes.
All 24 fixture checks, the registered CTest, the 19 new interest entries and the
real source-selection audit passed for this intake. Native application behavior
was not changed, so no application rebuild or emulator test was required.

Joe subsequently authorized preview adoption from this batch. Sine/cosine,
look-at, perspective and RPY rotation now have active portable consumers;
`game/accepted/graphics-imports.json` records their baselines independently of
the library. See [the graphics math architecture note](architecture.md) and the
per-function interest statuses; packed wrappers remain available references.

## Source selection and lookup

The [native source-selection audit](source-selection-audit.md) records the actual
export paths that still use assembly despite accepted C or matching hybrid C.
Run `node native/tools/audit-source-selection.cjs --decomp <checkout>` after an
intake; `--require-clean` fails when catalogued whole-owner gaps remain. This
checks executing source selection separately from bundled source availability.

The maintained [function list](../game/decomp-interest.json) maps upstream symbols
to concrete editor consumers, benefits, priorities and extensions to preserve.
It includes reconstructed behavior to replace, partial adaptations to finish,
already used source to keep current, and a smaller set of optional future uses.
It is a targeted starting list, not a requirement to port every game subsystem.
The complete accepted pure-C library is under `game/accepted/library/`, with
source/owner/dependency provenance in `game/accepted/library-imports.json`.
`--all` includes that library in the report; `--match` also searches functions
outside the targeted interest list. Unclassified consumers are explicitly named
as such. Library refreshes retain the older animation/gameplay adaptation baselines.
Complete accepted batches may also be retained as `imported` for future use.
That status means the original source and dependencies are bundled, with no
current executing consumer. It remains visible in `--ready` for later adaptation.

## Look up a new function or source file

From the editor repository root, use the read-only report command:

```powershell
node native/tools/decomp-interest.cjs --decomp '<path-to-OB64-Decomp>' --match combat_pose_metadata.c
node native/tools/decomp-interest.cjs --decomp '<path-to-OB64-Decomp>' --match func_00201798
node native/tools/decomp-interest.cjs --decomp '<path-to-OB64-Decomp>' --ready
node native/tools/decomp-interest.cjs --all --match func_00040f88
```

Omit `--match` for the full list. `--json` gives structured output; without
`--decomp`, the list is still available with matching status explicitly unchecked.
`--ready` lists matching pure-C functions whose current source and recorded headers
are available and whose listed consumer is reconstructed, partial or a candidate.
It means ready to assess for integration, not safe to copy directly into PC code.
`adapted` and `original` consumers remain visible in the full list. For sources
recorded in `game/accepted/animation-imports.json`, `gameplay-imports.json` or
`graphics-imports.json`, a newer verified source identity
is marked **upstream changed** and returns to `--ready`. `companion` marks an empty
helper retained with its coupled source, rather than a missing editor feature.
Imports with recorded dependencies also detect changes to included C and headers,
even when the producer's own file is unchanged. Functions inside a shared owner
are resolved through its verified compiler-function list. The JSON report names
the accepted owner and the bundled source file explicitly.

Matching status is read from Decomp's existing `build/current/state.json`,
`verification.json` and `fresh-compilation.json`. The active target registry
provides source names for work not yet present in the verified report. A target
is not classified as matching just because it appears in that registry. An exact
`HYBRID_C` result is displayed separately from matching pure C. Changed source or
headers are flagged; the last report's accepted version remains useful upstream.
Missing/changing reports produce an explicit error, not an empty ready list.

The command reads existing reports and, for version 6, only the hash-bound proof
files named by those reports. It does not run Decomp tools, import sources, rebuild anything, watch
for changes or maintain a second acceptance database. It does not compare older
portable adaptations semantically. Older adaptations without an import identity
still require comparing their documented revision when updating them.

## Integration order

1. **P1: animation, actors and resources.** Start with combat pose metadata and
   action selection. Then use newly matching cast, motion, layering, projection
   and image readers where they improve the corresponding editor behavior.
2. **P2: existing features.** Keep the already adapted Director/dialogue functions
   current; replace reconstructed promotion, Save and background behavior as the
   corresponding C becomes available.
3. **P3: useful expansion.** Assess Squad condition/lifecycle and Shop helpers for
   better behavior previews and source-built exports. These do not make full-game
   simulation or recreation of the game's entire menu renderer prerequisites.

## When incorporating a function

- Select the version identified by the existing matching record. Preserve its
  source and required headers/companion functions. A shared `.c` file can own
  several linked functions or tables; import the complete source context.
- Keep unchanged recovered source identifiable under `game/accepted/`, or beside
  an established adapter where that is already the convention. Record upstream
  source path, revision and verified source identity at the integration point.
- Compile portable adaptations into the engine for previews; compile ROM-side
  sources with the bundled N64 toolchain during user export. Make the intended
  consumer actually call the new implementation. Users never need Decomp.
- Preserve expanded tables, private animations, project compatibility and host
  bounds. Original matching source reproduces retail restrictions too. Document
  intentional differences rather than overwriting editor extensions.
- Reuse the affected workflow checks. For changed exports, check relevant
  allocation/references/checksum and reopening. For PC adaptations, compare the
  relevant behavior at the portability boundary. Explain any new test's concrete
  uncovered failure before adding it; do not repeat Decomp's matching process.
- Update `editorUse`, per-function `symbolUses` and preservation notes when
  integration lands. Use a per-function override for partially adopted groups. Matching
  status stays upstream, and successful integration is separate from matching.

The function list's evidence comes from the named editor source comments and
consumers. Squad W3 and Shop entries additionally use their accepted wave records
in Decomp (`5490bb78` and `46525af8`). Candidate benefit is a proposed editor use,
not proof that an entire game function is already implemented or needed.

## Refresh the complete library

`node native/tools/import-accepted-c.cjs --decomp <checkout>` validates the
passing snapshot and all source dependencies without writing. Add `--write` to
refresh the bundled library and its manifest. It rejects unsupported evidence
versions and changed source identities; it never runs a Decomp build. Existing
adaptation baselines and third-party notices remain intact.
Refreshes remove a retired file only when the previous library manifest names it
and its bytes still match that manifest; local edits cause refusal before writing.
Unlisted historical/support files are preserved.

Use the passing `build/current/state.json`, `verification.json` and
`fresh-compilation.json` together. Select every exact `PURE_C` owner, join its
compiler-recorded function names, and retain each complete producer source plus
all recorded included C/header dependencies. Verify current file identities
against that report before copying; an unfinished newer source is not a replacement
for the accepted version. Preserve relative paths, original bytes, and required
third-party source/notices. Record the source revision and acceptance identity in
`library-imports.json`; inspect and commit the resulting source changes. Do not
replace active adaptation baselines merely because a library file is newer.
