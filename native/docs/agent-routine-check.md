# Compare routine behavior with `routine.check`

`routine.check` executes the same explicit test cases against the clean source ROM and either an in-memory project build (`"useProjectBuild": true`) or an exported ROM (`"candidateRom": "path.v64"`). It runs inside the CLI's deterministic 8 MiB MIPS III + COP1 FPU interpreter (`EffectMachine`) without modifying either ROM or the project.

Run `LordlyCaliber-cli.exe --schema-op routine.check` for the full JSON schema.

---

## Candidate addresses after a shiftable build

With `useProjectBuild: true`, the checker keeps the in-memory `LinkedLayout` from the export pipeline. For `candidateRom: "test.v64"` it looks for `test.v64.layout.json` beside the ROM. Supply `candidateLayout: "layouts/test.json"` to select a different file. Every loaded sidecar must match the normalized ROM SHA-256 and packaged catalog fingerprint and pass descriptor, symbol and relocation readback. An external ROM for a project with enabled shifts requires a sidecar. Re-export the project if the file is missing or stale.

Use the same named entry for both images. Compare `entryAddress` with `candidateEntryAddress` and inspect each run's watchpoint hits. A function can move inside an unchanged overlay descriptor or a direct DMA slab. The checker maps the linked scope's actual ROM payload, executable text, data and zero-filled writable BSS. It resolves fixture watchpoints, stubs and stop addresses from retail addresses for each image. A bounded comparison covers only the cases and context you supply.

## Key capabilities

1. **In-memory project builds (`useProjectBuild: true`):** Test `patch.put` edits (including multi-part C owners and `"allocation": "expansionPak"` modules) immediately without writing a temporary ROM to disk first.
2. **Universal `entry` & `mappings` (`owner` or `symbol`):**
   - Pass `{"symbol": "battle_set_result_phase"}` or `{"owner": "func_0022F580"}` for accepted C owners (automatically mounting both `.text` and `.rodata` switch jump tables!) **and** unmatched US Rev 0 ASM routines from `rom-index.json`.
   - Or pass explicit `{"offset": "0x...", "address": "0x80...", "size": 64}` (normalized `.z64` ROM offset + runtime KSEG0 RAM address).
3. **One-line overlay & Expansion Pak mounting (`placements`):**
   - Pass `"placements": ["cold-boot-loader-00040e80", "resource-loader-00213b10", "expansionPak"]` to mount entire named ROM placements from `rom-index.json`, `"expansionPak"` (`0x80500000+` payload + writable `.bss`), or `"classRuntime"` (relocated permanent class data anchored at top of 4 MiB, or `0x80243db0+` on legacy exports).
   - Compatible mappings from `entry`, `mappings` and `placements` are coalesced. Declare writable runtime memory separately.
4. **Full MIPS III single & double FPU support:**
   - COP1 instructions (`lwc1`, `swc1`, `ldc1`, `sdc1`, `mfc1`, `mtc1`, `bc1f`/`bc1t`/`bc1fl`/`bc1tl`, single/double `add`/`sub`/`mul`/`div`/`sqrt`/`abs`/`mov`/`neg`/`trunc.w`/`cvt.s`/`cvt.d`/`c.eq`/`c.lt`/`c.le`) are enabled by default! (Pass `"strictIntegerOnly": true` only if you want FPU opcodes rejected.)
   - Initialize FPRs per case with `"floatRegisters": {"f12": 1.5, "f14": "0x3f800000"}`.
   - Observe float outputs with `{"name": "result", "register": "f0"}` (or `"type": "f64"` for even pairs, or memory `"type": "f32" | "f64"`).
   - Callee-saved registers (`s0..s7`, `gp`, `sp`, `fp`, and `f20..f31`) are automatically verified on full routine return.
5. **Stubbing callees inside mounted placements (`stubs`):**
   - Explicit `stubs` (`[{"address": "0x801e14c0", "name": "rng", "registers": {"v0": 3}, "floatRegisters": {"f0": 1.0}}]`) intercept execution at `pc == address` **even when that callee lies inside a mounted read-only ROM placement**, recording overridden addresses in `stubbedMountedAddresses`.
   - Pass `"allowStubDifferences": true` on a case when your patched candidate intentionally calls different helpers than retail.
6. **Prefix testing (`stopAddress`) & mid-routine `watchpoints`:**
   - Set `stopAddress` globally or per case to a nonzero, word-aligned address. The case value overrides the global value. Both runs must reach that PC. If either run returns first or never reaches it, the comparison reports `passed: false` and `conclusive: false`. Check each run's `stoppedAtAddress` and the case failures.
   - Pass `"watchpoints": [{"address": "0x801d2040", "name": "loopBody", "registers": ["a0", "v0", "f0"]}]` to capture register snapshots mid-execution in `watchpointHits`.
7. **Return-register (`v0`) & intentional writable-memory differences:**
   - The integer return register `v0` is built in. The name `v0` is reserved and cannot be shadowed by an `observe` entry, even one that reads memory or another register. Use `"allowDifferences":["v0"]` with `"expectOriginal":{"v0":0}` and `"expectCandidate":{"v0":1}` for an intentional change from 0 to 1.
   - An explicit alias such as `{"name":"damage","register":"v0"}` reports the register under `damage`. Use the alias in expectations and allowed differences. The report omits the duplicate default observation.
   - To approve an intentional difference in a writable memory region, supply **both** `"allowMemoryDifferences": [{"address": "0x...", "size": N}]` **and** a covering typed memory entry in `"observe"` (e.g., `{"name": "clamped", "address": "0x...", "type": "u8"}`) that is also listed in `"allowDifferences"`, `"expectOriginal"`, and `"expectCandidate"`.

---

## Example of a battle phase change

The retail routine loads the scene pointer from `0x801ce8bc`. This case points it at `0x80020000`, sets the phase timer to 25 and requests phase 4. Both images must write phase 4 at offset `0x6044` and clear the timer at offset `0x6048`.

```json
[
  {
    "op": "routine.check",
    "useProjectBuild": true,
    "entry": {"symbol": "battle_set_result_phase"},
    "cases": [{
      "name": "start-phase-four",
      "registers": {"a0": 4},
      "memory": [
        {"address": "0x801ce8bc", "hex": "80020000"},
        {"address": "0x80026044", "hex": "0000000000000019", "writable": true}
      ],
      "observe": [
        {"name": "phase", "address": "0x80026044", "type": "u8"},
        {"name": "timer", "address": "0x80026048", "type": "u32"}
      ],
      "expectOriginal": {"phase": 4, "timer": 0},
      "expectCandidate": {"phase": 4, "timer": 0}
    }]
  }
]
```

Check both `conclusive: true` and `passed: true`. Follow isolated routine checks with a playtest of the exported ROM.
