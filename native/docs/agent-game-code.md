# Finding and changing game code in the portable editor

Start with your US Rev 0 ROM and `LordlyCaliber-cli.exe`. Arguments to `--commands` are JSON arrays `[...]` of operations. `--guide`, `--systems`, `--system TOPIC`, `--capabilities`, and `--schema-op <operation>` work without a ROM.

---

## 1. Symbol-first code & RAM discovery (no workspace extraction required)

You can trace functions, read C/ASM sources, search literal struct offsets, and inspect cross-references directly in `--read-batch`:

```json
[
  {"op": "search", "query": "legion", "limit": 10},
  {"op": "symbol", "name": "battle_count_legion_support_soldiers"},
  {"op": "symbol", "address": "0x801efaa0"},
  {"op": "read", "symbol": "battle_count_legion_support_soldiers", "startLine": 1, "endLine": 90},
  {"op": "read", "symbol": "battle_set_result_phase", "startLine": 1, "endLine": 60},
  {"op": "find", "query": "0x82e", "scope": "c", "limit": 30},
  {"op": "xrefs", "address": "0x801969b8", "size": 110},
  {"op": "assembly", "symbol": "battle_set_result_phase", "count": 20},
  {"op": "region", "offset": "0x002152FC"}
]
```

- **`read` by `symbol`:** Resolves to the accepted C file in `rom-owners.json` when one exists (`sourceKind: "c"`), or automatically disassembles the physical `asm/original/rev0/*.s` region (`sourceKind: "asm"`). Both semantic function names (such as `battle_count_legion_support_soldiers`) and legacy `func_XXXXXXXX` owner aliases work in `symbol`, `read`, `assembly`, `patch.put` (`owner`), and `routine.check`. Supports `line`/`count` and `startLine`/`endLine`.
- **`find` without `path`:** Searches literal substrings (such as struct offsets `0x82e` or `+ 24`) across `"scope": "c"`, `"reference"`, `"sources"`, `"asm"`, or `"all"` without punctuation tokenization loss.
- **`assembly` without `address`:** Accepts `{"op": "assembly", "symbol": "battle_set_result_phase", "count": 16}` or `{"op": "assembly", "offset": "0x002152FC", "count": 16}`, inferring the overlay RAM address from `rom-index.json` when unambiguous.
- **`xrefs` with auto-inferred `space: "ram"`:** Passing `"address": "0x801969b8"` automatically infers `"space": "ram"` for KSEG0/KSEG1 RDRAM (`0x80000000..0x807fffff`) and reports `incomingCalls`, `incomingDataAccesses` (`%hi/%lo` reads/writes), `incomingDataPointers` (jump/callback tables), `outgoingCalls`, and overlay `coexistence`.

### Extracting the US Rev 0 catalog

Run `LordlyCaliber-cli --rom game.v64 --extract-sources "OB64 Sources"` with a new destination folder. Select a different library with `--library PATH` or `Client(cli, rom, library=path).extract_sources(destination)`. Extraction checks the selected library's indexes and authenticates **1,241 source and header files**. A missing or changed input fails extraction. The catalog covers **4,792 targets** from **868 producers**. These include 844 KMC producers and 24 IDO producers excluded from named patching. IDO code is still indexed and authenticated.

Use `source-workspace.json` to check the library revision, normalized ROM digest, 868 matching C units, 373 included files and the changed part count. `matching-c.tsv` identifies the specific member for each placed part. Use `regions.tsv`, `callees.tsv`, `assets.tsv` and the annotated assembly under `asm/original/rev0` to trace those parts back to the ROM.

---

## 2. Authoring C & MIPS assembly patches

Choose the right patch mode for your change (see [agent-extension-selection.md](agent-extension-selection.md) for the full N64 RAM map). Both named C owners and `expansionPak` C modules can `#include` the bundled shared domain headers under `game/` (including `game/character_record.h`, `game/class_entry.h`, `game/equipment_data.h`, `game/map_unit.h`, `game/army_records.h`, `game/battle_clash.h`, and `game/army_org.h`):

| Mode | Patch fields | Best for |
| --- | --- | --- |
| **Named KMC function** | `id`, `owner` or `target`, `language: "c"`, `source` | A verified function in a single-function or multi-function translation unit (TU), including supported switch tables in `.rodata` |
| **Explicit ROM/RAM slice** | `id`, `offset`, `address`, `size`, `autoExpectedSha256: true`, `language: "asm"` (optional `padWithNop: true`), `source` | Small in-place instruction edits, branch tweaks, or 2-word `jal`/`j` hooks into Expansion Pak C functions |
| **Expansion Pak C/ASM module (`0x80500000+`)** | `id`, `allocation: "expansionPak"`, `language: "c"` or `"asm"`, `source` (optional `bindings`, `headers`) | Complex new C logic, helper libraries, `.rodata` lookup tables, `.data` globals, and `.bss` arrays (requires 8 MiB Expansion Pak) |
| **Managed feature module** | `id`, `module`, `expectedSourceSha256`, `language: "c"`, `source` | Customizing an active editor-rebuilt runtime module discovered via `extension.options` |

### Replacing one function in a shared C file

1. Resolve `{"op":"symbol","name":"func_000424bc"}`. The canonical member is `calendar_increment_day`. Its legacy `ownerSymbol` alias and its canonical name select the same function in `patch.owner` or `patch.target`.
2. Inspect `owner.matchedTarget.ranges`. For `symbol`, use `romOffset`, `ramAddress` and `size`. The corresponding `owners` ranges use `start`, `address` and `size`. The first element of `owner.parts` can belong to a sibling. Check every range when a member spans several parts.
3. Supply just the replacement function under its canonical C name, plus needed declarations and includes. Use `patch.check` to verify the member's baseline digest, capacity, bindings and fit before `patch.put`. An in-place replacement preserves sibling functions. A named `expansionPak` replacement installs its own entry jump. Check the exported instructions and the untouched sibling ranges.
4. For a working two-function example, run `agent-patch-example.py --cli CLI --rom ROM --destination NEW_FOLDER`. It finds the roster import within a shared TU, checks both patches, compares the disabled baseline and tests five cases on the exported predicate. A watchpoint counts 100 predicate calls on retail and 50 on the patched no-match path. Both callers must return 1.

### Assembler conveniences & safety guards

- **Direct RAM jumps/calls (`j 0x80......` / `jal 0x80......`):** Handwritten ASM patches can jump or call explicit word-aligned KSEG0 RAM addresses (`jal 0x801e14c0`, `j 0x801d25c8`) as well as bound symbol names (`jal my_ext_fn`). Unaligned or non-RDRAM numeric targets (such as accidentally writing a ROM offset instead of a RAM address) are rejected immediately, and a post-link guard blocks accidental `0x08000000` / `0x0c000000` encodings.
- **Out-of-slice PC-relative branches (`bne $v0, $zero, 0x801ec514`):** Branch instructions whose target is an explicit `0x80......` RAM address are automatically converted to exact PC-relative offsets from the patch's `address`, so sub-function slice patches can branch cleanly to unmodified labels outside the slice!
- **Delay slots & tail padding:** Assembly runs with `.set noreorder` (`--vr4300mul-off`); always write explicit branch/jump delay-slot instructions. By default, a shorter replacement preserves trailing retail bytes (`tailPolicy: "preserve"`); pass `"padWithNop": true` when replacing an entire block so trailing words are zero-filled (`nop`).
- **Baseline digests:** `patch.check` always computes and returns `baselineSha256` even if `expectedSha256` is omitted, and `patch.put` accepts `"autoExpectedSha256": true` to record the clean source ROM slice's SHA-256 automatically.

---

## 3. Preflight, simulation, & playtest verification

1. **Compile & fit preflight (`patch.check`):** Checks compilation, symbol resolution (including auto-exported `expansionPak` C symbols), section fit, and annotated disassembly without mutating the project.
2. **Instruction & FPU execution check (`routine.check`):** Pass `"useProjectBuild": true`, `"entry": {"symbol": "..."}`, and `"placements": [..., "expansionPak"]` to execute original vs. patched MIPS III integer **and** single/double FPU code on deterministic test cases (`stopAddress`, `watchpoints`, and `stubs` over mounted callees supported). See [agent-routine-check.md](agent-routine-check.md).
3. **Domain simulators (`scene.check`, `effect.check`, `route.check`):** Headlessly step edited cutscenes (`ScenePlayback`), battle visual effects (`EffectPlayer`), and squad movement/routes (`RoutePreview`).
4. **Stage a playtest `.sra` (`save.edit` + `playtest.seed`):** Build a test save containing the exact classes, Soldier groups, items, and Legions your mod affects, seed it directly to a target mission `.sra`, and cold-boot test the exported ROM!
