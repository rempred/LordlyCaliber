# Game systems in Ogre Battle 64

Start with what the player experiences. Run `LordlyCaliber-cli --system TOPIC` for any topic below, or open its link. The 19 Player’s Companion chapters have two parts. The opening sections explain retail play and give examples. **Modder reference** identifies the data, code, CLI operations and workspace controls behind those rules. Both are available offline without a ROM. For diagrams, glossary pop-ups and the interactive spell recipe finder, open `reference/players-companion.html` in a browser.

## Which rule owns the outcome?

| If the player asks… | Read first (`--system TOPIC`) | What to distinguish |
| --- | --- | --- |
| Why did that attack miss or do so little damage? | [Accuracy and evasion](mechanics-accuracy.md) (`accuracy`), [Damage](mechanics-damage.md) (`damage`), [Elements and resistances](mechanics-elements.md) (`elements`) | The hit check decides whether a hit lands. Damage then uses attack power, defense, Luck difference and elemental resistance. A defender’s class also determines whether a failed hit displays GUARD! or MISS! |
| Why did this unit attack twice, pick that target or cast together? | [Battle turns, rows and tactics](mechanics-battle.md) (`battle`), [Unity and combined spells](mechanics-unity.md) (`unity`) | Class and formation row determine the available attack and its count. The squad tactic selects targets. For a combined spell, check the participating casters and spell combination. |
| Why did a character lose an action, stay petrified or fail to recover? | [Status effects](mechanics-status-effects.md) (`status-effects`), [Items you use and carry](mechanics-items.md) (`items`) | Sleep and paralysis have recovery checks at the character's attack opportunity. Petrification persists after battle. For an item change, trace eligibility, effect application and what the menu shows. |
| Who receives experience and which stats actually grow? | [Experience and levelling](mechanics-experience.md) (`experience`), [Attribute growth](mechanics-growth.md) (`growth`) | A surviving squad member’s share depends on the defeated enemies and the group sharing the award. Awarding experience, gaining a level and increasing attributes are separate steps. |
| Why can’t I change a class, or why did a monster evolve? | [Changing class](mechanics-class-change.md) (`class-change`), [Automatic class changes](mechanics-automatic-classes.md) (`automatic-classes`), [Alignment](mechanics-alignment.md) (`alignment`), [List Classes category icons](class-category-icons.md) (`class-category-icons`) | Start with the event that caused the change. Opening the class menu, taking a particular hit, ending a battle and finishing a scenario can use different rules. |
| Why did taking this stronghold affect recruitment or my ending? | [Chaos Frame](mechanics-chaos-frame.md) (`chaos-frame`), [Alignment](mechanics-alignment.md) (`alignment`) | Alignment belongs to characters. A takeover compares squad Alignment with town Morale and can change the army’s hidden Chaos Frame. Story choices can also change that reputation. |
| Where did my Goth, reward, equipment or item come from? | [Scenario rewards](mechanics-scenario-rewards.md) (`scenario-rewards`), [Item drops](mechanics-item-drops.md) (`item-drops`), [Equipment](mechanics-equipment.md) (`equipment`), [Shops](mechanics-shops.md) (`shops`) | Scenario settlement, a defeated enemy’s drop, equipment assignment and a shop purchase have different consumers. Shops share seven expendables. Equipment stock depends on the shop, and Annihilation has a computed price. |
| Why did that army move this way or a monster appear here? | [Squads, Legions and enemy groups](mechanics-squads.md) (`squads`), [Wild monsters and recruiting](mechanics-wild-monsters.md) (`wild-monsters`), [Terrain route preview](terrain-route-preview.md) (`terrain-route-preview`), [Scenario resources](scenario-resources.md) (`scenario-resources`) | A squad’s movement type and terrain affect its planned route. Live pursuit, scripted orders and neutral encounter selection each introduce different inputs. |
| Why did this visit play a different scene, or how does spoken dialogue render? | [Story triggers and rules](scenario-events.md) (`scenario-events`), [Story cutscenes](scene-authoring.md) (`scene-authoring`), [Dialogue runtime](dialogue-runtime.md) (`dialogue-runtime`) | Start from the visit or mission trigger. Rules are tried in game order. The selected rule can launch a Director scene with inputs and Serifu dialogue archives. |
| Which map or stronghold resource am I changing? | [World strongholds, treasures and shop archives](world-resources.md) (`world-resources`), [Battlefield maps](battlefield-maps.md) (`battlefield-maps`), [Scenario resources](scenario-resources.md) (`scenario-resources`) | `world-resources` covers the 316 stronghold records, buried treasures and shop archives; `battlefield-maps` covers 3D mission terrain, boundaries, peaks and towns; `scenario-resources` covers mission deployments, routes and start times. |

## From the rule to the edit

1. Read the relevant chapter (`--system TOPIC`). Write down an input that should change the outcome and one that should preserve it. For a shop price, check the displayed quote, maximum affordable quantity and final deduction. For a story choice, follow both answers from the same triggering visit.
2. Inspect and edit through structured CLI commands first (`records`/`set`, `attacks`/`attack.set`, `promotions`/`promotion.set`, `rules`/`rules.set`, `shops`/`shop.set`, `world.towns`/`world.town.set`, `scenario`/`scenario.set`, `dialogue`/`dialogue.set`, `consumables.effects`/`consumable.effect.set`). Use `domains` only when you need raw domain JSON.
3. To trace native code and globals, use `search`, `symbol`, and `xrefs` (`incomingCalls`, `incomingDataAccesses`, `incomingDataPointers`, `outgoingCalls`, and overlay `coexistence`). The packaged `game/decomp-interest.json` connects gameplay consumers to named functions.
4. For custom C or assembly patches, run `patch.check` before saving (`patch.put`), use `routine.check` (`candidateRom` or `useProjectBuild:true`) for isolated integer paths, and verify final gameplay in the exported ROM.

```json
[
  {"op":"search","query":"town morale","limit":5},
  {"op":"world.towns","ids":[1,2,3]},
  {"op":"xrefs","name":"func_0012FBB8"}
]
```

For a squad window showing the wrong leader or tactic, start with `func_0018D164`. For a label above a report panel, follow the panel’s drawing callback to `func_00052ae8`. For the color of the cutscene environment, inspect `func_0029C404`. The [matching C intake](decomp-intake.md) explains how each reaches the editor, and the [function inventory](accepted-c-20261121.tsv) gives its physical ROM range.
