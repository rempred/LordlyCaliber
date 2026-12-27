# Choosing a game-code extension & N64 memory architecture

When a user asks for a mechanic that goes beyond the structured table/domain operations (`records`, `attacks`, `promotions`, `rules`, `scenarios`, `events`, etc.), choose the cleanest code-modification strategy based on **scope, mutable-state needs, and 4 MiB vs. 8 MiB console target**.

Run `{"op": "extension.options", "details": true}` at any time to inspect the active build modules, exact N64 RAM map, remaining Expansion Pak bytes, and cartridge ROM headroom without modifying the project.

---

## Decision tree: how to modify game code

1. **Structured domain op exists?**
   Always use the structured op (`attack.set`, `promotion.set`, `rules.set`, `consumable.effect.set`, `scenario.set`, `event.set`, etc.) so binary descriptors and save/UI invariants stay synchronized.
2. **Fits inside an existing retail function (`4 MiB` compatible)?**
   - **Named KMC member.** A translation unit (TU) may define several functions. Resolve the member with `symbol`, then use its canonical name or legacy `ownerSymbol` alias in `patch.owner` or `patch.target`. For example, `calendar_increment_day` and `func_000424bc` select the same member. Check `owner.matchedTarget.ranges` and compile just that function with its declarations. `patch.check` tests the verified member extent and any supported switch table. Sibling functions keep their original bytes. Excluded IDO producers are available for inspection.
   - **Targeted ASM replacement:**
     `{"op": "patch.put", "patch": {"id": "...", "offset": "0x002152FC", "address": "0x801D202C", "size": 32, "autoExpectedSha256": true, "padWithNop": true, "language": "asm", "source": "..."}}`
3. **Does a KMC edit need more room on 4 MiB RAM?**
   Query `scopes` with `includeProducers: true`. Use `owner` plus `shiftable: true` for a listed body when the declaration stays the same. Use `unit` for the entire C file when changing helpers, declarations or data together. Both require the original file's `expectedSourceSha256`. Check `patch.check` for active conflicts, moved callers and overlay placement. Separate slab, successor and heap limits still apply. A larger cartridge payload alone cannot expand a DMA slab.
4. **Modifying an active editor-managed C feature module (`4 MiB` compatible)?**
   Inspect `{"op": "extension.options", "residency": "permanent", "details": true}` and replace the module via `"module"` + `"expectedSourceSha256"`, preserving all `preserveEntries`.
5. **Need large new C functions, new lookup tables, or persistent mutable structs/arrays (`8 MiB` Expansion Pak)?**
   Use **`"allocation": "expansionPak"`** (`0x80500000..0x807DFFFF`) for your C/ASM module and state. A named replacement installs an entry jump. For a standalone helper, supply a separate call site or hook.

---

## Ogre Battle 64 N64 RAM map (`0x80000000..0x807FFFFF`)

| KSEG0 RAM range | Lifetime & residency | Contents & modding rules |
| --- | --- | --- |
| `0x80000000..0x8006FFFF` | Permanent (OS / boot) | Exception vectors, OS threads, audio/PI DMA queues |
| `0x80070000..0x80190F10` | **Permanent (`4 MiB` base)** | Resident kernel (`0x80070000..0x800A9FFF`) + cold-boot segment (`ROM 0x40E80..0x66E10` → `RAM 0x8016AF80..0x80190F10`) |
| `0x80190F10..0x801BA70F` | **Permanent (`4 MiB` BSS)** | Live campaign state: roster `g_player_character_records`, player squads `g_squad_records`, Legions `g_legion_records`, enemy squads `g_scenario_character_records` |
| `0x801BA710..0x80243DAF` | **Mutually exclusive overlays** | Army Organization (`descriptor 07`), Shop, Battle (`resource-loader-00213b10`), Tactical Map (`descriptor 10`), Cutscenes |
| `0x80243DB0..0x803FFFFF` | **Main Heap** + top-of-RAM permanent data | Contiguous dynamic Arena 0 (`0x80243DB0..arenaCeiling`, or `0x801BA710..arenaCeiling` during `ovl_15`), optional 4 MiB shiftable overflow slice stacked immediately below permanent class data, and relocated class/item/attack/save/movement payload flush at top of 4 MiB (`lc_class_data_start..0x80400000`) |
| `0x80400000..0x804FFFFF` | **Reserved (`8 MiB` editor tools)** | Built-in optional tools: Chaos Counter (`0x80420000`), High Attack (`0x80440000`), Anim Override (`0x80460000`), Luck/Align/Reserve XP (`0x80480000..0x804CFFFF`) |
| `0x80500000..0x807DFFFF` | **Permanent (`8 MiB` User Expansion Pak)** | **`2,949,120` bytes (`2.8125 MiB`)** for `"allocation": "expansionPak"` user C/ASM `.text`, `.rodata`, `.data`, and `.bss` |
| `0x807E0000..0x807FFFFF` | Reserved (`routine.check` stack) | Kept clear of user allocations so isolated `routine.check` fixtures never collide with Expansion Pak state |

### Critical N64 overlay & hardware rules

- **4 MiB vs. 8 MiB tradeoff:** Retail Ogre Battle 64 runs in 4 MiB RDRAM (`0x80000000..0x803FFFFF`). Any project with an enabled `"allocation": "expansionPak"` patch (or built-in Expansion Pak tool) requires **8 MiB RDRAM (Expansion Pak)** enabled in Project64 / Ares / CEN64 / flashcart settings. `--build-plan` and `changes` flag `requiresExpansionPak: true` automatically.
- **Overlay call direction:**
  - Any overlay (`Battle`, `Tactical Map`, `Army`, `Shop`) **can freely `jal` or `j` into `0x80500000..0x807DFFFF`** because Expansion Pak modules stay permanently resident after cold boot.
  - Code in `0x80500000..0x807DFFFF` **can always call permanent kernel/boot symbols (`0x80070000..0x80190F10`) and read/write permanent globals (`0x80190F10..0x801BA70F`)**, and may call an overlay function **only when invoked from a hook inside that same active overlay**. Never call a Battle overlay function from a Tactical Map hook!
- **Cold-boot vs. mid-game savestates:** `lc_boot_classes` DMAs `LC06UEXT` (`z64 0x27C5B00`), zeroes `.bss`, and invalidates I/D-cache once at **cold boot** before the first heap initialization. Always test new Expansion Pak builds from **cold boot + `.sra` battery save** (`playtest.seed`), never by loading an old pre-patch emulator savestate (which overwrites RDRAM).

---

## Worked example: Expansion Pak C module + in-place hook

Every non-static C function, global variable, and `.globl` assembly label in an enabled `"allocation": "expansionPak"` patch is **automatically exported into `bindings`** for all subsequent Expansion Pak modules and in-place C/ASM hooks!

```json
[
  {
    "op": "patch.put",
    "patch": {
      "id": "legion_support_ext",
      "allocation": "expansionPak",
      "language": "c",
      "source": "typedef unsigned char u8;\ntypedef unsigned int u32;\n\nconst u8 k_tier_bonus[4] = {0, 5, 10, 15};\nu8 g_squad_charge_stacks[32];\n\nint compute_custom_charge_bonus(int squad_index, int tier) {\n    if (squad_index < 0 || squad_index >= 32) return 0;\n    if (g_squad_charge_stacks[squad_index] < 3)\n        g_squad_charge_stacks[squad_index] += 1;\n    return (int)k_tier_bonus[tier & 3] + (int)g_squad_charge_stacks[squad_index] * 2;\n}\n"
    }
  },
  {
    "op": "patch.check",
    "id": "legion_support_ext"
  }
]
```

Then hook a retail instruction site with an in-place ASM trampoline (preserving caller-saved registers if needed and supplying the explicit delay slot):

```json
[
  {
    "op": "patch.put",
    "patch": {
      "id": "hook_charge_bonus",
      "language": "asm",
      "offset": "0x002152FC",
      "address": "0x801D202C",
      "size": 8,
      "autoExpectedSha256": true,
      "source": "j compute_custom_charge_bonus\nnop\n"
    }
  }
]
```

Verify both together in memory before exporting using `routine.check` with `"useProjectBuild": true` and `"placements": ["resource-loader-00213b10", "expansionPak"]`!
