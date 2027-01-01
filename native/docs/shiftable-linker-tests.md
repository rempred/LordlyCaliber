# Shiftable linker test recipe

Use the private US Rev 0 ROM and the pinned Lordly Caliber N64 tools. Set
`LORDLY_TEST_ROM` and `LORDLY_N64_TOOLCHAIN` before running CTest
`native_shiftable_linker`. Candidates stay in memory.

| Inputs and path | Expected observation | Observed on US Rev 0 |
| --- | --- | --- |
| Bundled KMC pipeline and authenticated compiler assembly | Identical allocated sections, symbols and REL records | 595 exact pairs, including 256 COMMON symbols |
| No edits and forced overlay link | Exact normalized retail digest and a real GNU link on force | Retail SHA-256 starts with 571E8339. Forced ovl_00 produced linked symbols and relocation words |
| Knight HP in row 5 | Only HP changes outside CRC | One byte changed from 95 to 125 |
| Shorter class movement query | Front attack moves to 8016DBE4 with all external references updated | All four pinned words matched, 50 external words changed in 13 scopes and the three literal checks passed |
| Overlay growth and existing payload | New payload follows existing data | ovl_00 starts at 02800020 after a 17-byte append |
| Larger ovl_08 and smaller ovl_09 | Displace the successor without overlapping the scenario slab | Both descriptors changed and the reservation meets the new start |
| Removed callback, changed COMMON size or alignment, fixed callers | Reject stale callers and unsafe storage | All rejected with the input image intact |
| Tutorial slab, title heap, arena gap, feature ROM and RAM conflicts | Reject each unsafe layout before publishing writes | All rejected. The expanded arena also accepted a six-pool layout |
| Exact 64 MiB, one byte over, altered descriptors and linked words | Accept the limit and reject overflow and readback drift | The boundary held and all ten descriptor word mutations failed validation |
| Cold, warm and disabled cache | Identical ROM and serialized layout | All three matched |

Run `node native/tools/verify-raw-object-parity.cjs --decomp <checkout>` for
the independent compiler gate. These are binary, link and allocation checks.
They do not exercise gameplay or the later project patch interface.

## Project integration checks (Wave 7.3)

Use the same ROM and tools for `native_agent_cli` and `native_agent_routine_check`. The routine tests exercise bounded calls on US Rev 0. Gameplay is outside their scope.

| Input and path | Expected result | Observed |
| --- | --- | --- |
| Execute every operation example including scopes | Registry, published contracts and recursive response checks agree for 106 operations | 106 of 106 examples and all 37 paged responses passed without skips |
| Supply a whole producer and a class stat edit | Preflight, export, sidecar and reopened stat agree | The shifted overlay and edited class 1 strength survived a shared export and reopen |
| Grow one authenticated body, run a moved sibling in memory and from disk | Candidate PC follows linked symbol and returns expected result | Both runs hit func_00067570 at 80198480 instead of 801982D0 and returned 48 |
| Stale digest, duplicate, mixed targets, abandoned slot and corrupt sidecar | Each fails closed, distinct bodies compose | Rejected all conflicts including a composed descriptor change. The two bodies linked in either order |
| Select each shiftable mode in Code Patches | Target text distinguishes producer and owner | Both labels matched in the offscreen dialog |
| Shorten the resident movement query and call the front attack query | The candidate uses the new address within the same DMA slab | The watchpoint moved from 8016DC2C to 8016DBE4 and the Knight attack ID matched |
| Combine Expansion Pak, overlay growth and ROM tail data | Each allocation follows the previous payload | The overlay followed the extension at 02804630. The four tail bytes followed the overlay |
| Stop one instruction into func_00067570, then stub its entry and write 42 to BSS | The stop and stub follow the symbol and both images have writable BSS | CLI probes stopped at 801982D4 and 80198484. Both observed 42 |

## Stock 4 MiB regression checks (v0.8.6)

| Case | Expected result | Observation |
| --- | --- | --- |
| Pristine US Rev 0 and modified reward loaders | Identical pristine bytes. Modified map and results panels read one palette and tile. | Pristine CLI export matched all bytes. Both MIPS loaders passed IDs 0, 1, 113, 285, 286 and allocation failure. |
| Scaling alone, duplicated captions and damaged records | v8 without artwork, v9 with shared ROM records. Reject invalid slots or payloads. | Scaling alone emitted v8. GWC used 68 records for 96 captions. Corrupt data and a bad slot were rejected. Both cleanup paths released all 16 slots. |
| Character and squad use, native and custom visuals | Each plan applies once. Clean native selection skips DMA. Aligned and unaligned buffers match. | All 18 consumable tests passed, including both target modes and aligned and unaligned artwork. |
| No spill, BSS and code overflow | Reserve whole 4 KiB pages only as needed. Stock exports leave at least 1,424 KiB. | Empty and BSS-only cases passed. GWC reserved 196 KiB for overflow and left 1,512,016 bytes in Arena 0. |
| Stock GWC with all fixes, then ROM-only re-export | Unmasked reopen and identical normalized ROM and layout. | All 88 fixes were enabled. Normalized ROMs, layouts and manifests matched on the second export with no bypass warnings. |
| Mylesia treasure on stock GWC | Unfixed fault at 0x8007A2B0. Fixed grant once, verify icon, close, free and interact again on both installed sizes. | Ares v148 faulted at 0x8007A2B0 on the old export. With a largest free block of 79,248 bytes, both fixed runs granted one Crosier, matched the 768-byte icon, freed its block and reopened the menu. |

Both installed memory sizes passed all seven full GWC battle cases, including the Cutscene 14 handoff. The controlled Heal case uses Knights because GWC Phalanxes can inflict paralysis with Bash.
