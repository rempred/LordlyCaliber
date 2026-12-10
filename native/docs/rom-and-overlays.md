[Game systems index](game-systems.md)

# ROM Layout, Overlays, and Memory Map

Reference for `.v64`/`.z64` byte order, overlay RAM deltas and coexistence, compressed containers (LHA/LZSS), Expansion Pak vs cart-tail allocations, and direct ROM CLI operations in *Ogre Battle 64* (US Rev 0).

## Byte Order & Address-Space Discipline

- **`.v64` vs `.z64`:** Master US Rev 0 ROMs use `.v64` byte order (each 16-bit pair swapped relative to big-endian `.z64`). Every ROM offset in docs, `bytes`, `rom.map`, `symbol`, and `patch.put` uses **normalized `.z64` order**. Export restores `.v64`/`.z64` order and updates the CIC-6102 CRC automatically.
- **Always name the address space:** Never subtract `0x8006FC00` from an overlay RAM address to guess a ROM offset. Always resolve via `{"op": "symbol", "address": "0x80......"}` or `{"op": "extension.options", "details": true}`.

## Verified RAM Deltas & Overlay Residency

OB64 loads mode-specific overlays via a 19-descriptor / 11-group table (`z64 0x000387C0..0x00038B2C`, zero-fill helper `0x80093380`). Only one mode overlay group occupies shared overlay VRAM at a time:

| Region / Overlay | z64 ROM range | RAM delta / placement | Coexistence note |
|---|---|---|---|
| Early boot & descriptor tables | `< 0x0002F000` (and `0x387C0..0x38B2C`) | `RAM = ROM + 0x8006FC00` | Always resident |
| Resident library & master tables | `0x00040E80..` (tables `0x5DAD8+`, `0x62310+`) | `RAM = ROM + 0x8012A100` | Always resident |
| World map overlay | `0x00079730..0x00087200` | `0x8019A7A0..0x801A8270` (`+0x80121070`) | World map mode only |
| Army Management overlay | `0x000BB000+` | `+0x801135A0` | Army menu mode only |
| Scenario / Stage overlay (desc. 7) | `0x00100000+` | `+0x800AB8C0` | Stage map mode only |
| Shop overlay | `0x001977E0..` | `+0x8007D7A0` | Shop screen only |
| Battle overlay (desc. 10) | `0x00209774..0x213A3F` / `0x213E30..0x239FFF` | `+0x7FFBCB70` / `+0x7FFBCD30` | Battle mode only |

- **Coexistence rule:** Code in one mode overlay (such as Battle) must **not** call into a non-resident mode overlay (such as Army or Scenario). Shared logic belongs in resident space or an `expansionPak` module.

## Compressed Containers, Cart-Tail, and Expansion Pak

- **LHA archives:** Store multi-member game assets (`shopcsv.bin`, `ktenmain`, scenario `ESET`/`SCINCSV`, etc.); discover with `{"op": "assets"}` and inspect members with `{"op": "asset", "name": "..."}` or `"offset"`.
- **LZSS resources:** Store compressed text banks, sprites, maps, and descriptors (relative keys are offset from resource base `z64 0x00594280`); inspect with `{"op": "lzss", "offset": "..."}`.
- **Cart-tail ROM space (`0x2800000..0x4000000`):** Used by `patch.put` (`allocation: "romTail"`) and relocated editor banks (such as `LCACTX01` action descriptions). Supports automatic pointer repointing (`"repoint"` with `"rom32"`, `"resourceKey"`, `"luiAddiu"`, or `"luiOri"`).
- **Expansion Pak (`8 MiB` RAM, `0x80500000..0x807DFFFF`):** Provides `2.81 MiB` of persistent RAM for multi-function C/ASM modules, `.rodata`, `.data`, and `.bss`, DMA-loaded once at cold boot by `LC06UEXT` (`z64 0x027C5B00`). Use `"allocation": "expansionPak"` in `patch.put` / `patch.check`. See [agent-extension-selection.md](agent-extension-selection.md).

## Direct ROM Toolbox (`bytes`, `lzss`, `asset`, `rom.map`, `rom.diff`)

1. **Inspect raw bytes or decode structured rows:**
   ```json
   [
     {"op": "bytes", "offset": "0x00062310", "size": 96, "stride": 32, "schema": [{"name": "equipType", "type": "u8", "offset": 0}, {"name": "price", "type": "u16", "offset": 4}]},
     {"op": "rom.map", "filter": "free", "minFreeBytes": 256},
     {"op": "rom.diff", "maxSpans": 40}
   ]
   ```
   - `bytes`, `lzss`, and `asset` all accept `stride` + `schema` (`u8`, `s8`, `u16`, `s16`, `u32`, `s32`, `f32`, `ptr`, `hex`, `ascii`, `shiftjis`) and `"source": "rom" | "staged"`.
   - `rom.map` (`filter: "all" | "free" | "lha" | "owned"`) reports every active `ExportPlan` ownership span and free gap so patches never collide.
2. **Write byte-aligned or container-repacked patches (`patch.check` -> `patch.put`):**
   - Raw hex or structured data writes: `"language": "hex"` or `"data"` with `"autoExpectedSha256": true`.
   - Container repacking: pass `"container": "lha"` or `"lzss"` and let export repack, verify bounds, and update checksums automatically.

## Modder reference

- **CLI operations:** `bytes`, `lzss`, `assets`, `asset`, `rom.map`, `rom.diff`, `extension.options`, `symbol`, `xrefs`, `region`, `patch.check`, `patch.put`, `routine.check`.
- **Related guides:** [agent-extension-selection.md](agent-extension-selection.md), [agent-game-code.md](agent-game-code.md), [export-contracts.md](export-contracts.md), [agent-research-workbook.md](agent-research-workbook.md).
