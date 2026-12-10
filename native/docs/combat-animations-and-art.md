[Game systems index](game-systems.md)

# Combat Animations, Sprites, and Art

Reference for universal combat motion selectors (`0..39`), body/weapon animation layers, sprite and portrait imports, icons, and headless battle effect verification in *Ogre Battle 64* (US Rev 0).

## Universal Combat Motion Selectors (`0..39`)

Every combat class uses a shared 40-slot motion table for non-attack states. Run `{"op": "combat.motions"}` for the full catalog and `{"op": "combat.assignments", "classId": 8, "side": "player"}` to inspect which sequences a class plays (pass `"alternate": true` where applicable).

| Motion ID(s) | Combat state |
|---|---|
| `0`, `1..4` | Idle (`0`) and Idle variations (`1..4`) |
| `5`, `11`, `12` | Advance (`5`), Return (`11`, `12`) |
| `8`, `36` | Battle-end poses |
| `17`, `18` | Hit / recoil (`17`) and Recover from hit (`18`) |
| `21`, `22` | Guard (`21`) and Recover from guard (`22`) |
| `23`, `24` | Dodge (`23`) and Recover from dodge (`24`) |
| `25`, `26` | Special hit (`25`) and Recover from special hit (`26`) |
| `29` | Death |
| `32`, `33` | Paralysis (`32`, `33`) |
| `34`, `35` | Sleep (`34`, `35`) |
| `38`, `39` | Petrification (`38`, `39`) |

## Editing Combat Animations (`combat.*`)

- **Body-only replacement (`combat.replace`):** Replace a motion (`motion: 0..39`) or an attack (`attack: <id>`, optional `blocked: true`) with PNG frames or a ZIP of frames. Supports `fps`, `anchor: [x, y]`, `loop`, and `dither`.
  ```json
  [
    {
      "op": "combat.replace",
      "classId": 8,
      "side": "player",
      "motion": 17,
      "files": ["hit_0.png", "hit_1.png"],
      "fps": 12,
      "loop": false
    }
  ]
  ```
- **Copy animations between classes (`combat.copy`):** Copy any motion or attack sequence from `sourceClassId` / `sourceSide` (`sourceMotion` or `sourceAttack`, `sourceBlocked`) onto `classId` / `side` without re-importing PNGs.
- **Weapon overlays (`combat.weaponLayers`):** Author separate `body` and item-keyed `weapons` tracks (`items: [75]`, `files: [...]`, optional `behind: true` to draw behind the body) for a class motion or attack.
- **Sequence loop control (`combat.loop` / `combat.loop.set`):** Inspect or change whether a private sequence loops or holds on its final frame (`sequence` index comes from `combat.assignments`).

## Portraits, Icons, Army Sprites, and Sprite Library

- **Export existing ROM art (`artwork.export`):** Supports `"kind"`: `"portrait"`, `"icon"`, `"army"`, `"categoryIcon"`, `"campaignBackground"`, `"campaignIcon"`, `"campaignMapPreview"`, and `"battlefieldPreview"`. Write to `"file": "out.png"` or receive base64 PNG data.
- **Import replacement art (`artwork.import`):** Supports `"portrait"`, `"icon"`, `"army"`, `"categoryIcon"`, `"campaignBackground"`, and `"campaignIcon"`.
  - Pass `"file"` or `"base64"`, plus `"restore": true` to revert to vanilla.
  - Useful options: `"dither"`, `"reduceColors"` (portraits), `"existingPalette"` / `"alphaThreshold"` (icons), `"isolateClass": true` (gives a class its own private army sprite copy instead of editing a shared sprite), and `"assignFamily"` (category icons).
- **Reusable Sprite Library (`sprites`, `sprite.import`, `sprite.export`):** Manage project-local named sprites (`anchor: [x, y]`) shared by cutscenes, attack visuals, and animations.
- **Quick icon & consumable-use reads:** `{"op": "icon", "table": "items", "id": 1}` and `{"op": "use.animation", "id": 1}`.

## Attack Visuals, Banners, and Headless `effect.check`

- **Verify attack effects headlessly (`effect.check`):**
  ```json
  [
    {"op": "effect.check", "attack": 55, "sourceClass": 6, "targetClass": 2, "targetCount": 1, "maxFrames": 180}
  ]
  ```
  Runs `EffectPlayer` without opening the UI to confirm frame count, completion, and rendering sanity for retail or overridden effects (`animationOverrides` domain).
- **Attack captions & banners:** Controlled via `attack.set` (`name`, `sharedName`, `restoreCaption`, `effect`, `playback`).
- **Cross-ROM project imports:** If an `.lcproject` created on another ROM is imported onto a different source ROM, `animationRoutes` still import while incompatible `combatArtwork`, `animationSequences`, and `animationOverrides` are skipped cleanly with explicit warnings rather than failing the whole import.

## Modder reference

- **CLI operations:** `combat.motions`, `combat.assignments`, `combat.loop`, `combat.loop.set`, `combat.replace`, `combat.copy`, `combat.weaponLayers`, `artwork.export`, `artwork.import`, `sprites`, `sprite.import`, `sprite.export`, `icon`, `use.animation`, `effect.check`, `domain` / `domain.set` (`animationRoutes`, `animationSequences`, `animationOverrides`, `combatArtwork`, `armyArtwork`, `avatarArtwork`, `categoryIcons`, `iconArtwork`).
- **Related guides:** [class-category-icons.md](class-category-icons.md), [audio-and-sound.md](audio-and-sound.md), [campaign-world-map.md](campaign-world-map.md).
