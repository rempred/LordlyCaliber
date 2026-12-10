[Game systems index](game-systems.md)

# Saves and Playtesting

Reference for `.sra` battery saves, army RAM records, `save.inspect`, `save.edit`, `playtest.seed`, and cold-boot verification in *Ogre Battle 64* (US Rev 0).

## Save File Formats & Expanded Bit Widths

- **Supported input formats (`SaveDocument::open`):**
  - Battery SRAM (`.sra`, `.SaveRAM`, 32-bit word-swapped N64 SRAM with multiple save slots).
  - Raw army/RAM dumps (`.ram`) and Project64 savestates (`.pj` / `.zip` / `rzip`).
- **Vanilla vs Expanded Save Codec:**
  - Vanilla retail saves pack character class IDs and equipment indices into fixed retail bit widths (165 classes `0..164`, 278 items `0..277`).
  - When a project adds custom classes (`>= 165`) or expanded equipment, export automatically installs the editor's save codec (`game/classes/save-format.c`, `game/classes/save-compression.c`, `game/classes/save-image.c`; see [export-contracts.md](export-contracts.md)).
  - Always generate playtest saves against the **exported** ROM (or pass the active `--project`) so `SaveDocument` encodes the matching class/equipment table sizes.

## Inspecting Saves and Building Test Armies

1. **Inspect any save or start a fresh test army:**
   ```json
   [
     {"op": "save.inspect", "newArmy": true, "includeCharacters": true, "includeInventory": true},
     {"op": "save.inspect", "file": "existing.sra", "slot": 0, "includeFields": true}
   ]
   ```
   Returns valid save slots, characters, squads (`units`), Legions, reserve Soldiers, equipment/consumable counts, and game globals (Goth, Chaos Frame, calendar).
2. **Author a playtest army in one batch (`save.edit`):**
   - Pass `"newArmy": true` (or `"file": "donor.sra"` / `"slot": 0`), an ordered `"edits"` array, and `"outputFile": "army.sra"`.
   - `save.edit` writes a standalone save file directly and does **not** mutate `project.json` (no `--save-project` flag required).
   - Supported `"action"` values inside `"edits"`:
     - Characters: `createCharacter` (`classId`, `level?`, `name?`, `seed?`), `removeCharacter` (`id`), `setCharacter` (`id`, `values`).
     - Squads & Soldiers: `createSquad` / `createUnit` (`recruitClassId`, `level?`, `name?`, `cell?`, or `leader`), `disbandSquad` (`squad`), `setReserveSoldiers` (`count`, `groupMaxHp?`), `addSoldierGroup` (`squad`, `cell`, `autoSupply?`), `fromReserve` (`member`, `squad`, `cell`), `toReserve` (`squad`, `member`), `setSquad` (`squad`, `leader?`, `cells?[5]`, `unity?`, `tactic?`), `setSquadSupplies` (`squad`, `supplies`: up to 10 item IDs).
     - Legions: `createLegion` (`commanderSquad`), `joinLegion` (`legion`, `squad`), `detachLegionSquad` (`legion`, `squad`), `disbandLegion` (`legion`).
     - Raw tables: `setTableValue` (`table`: `"game" | "characters" | "units" | "squads" | "legions" | "equipment" | "consumables"`, `row`, `values`).
   - Example:
     ```json
     [
       {
         "op": "save.edit",
         "newArmy": true,
         "outputFile": "custom_army.sra",
         "edits": [
           {"action": "createSquad", "recruitClassId": 6, "name": "Colin", "level": 18, "cell": 4},
           {"action": "setTableValue", "table": "game", "row": 0, "values": {"goth": 50000}},
           {"action": "setTableValue", "table": "equipment", "row": 1, "values": {"owned": 5}}
         ]
       }
     ]
     ```

## Seeding a Playable Mission (`missions` + `playtest.seed`)

1. List mission targets available in the ROM with `{"op": "missions"}` (returns choice indices and names).
2. Combine your donor army with any mission using `playtest.seed`:
   ```json
   [
     {
       "op": "playtest.seed",
       "mission": "Tenne",
       "saveFile": "custom_army.sra",
       "outputSave": "tenne_playtest.sra"
     }
   ]
   ```
   - Use `"mission"` (name substring) or `"choice"` (integer index from `missions`).
   - Pass `"mergeSlot2": true` to preserve an existing second slot when merging.
   - Pass `"project64Exe"` (only while Project64 is **closed**) to install the seeded `.sra` directly into Project64's Save folder with an automatic backup.

## Cold-Boot Verification Rules

- **Prefer cold boot + seeded `.sra` over savestates:** Savestates snapshot RDRAM (including already-loaded resident tables and overlays) and can hide ROM patches or crash when struct layouts change.
- **Verify exported ROMs cleanly:** Export to a separate test ROM path, boot from power-on into your seeded `.sra`, and test the actual game screen (shop menu, battle card, class change, cutscene, or scenario map).
- **Keep clean inputs read-only:** Never overwrite the master retail `.v64` ROM or edit an already-exported ROM as the next input.

## Modder reference

- **CLI operations:** `missions`, `mission.seed`, `save.inspect`, `save.edit`, `playtest.seed`, `campaign.setup` / `campaign.setup.set`.
- **Native source & adapters:** `editor/native/engine/save_document.h`, `editor/native/engine/save_runtime.cpp`, `game/classes/save-format.c`, `game/classes/save-compression.c`, `game/classes/save-image.c`.
- **Related guides:** [export-contracts.md](export-contracts.md), [campaign-world-map.md](campaign-world-map.md), [agent-workflows.md](agent-workflows.md).
