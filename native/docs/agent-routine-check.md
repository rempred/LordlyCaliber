# Compare routine behavior with `routine.check`

`routine.check` executes the same explicit test cases against the clean source ROM and either an in-memory project build (`"useProjectBuild": true`) or an exported ROM (`"candidateRom": "path.v64"`). It runs inside the CLI's deterministic 8 MiB MIPS III + COP1 FPU interpreter (`EffectMachine`) without modifying either ROM or the project.

Run `LordlyCaliber-cli.exe --schema-op routine.check` for the full JSON schema.

---

## Key capabilities

1. **In-memory project builds (`useProjectBuild: true`):** Test `patch.put` edits (including multi-part C owners and `"allocation": "expansionPak"` modules) immediately without writing a temporary ROM to disk first.
2. **Universal `entry` & `mappings` (`owner` or `symbol`):**
   - Pass `{"symbol": "battle_set_result_phase"}` or `{"owner": "func_0022F580"}` for accepted C owners (automatically mounting both `.text` and `.rodata` switch jump tables!) **and** unmatched US Rev 0 ASM routines from `rom-index.json`.
   - Or pass explicit `{"offset": "0x...", "address": "0x80...", "size": 64}` (normalized `.z64` ROM offset + runtime KSEG0 RAM address).
3. **One-line overlay & Expansion Pak mounting (`placements`):**
   - Pass `"placements": ["cold-boot-loader-00040e80", "resource-loader-00213b10", "expansionPak"]` to mount entire named ROM placements from `rom-index.json`, `"expansionPak"` (`0x80500000+` payload + writable `.bss`), or `"classRuntime"` (`0x80243db0+` relocated class data).
   - Overlaps between `entry`, `mappings`, and `placements` are coalesced automatically—never causing `Overlapping fixture regions` errors.
4. **Full MIPS III single & double FPU support:**
   - COP1 instructions (`lwc1`, `swc1`, `ldc1`, `sdc1`, `mfc1`, `mtc1`, `bc1f`/`bc1t`/`bc1fl`/`bc1tl`, single/double `add`/`sub`/`mul`/`div`/`sqrt`/`abs`/`mov`/`neg`/`trunc.w`/`cvt.s`/`cvt.d`/`c.eq`/`c.lt`/`c.le`) are enabled by default! (Pass `"strictIntegerOnly": true` only if you want FPU opcodes rejected.)
   - Initialize FPRs per case with `"floatRegisters": {"f12": 1.5, "f14": "0x3f800000"}`.
   - Observe float outputs with `{"name": "result", "register": "f0"}` (or `"type": "f64"` for even pairs, or memory `"type": "f32" | "f64"`).
   - Callee-saved registers (`s0..s7`, `gp`, `sp`, `fp`, and `f20..f31`) are automatically verified on full routine return.
5. **Stubbing callees inside mounted placements (`stubs`):**
   - Explicit `stubs` (`[{"address": "0x801e14c0", "name": "rng", "registers": {"v0": 3}, "floatRegisters": {"f0": 1.0}}]`) intercept execution at `pc == address` **even when that callee lies inside a mounted read-only ROM placement**, recording overridden addresses in `stubbedMountedAddresses`.
   - Pass `"allowStubDifferences": true` on a case when your patched candidate intentionally calls different helpers than retail.
6. **Prefix testing (`stopAddress`) & mid-routine `watchpoints`:**
   - Pass `"stopAddress": "0x801efc54"` (top-level or per-case) to stop execution cleanly via `callUntil` when `pc` reaches a target branch/join point—ideal for testing the prefix of a huge orchestrator without mocking every downstream subsystem!
   - Pass `"watchpoints": [{"address": "0x801d2040", "name": "loopBody", "registers": ["a0", "v0", "f0"]}]` to capture register snapshots mid-execution in `watchpointHits`.
7. **Return-register (`v0`) & intentional writable-memory differences:**
   - `v0` is observed automatically **unless** you explicitly declare an `observe` entry targeting integer register `v0` (e.g., `{"name": "damage", "register": "v0"}`), so aliasing `v0` never creates a duplicate `"v0"` observation.
   - To approve an intentional difference in a writable memory region, supply **both** `"allowMemoryDifferences": [{"address": "0x...", "size": N}]` **and** a covering typed memory entry in `"observe"` (e.g., `{"name": "clamped", "address": "0x...", "type": "u8"}`) that is also listed in `"allowDifferences"`, `"expectOriginal"`, and `"expectCandidate"`.

---

## Example: verifying an FPU + Expansion Pak routine in memory

```json
[
  {
    "op": "routine.check",
    "useProjectBuild": true,
    "entry": {"symbol": "battle_set_result_phase"},
    "placements": ["resource-loader-00213b10", "expansionPak"],
    "stubs": [
      {"address": "0x8009c7cc", "name": "rand", "registers": {"v0": 0}}
    ],
    "cases": [
      {
        "name": "centurion-leader-check",
        "registers": {"a0": "0x80020000"},
        "memory": [
          {"address": "0x80020000", "size": 256, "writable": true}
        ],
        "observe": [
          {"name": "outWord", "address": "0x80020000", "type": "u32"}
        ],
        "allowStubDifferences": true
      }
    ]
  }
]
```

Always check both `"conclusive": true` and `"passed": true`, and follow isolated `routine.check` passes with a real exported-ROM playtest (`save.edit` + `playtest.seed`).
