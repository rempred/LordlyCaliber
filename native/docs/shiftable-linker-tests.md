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
