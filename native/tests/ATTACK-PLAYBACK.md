# Attack playback regression harness

`AttackDataTests::playbackPipeline` exports a fresh US Rev 0 ROM with two new
attack IDs and High Attack enabled, verifies reopening, then runs
`attack-playback-mips.cjs`. The ROM and compiler are private local inputs;
neither belongs in Git.

Run the Qt test with `LORDLY_TEST_ROM` pointing at the read-only master and
`LORDLY_N64_TOOLCHAIN` pointing at the authenticated compiler directory:

```powershell
./native/build/Release/engine_suite_tests.exe attack_data_tests playbackPipeline
```

The test prints the candidate path under the parent `Test ROMs` directory.
For a longer deterministic run against that candidate (keep its ELF files):

```powershell
$env:LORDLY_PLAYBACK_CASES = '2048'
$env:LORDLY_PLAYBACK_SEED = '7319'
node native/tests/attack-playback-mips.cjs '<candidate ROM path>'
```

Each run writes `attack-playback-report.json` beside the candidate. Save a
failure object, its `minimized` configuration, or any configuration as JSON
and pass that file as the third argument to replay it. The first failure of
each error category is minimized by removing options while retaining that
failure. This is a useful smaller reproduction, not a proof of global minimality.
Each call and the playback loop have instruction/tick limits. Seeds and counts
are explicit; generated tests are reproducible rather than nondeterministic CI.

## What executes

- Newly exported generic, melee, ranged, alternate, combined and Pedra producers.
- Native command insertion and variable-length packet ordering.
- Native impact consumption and its real damage/status presentation writers.
- Exported playback, absolute-time seeking and completion barriers.
- Normal and real High Attack relocated buffer layouts.
- A following healing action in the same stream, so late insertion cannot
  silently discard the next action.

The harness varies targeting, side, strike count (through 18), hit/miss,
immunity, HP boundaries, incoming power, added status/chance/condition,
drain/recoil/basis/percentage, and early/late contact times. It checks final HP
and ailment flags against calculation, packet boundaries, native result queues,
finite completion and stack balance. Existing attack tests separately check
target eligibility, formulas, names, class assignment, project persistence,
export/reopen, checksum, expanded armies and rendered repeated effects.

Configurations alter the exported attack/settings tables in **test RAM**;
they do not edit the source ROM. The Qt fixture independently verifies the
exported table's persistence and newly allocated IDs.

## Controlled services and limits

Actors use the native record layout, but roster discovery and input scores,
hit chances and immunity are fixtures. Artwork metadata and pose completion
are finite controlled services; effect dispatch schedules explicit contacts
and visual completion. Graphics, audio, battle AI, caches and the full console
are not emulated. Native HP/status writers, impact callbacks and clock services
are deliberately not mocked. Floating-point support is the existing finite
COP1 test interpreter, not full FCSR/exception emulation.

This catches calculation/playback disagreement and reproducible queue/clock
stalls. Passing does not prove every retail effect emits the right contacts,
or that a class uses the desired sprite pose in Project64. Those require the
separate effect tests and focused gameplay checks. In particular, the reported
Vampire Take a Peek/Abyss combination needs the exact edited configuration for
a visual reproduction; effect artwork and class body movement are independent.

## Attack presentation and composition checks (Wave 4.4A)

| Input and entry point | Expected result | Observed |
| --- | --- | --- |
| Change only the custom cells of a resolved attack, then select a repeated strike slot | Sample formation reports occupied slots, eligible cells and visual placement. Changes invalidate the preview and contacts follow the chosen slot. | Passed. Cells 1 and 9 rendered differently. Repeated strikes moved all six contacts to slot 9 and switched sides with the caster. |
| Paint two banners in a shared name group. Rename from Attacks and Names & Descriptions | Preview shows the new lettering before commit. Keep retains each pixel, Generate replaces it, Cancel leaves the project unchanged. The count follows the scope. | Passed. Both entry points reported two painted banners for a shared rename and preserved their individual bytes. Independent generation affected one banner. |
| Open Attack Presentation at 1280 × 720 and edit source, movement, sound and timing | One visible stage and one draft. Undo, Apply, Cancel and both sound warnings work across tabs. | Passed. All four tabs fit. Apply added one project undo step. The standalone cue layout also passed at 804 × 537. A simulated mixed sound result showed both warnings. |
| Change a class attack and count, then undo. Try a deleted attack and a custom spell array as donors | Assignments round trip. Only eligible attacks appear for each operation. | Passed. Delegate edits changed the expected class bytes. Undo restored them. The picker checks excluded both ineligible IDs. |
| Import short and long sequences, reorder pieces and move coincident endpoints | Live resource totals follow edits. Extend, Trim and Cancel have distinct outcomes. Selection follows the piece ID and a single marker explains both endpoints. | Passed. A 40-tick import at tick 80 extended 90 ticks to 120 or trimmed playback to 10. Cancel preserved the draft. Reordering retained the ID. |
| Replace edited visuals from all three paths and create an attack in Effect Library | Keep audio and delay, clear native edits, preserve independent IDs and project undo. | Passed. Direct composition, presentation and library assignment kept delay and audio. Creation and undo restored the expected project states. |
| Export renamed and new attack fixtures with animation on and off, including repeated, shared and separate playback | Existing ROM tests check names, captions, damage or status and finite playback where covered by the harness above. | Passed. The harness checked 18 caption selections and completed 34 playback cases, including a shared column strike, petrification, sleep and healing. |

Run the Release binaries with a private US Rev 0 copy in a temporary folder.
Set `LORDLY_TEST_ROM`, `LORDLY_N64_TOOLCHAIN`, `LORDLY_EFFECT_RAM` (drawing
capture), `LORDLY_SETTINGS_DIR` and `LORDLY_AUDIO_TEST_OUTPUT`. Create
`Test ROMs` beside the copy and `native/build` below the test working
directory for the screenshot assertions. Use `QT_QPA_PLATFORM=offscreen`.

The Wave 4.4A checks use `engine_suite_tests` with `attack_data_tests` and
`effect_raster_tests`, then `ui_suite_tests` with `audio_cues_tests`,
`agent_cli_tests` and the following `ui_tests` cases.

```text
attackSampleFormationAndPresentation attackPaintedBannerRenamePolicy
effectComposerBudgetAndOverflow attackEffectEligibility attackEffectWorkflow
attackWorkspaceEditing attackMissingOptionsEditing attackRepeatedStrikes
attackPatternSwitching attackNativeRuleDisplay sharedAttackPlayback
animationPlaybackTransport fullEffectSequenceExport composedVisualReplacement
composedAttackCreationUndo composedAttackCreationLimits composedEffectWorkflow
effectLibraryArtworkWorkflow retailEffectAppearanceWorkflow
effectComposerMultiPieceGuidesAndAlign
attackAnimationNavigation attackAnimationOverrides highAttackToolsEditing
statusEffectRules consumableEffectEditing attackCaptionRenameAndExport
attackCaptionWorkflow nineTabShellAndInlineAttackPresentation
editorGuardrailsAndCustomAttackDescriptions sceneRoomComposition
sceneSpriteComposition
mixedArtworkRoundTrip namesTextSynchronization
navigateMenuQuickSwitcherAndCollapsibleCatalog
```
