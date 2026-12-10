[Game systems index](game-systems.md)

# Campaign World Map and New Campaign Setup

Reference for the 40-node world map (`campaign.map` / `campaign.map.set`), custom roads and icons, and New Campaign initialization (`campaign.setup` / `campaign.setup.set`) in *Ogre Battle 64* (US Rev 0).

## World Map Architecture (40 Nodes & Roads)

- **Background artwork:** `512x320` CI8 image loaded from `z64 0x02325F76` (relative resource key `0x01D91CF6`; first 512 decoded bytes are the RGBA5551 palette). Replaceable at equal dimensions via `artwork.import` (`kind: "campaignBackground"`).
- **40 physical nodes (`1..40`):** Stored at `z64 0x864A0`. Eight retail slots have no default position or connecting road (`5, 10, 13, 15, 19, 29, 32, 40`) and can be populated when authoring custom maps.
- **World overlay residency:** Loaded by `z64 0x514EC` from `z64 0x79730..0x87200` to `RAM 0x8019A7A0..0x801A8270` (within descriptor 1's `0x801F1510` reservation).
- **Roads, dots, and story reveal flags:**
  - Retail stores 40 road endpoint pairs (`z64 0x858E4`) and 7 ordered `s16` dot coordinates per road (`z64 0x86040`), plus a 31x5 adjacency table (`z64 0x85820`, max 4 neighbors).
  - Live road visibility flags occupy 40 bits at `RAM 0x80196A81`, immediately followed by location states at `RAM 0x80196A86`.
  - Authored road networks export with `game/campaign/roads.c`: recreated original endpoint pairs preserve their original story road flag, while newly added roads open automatically once both endpoint nodes have a nonzero state and are not capped at 4 neighbors per node.
- **Location icons (Flag / Castle / Custom CI4):** Marker resource `0x01DD2486` supplies `16x16` CI4 Flag and Castle frames (retail selects Castle for 10 node IDs at `z64 0x871A8`). Editor Campaign descriptors assign icons independently for all 40 nodes without a 10-Castle cap.

## Editing the Campaign Map (`campaign.map` / `campaign.map.set`)

All node IDs (`1..40`) and road IDs (`1..totalRoads`) are **1-based**:

1. **Inspect current nodes, roads, icons, and descriptions:**
   - `{"op": "campaign.map"}`
   - Render a preview PNG with `{"op": "artwork.export", "kind": "campaignMapPreview", "file": "map.png"}`.
2. **Edit nodes and roads (`campaign.map.set`):**
   - Update one or many nodes: `node` or `nodes` (`id`, `name`, `x`, `y`, `label`, `icon`, `description`).
   - Add or update roads: `addRoad` / `addRoads` (`from`, `to`, optional `waypoints` or `dots`), `setRoad` / `setRoads` (`id`, optional `from`, `to`, `waypoints`, `dots`), `removeRoad` (`id`).
   - Start from a clean map: `"clear": true` removes existing roads/nodes, or `"startEmpty": <startingNodeId>` clears the map while keeping a single starting node.
   ```json
   [
     {
       "op": "campaign.map.set",
       "node": {"id": 1, "name": "Winnea", "x": 140, "y": 210, "icon": 1},
       "addRoad": {"from": 1, "to": 4, "waypoints": [[165, 195], [190, 175]]}
     }
   ]
   ```
3. **Edit location descriptions separately:** Use `text.set` with `locationNode: 1..40` (maps to bank `locations`, record `locationNode - 1`; see [names-and-text.md](names-and-text.md)).

## Configuring New Campaign Setup (`campaign.setup` / `campaign.setup.set`)

Use `campaign.setup` (`includeSaveBytes: false`) to inspect starting campaign state, and `campaign.setup.set` to initialize or tune a custom campaign start across `sceneEvents`, `scenarios`, and `campaignMap`:

- **Starting location & open nodes:** `initialize: true`, `location` (or `startingLocation`, 1-based node `1..40`), `locations` (array of additional initially unlocked node IDs).
- **World and scenario retention:** `keepWorldMap` / `clearWorldMap`, `keepScenarioMaps`, `excludedBattlefields` (scenario IDs to exclude).
- **Starting resources & armies:** `goth` (or `startingGoth`), `chaos` (starting Chaos Frame), `army` (selected army ID), and `armies` (array of `{"id", "name", "saveFile"?, "slot"?, "save"?}` built with `save.edit`).

```json
[
  {
    "op": "campaign.setup.set",
    "initialize": true,
    "startingLocation": 1,
    "startingGoth": 5000,
    "chaos": 55,
    "armies": [{"id": 1, "name": "Vanguard", "saveFile": "starter_army.sra", "slot": 0}]
  }
]
```

## How World Map Nodes Connect to Scenarios

- A world-map node (`1..40`) links to a mission event row in `sceneEvents` (`events` / `event.set`; see [scenario-events.md](scenario-events.md)), which specifies the scenario key, opening scene, victory scene, and unlock flags.
- Each scenario owns its `ktenmain` strongholds and `SCINCSV` site allegiance (see [world-resources.md](world-resources.md)) plus its `ESET` squad deployments (see [scenario-resources.md](scenario-resources.md)).

## Modder reference

- **CLI operations:** `campaign.map`, `campaign.map.set`, `campaign.setup`, `campaign.setup.set`, `artwork.export` (`campaignMapPreview`, `campaignBackground`, `campaignIcon`), `artwork.import` (`campaignBackground`, `campaignIcon`), `text` / `text.set` (`locationNode`), `rename` (`kind: "campaignNodes" | "campaignIcons"`).
- **Native adaptation:** `game/campaign/roads.c`.
- **Related guides:** [world-resources.md](world-resources.md), [scenario-events.md](scenario-events.md), [saves-and-playtesting.md](saves-and-playtesting.md).
