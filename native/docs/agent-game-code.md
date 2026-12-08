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
- **Full source snapshot (`--extract-sources`):** Run `LordlyCaliber-cli --rom game.v64 --extract-sources "OB64 Sources"` when you want all 4,152+ matching C files (4,283 accepted targets), annotated `.s` files, `matching-c.tsv`, `regions.tsv`, `callees.tsv`, and `assets.tsv` extracted to disk for local `rg` searches.

---

## 2. Authoring C & MIPS assembly patches

Choose the right patch mode for your change (see [agent-extension-selection.md](agent-extension-selection.md) for the full N64 RAM map). Both named C owners and `expansionPak` C modules can `#include` the bundled shared domain headers under `game/` (including `game/character_record.h`, `game/class_entry.h`, `game/equipment_data.h`, `game/map_unit.h`, `game/army_records.h`, `game/battle_clash.h`, and `game/army_org.h`):

| Mode | Patch fields | Best for |
| --- | --- | --- |
| **Named C owner (1-part or multi-part `.rodata`)** | `id`, `owner`, `language: "c"`, `source` | Editing any single-target accepted C function—including large functions with `.rodata` `switch` jump tables (`func_0022F580`, `func_0021EBBC`) while staying 4 MiB compatible |
| **Explicit ROM/RAM slice** | `id`, `offset`, `address`, `size`, `autoExpectedSha256: true`, `language: "asm"` (optional `padWithNop: true`), `source` | Small in-place instruction edits, branch tweaks, or 2-word `jal`/`j` hooks into Expansion Pak C functions |
| **Expansion Pak C/ASM module (`0x80500000+`)** | `id`, `allocation: "expansionPak"`, `language: "c"` or `"asm"`, `source` (optional `bindings`, `headers`) | Complex new C logic, helper libraries, `.rodata` lookup tables, `.data` globals, and `.bss` arrays (requires 8 MiB Expansion Pak) |
| **Managed feature module** | `id`, `module`, `expectedSourceSha256`, `language: "c"`, `source` | Customizing an active editor-rebuilt runtime module discovered via `extension.options` |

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
