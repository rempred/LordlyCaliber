[Game systems index](game-systems.md)

# Names, Personal Names, and Text Banks

Reference for all five description text banks (`text` / `text.set`), safe custom class and custom attack text routing, control markers, short display names (`rename`), and random recruit name pools (`personalNames`, `nameTables`) in *Ogre Battle 64* (US Rev 0).

## The Five Description Text Banks (`text` / `text.set`)

Query `{"op": "text"}` with no arguments to list all five banks, or pass `"bank"` (plus optional `"query"` / `"page"`) to browse entries:

| Bank ID | Retail count | Retail LZSS z64 offset | Safe CLI selector & expansion notes |
|---|---:|---:|---|
| `classes` | `225` | `0x2378854` | Pass `classId` (`1..164` retail, `165+` custom). **Never** write raw `bank: "classes"` indices `165..224`: those hold retail UI strings! Custom classes (`>= 165`) map automatically to entries `225+` with bank relocation (`ClassTextPlacement`). |
| `actions` | `159` (`0..158`) | `0x237AA42` | Pass `attackId` (`1..254`). **Relocatable and expandable up to 255 entries (`0..254`)** via `LCACTX01` (`ActionTextPlacement`, updating 4 ROM refs across `0x55B28` and `0x66D4C`) so custom attacks (`159..254`) display in-game help text on status cards. |
| `items` | `278` | `0x2374310` | Pass `bank: "items"` + `id` (`1..277` retail, `278+` custom; auto-relocated on expansion). |
| `consumables` | `50` | `0x237744A` | Pass `bank: "consumables"` + `id`. |
| `locations` | `48` | `0x237CB4A` | Pass `locationNode` (`1..40`, mapped to record `locationNode - 1`; directory word `0x66D78`). |

```json
[
  {"op": "text.set", "classId": 165, "text": "Armored vanguard wielding solar spears."},
  {"op": "text.set", "attackId": 159, "text": "Radiant thrust dealing Virtue damage."},
  {"op": "text.set", "locationNode": 1, "text": "Quiet harbor town on the southern coast."}
]
```

## Text Encoding, Control Markers, and Limits

- **Character set & line limit:** Printable ASCII (`32..126`), up to **4 lines** per description (`\n` encodes as `0x81 0x97`; paged 3-4 line descriptions wrap pairs in `0x0E ... 0x10 0x30 ... 0x0F`).
- **Supported inline markers:**
  - `{REF:10}` (displays as `Physical` in `actions`) and `{REF:2800..2822}` / `{HELP:2800..2822}` (in-game help cross-references, encoded as `0x81 0x96` + digits).
  - `{CTRL:876A}` (special icon/control pair `0x87 0x6A`), `{BYTE:XX}` (single raw byte), and `{SJIS:XXXX}` (explicit Shift-JIS bytes).
- **Buffer checks:** `TextBank::validateRuntimeSize()` enforces runtime decoded buffer ceilings automatically before export.

## Short Display Names (`rename`) and ROM Name Pools

- **Structured renaming (`rename`):** Changes display names cleanly across `classes`, `items`, `consumables`, `attacks`, `movementTypes`, `weaponTypes`, `personalNames`, `categoryIcons`, `campaignIcons`, `campaignNodes`, `towns`, `shops`, `scenes`, `storyFlags`, and `sprites`.
  - Example: `{"op": "rename", "kind": "classes", "id": 6, "name": "Vanguard"}`.
  - For attack captions, `attack.set` also exposes `name`, `sharedName`, and `restoreCaption`.
- **Verified retail name pools (z64 ROM, resident pointer delta `+0x8012A100`):**
  - Combat action name map: `0x00060980..0x00061360` (`158` pointer records for IDs `1..158`).
  - Equipment names: `0x000613B0..0x0006230C` (`277` entries for IDs `1..0x115`).
  - Consumable name map: master table `0x000645CC` (`45` records for IDs `0..44`).
  - Class display strings: `0x00065DBC..0x00066278` (`106` distinct strings selected by class pointer).
  - Mission and location names: `0x00085960..0x00085C64` (`40` entries; formatted strings use `0x0E` start, `0x0F` end, `0x10 <style>` line break).

## Personal Names and Random Name Tables

- **`personalNames` domain (`domain` / `domain.set`):** Edits named-character pools used by custom and story characters (`game/classes/personal-names.c`, also supports `rename` with `kind: "personalNames"`).
- **`nameTables` domain (`domain` / `domain.set`):** Edits random recruit name pools drawn when hiring new characters or generating test armies via `SaveDocument::randomCharacterName`.

## Modder reference

- **CLI operations:** `text`, `text.set`, `rename`, `attack.set` (`name`, `sharedName`, `restoreCaption`), `domain` / `domain.set` (`personalNames`, `nameTables`), `dialogues` / `dialogue.set`.
- **Native source & adapters:** `editor/native/engine/text.cpp`, `editor/native/engine/action_text.h`, `editor/native/engine/class_text.h`, `editor/native/engine/location_text.h`, `game/classes/personal-names.c`.
- **Related guides:** [dialogue-runtime.md](dialogue-runtime.md), [export-contracts.md](export-contracts.md), [campaign-world-map.md](campaign-world-map.md).
