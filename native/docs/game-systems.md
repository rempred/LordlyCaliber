# Game systems in Ogre Battle 64

Start with what the player experiences. Run `LordlyCaliber-cli --system TOPIC` for any topic below, or open its link. The 19 Player’s Companion chapters have two parts. The opening sections explain retail play and give examples. **Modder reference** identifies the data, code and conditions behind those rules. Both are available offline without a ROM. For diagrams, glossary pop-ups and the interactive spell recipe finder, open `reference/players-companion.html` in a browser.

## Which rule owns the outcome?

| If the player asks… | Read first | What to distinguish |
| --- | --- | --- |
| Why did that attack miss or do so little damage? | [Accuracy and evasion](mechanics-accuracy.md) (`accuracy`), [Damage](mechanics-damage.md) (`damage`), [Elements and resistances](mechanics-elements.md) (`elements`) | The hit check decides whether a hit lands. Damage then uses attack power, defense, Luck difference and elemental resistance. A defender’s class also determines whether a failed hit displays GUARD! or MISS! |
| Why did this unit attack twice, pick that target or cast together? | [Battle turns, rows and tactics](mechanics-battle.md) (`battle`), [Unity and combined spells](mechanics-unity.md) (`unity`) | Class and formation row determine the available attack and its count. The squad tactic selects targets. For a combined spell, check the participating casters and spell combination. |
| Why did a character lose an action, stay petrified or fail to recover? | [Status effects](mechanics-status-effects.md) (`status-effects`), [Items you use and carry](mechanics-items.md) (`items`) | Sleep and paralysis have recovery checks at the character's attack opportunity. Petrification persists after battle. For an item change, trace eligibility, effect application and what the menu shows. |
| Who receives experience and which stats actually grow? | [Experience and levelling](mechanics-experience.md) (`experience`), [Attribute growth](mechanics-growth.md) (`growth`) | A surviving squad member’s share depends on the defeated enemies and the group sharing the award. Awarding experience, gaining a level and increasing attributes are separate steps. |
| Why can’t I change a class, or why did a monster evolve? | [Changing class](mechanics-class-change.md) (`class-change`), [Automatic class changes](mechanics-automatic-classes.md) (`automatic-classes`), [Alignment](mechanics-alignment.md) (`alignment`) | Start with the event that caused the change. Opening the class menu, taking a particular hit, ending a battle and finishing a scenario can use different rules. |
| Why did taking this stronghold affect recruitment or my ending? | [Chaos Frame](mechanics-chaos-frame.md) (`chaos-frame`), [Alignment](mechanics-alignment.md) (`alignment`) | Alignment belongs to characters. A takeover compares squad Alignment with town Morale and can change the army’s hidden Chaos Frame. Story choices can also change that reputation. |
| Where did my Goth, reward, equipment or item come from? | [Scenario rewards](mechanics-scenario-rewards.md) (`scenario-rewards`), [Item drops](mechanics-item-drops.md) (`item-drops`), [Equipment](mechanics-equipment.md) (`equipment`), [Shops](mechanics-shops.md) (`shops`) | Scenario settlement, a defeated enemy’s drop, equipment assignment and a shop purchase have different consumers. Shops share seven expendables. Equipment stock depends on the shop, and Annihilation has a computed price. |
| Why did that army move this way or a monster appear here? | [Squads, Legions and enemy groups](mechanics-squads.md) (`squads`), [Wild monsters and recruiting](mechanics-wild-monsters.md) (`wild-monsters`), [Terrain route preview](terrain-route-preview.md) (`terrain-route-preview`) | A squad’s movement type and terrain affect its planned route. Live pursuit, scripted orders and neutral encounter selection each introduce different inputs. |
| Why did this visit play a different scene, or the same answer lead somewhere else? | [Story triggers and rules](scenario-events.md) (`scenario-events`), [Story cutscenes](scene-authoring.md) (`scene-authoring`) | Start from the visit or mission trigger. Rules are tried in game order. The selected rule can launch a Director scene with inputs. A choice can hand control back to the calling event, which determines the successor. |
| Which map am I changing? | [World map](world-resources.md) (`world-resources`), [Battlefield maps](battlefield-maps.md) (`battlefield-maps`) | A campaign destination and the battlefield loaded for a mission use different resources. Check the map where the player will encounter the edit. |

## From the rule to the edit

1. Read the relevant chapter. Write down an input that should change the outcome and one that should preserve it. For a shop price, that means checking the displayed quote, maximum affordable quantity and final deduction. For a story choice, follow both answers from the same triggering visit.
2. Inspect the loaded project. Use `fields` and `records` for class, item or consumable fields. Use `domains` to discover the editable models. A stored price or attribute is one input to the game. The player may see a computed result.
3. To find code, use `search` with `layer:"game"`. Start with a behavior such as `town takeover`, `shop price` or `squad pursuit`. The packaged `game/decomp-interest.json` connects known gameplay consumers to named functions. Use `symbol` on the returned name to inspect the original owner, possible placements and direct calls. A linker reference alone does not establish which caller runs during play.
4. Historical paths in the Companion’s evidence sections identify the original research. Use the shipped source, a symbol or an explicitly identified ROM offset to verify it against your ROM. For a custom code patch, use `patch.check` before export and `routine.check` against the exported ROM for supported integer paths. For choices, timing or rendering, record which paths were played in the game.

For an agent with only structured commands, these are independent reads on the loaded ROM. The first searches the explanatory library, the second retrieves the relevant chapter, and the third looks for the native code.

```json
[
  {"op":"search","query":"town morale","layer":"reference","limit":5},
  {"op":"read","path":"reference/mechanics-chaos-frame.md","line":1,"count":55},
  {"op":"search","query":"town takeover","layer":"game","limit":5}
]
```

When a topic is missing, search using the action and its observable result. Check the returned source and callers. Record what is known about the game path and what still needs a runtime observation.

For a squad window showing the wrong leader or tactic, start with `func_0018D164`. For a label above a report panel, follow the panel’s drawing callback to `func_00052ae8`. For the color of the cutscene environment, inspect `func_0029C404`. The [matching C intake](decomp-intake.md) explains how each reaches the editor, and the [function inventory](accepted-c-20261121.tsv) gives its physical ROM range.
