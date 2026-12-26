**File → CLI & agent activity…** shows the local CLI path and the edits recorded in the open project. Project folders and sharing archives retain CLI activity and editable patch source. Open the [CLI guide](agent-cli.md) for example prompts and scripts.

**Classes → Movement type → New movement type…** creates and assigns a type with
neutral settings; copying an existing type is an explicit option.
**Classes → Movement Types** edits names, base speeds, independent movement rules,
fatigue/recovery rates, passability, terrain costs and mixed-squad priority.
Rules include movement permission, map flight height, supply-search region
crossing, airborne battle behavior, battle flight path and forced-retreat costs.
New types start with normal ground height, cost1 on ordinary terrain and standard
fatigue/recovery. Original types remain available; unused custom
types can be deleted. The terrain table shows each resulting speed factor; larger
costs reduce speed, while blocked terrain is a separate setting. These factors
describe ordinary travel: factor = base speed − 2 × terrain-curve value, and a
straight update moves 3/256 × factor/100 map units. Original costs1–15 map directly
to the curve. At cost4, base35 gives27 and base70 gives62 (about2.30×); raising
both base to70 and cost to8 gives54 (2×). Group size and turning retain the game's
rules. Fatigue and rest rates are counter points per eligible update; larger
fatigue values tire squads sooner, larger rest values restore them sooner.
Separate Legion and nighttime rates retain the native item modifiers and the
global Tools cycle lengths. Airborne classes without a native flight path use
the humanoid path, avoiding the native zero-point spline loop.
Up to 254 types are supported on US Rev 0. Changes support undo/redo, project
files and ROM export/reopening. Save loading reconstructs custom movement IDs
from squad members without changing the packed battery-save format.

**Classes → Promotion → Requirements for** selects the game's actual class-change
route. Automatic destinations open their transformation requirements by default:
after-battle dragon/beast/Seraph evolution, Golem and undead attack transformations,
and after-mission Angel Knight creation. Only stats tested by that route are shown.
Zombie creation explains that it has no minimum-stat check. Manual class-change
requirements remain separately selectable. Changes support undo/redo, project
files and ROM export/reopening, including projects with additional classes.
Older projects retain their saved manual gates; these are not silently copied
into previously uneditable transformation requirements.

**Campaign → New campaign** offers Keep world map, locations and roads and
Keep scenario maps and towns, both checked by default. Unchecking the first
starts an empty map with one starting location; unchecking the second starts
without scenarios in the campaign list. Original maps remain available to copy.
It clears active story routes, mission events and deployed squads. Original
squads remain available through Copy map and squads.
The reset is one undoable project change and can be cancelled before applying.

**Campaign setup** selects the starting location, accessible locations, Goth,
Chaos Frame and default army. Up to sixteen named starting armies can be edited
with Army Management, including characters, formations, equipment and inventory.
**Edit opening and army choices** uses the event tree: play a cutscene, test
Last dialogue answer, then Use starting army in the appropriate branch. The
required initialization and final world-map transition stay in the opening.
Presets contain army data; they do not import story progress from a saved game.
All settings persist in projects and exported ROMs and reopen for further edits.
**Storyline → Event rows → Create scenario** creates a map and its event row
from an empty location. Available from campaign start needs no previous mission;
later missions can unlock after another mission. Opening and victory templates
are installed with the new event row.

**Import into this ROM** is offered when opening a project saved against a
different ROM. The warning explains that edits inherited from the original ROM
may not be stored in the project. Import applies the saved edits to the open ROM;
saving afterward records that ROM as the project's source. Cancelling or failing
validation leaves the current project unchanged.

**Classes → Identity → Unique Name** assigns an existing personal name, a new
independent name or Random name to newly created characters. It is separate from
the class display name and does not rename characters already in a save.
Choose opens a searchable picker with separate Personal, Male, Female and
Creature name tables, Add name and Random name. Selecting a random-list entry
as a unique name creates/reuses a fixed personal-name entry.

**World Map → Replace map artwork** imports a512×320 image with an Original /
Game result comparison and optional dithering. Colours convert to the game's
256-colour palette. **Location icon → Edit icons** supports named new icons,
independent copies, deletion when unused, pixel/palette editing and frame PNG
import/export. Up to64 icons retain the original static-building or animated-flag
behaviour and both map-state appearances. Select an icon separately for each
location. These edits use project Undo/Redo, persistence and ROM export/reopen.
**Export PNG** saves the current 512×320 background without locations or roads,
ready to edit externally and bring back through **Replace map artwork**.
Recreating an original road keeps its story unlock/close rule. New connections
open when both locations are revealed. Removed roads remain unavailable in old
saves, and road-reveal animations follow the edited shape.

**Neutral encounters → Persuasion** shows leader groups down the left and target
groups across the top. Cell editing and both group editors follow those axes.
**Storyline → Branches** lists the game's existing routes alongside added branches;
existing routes open their destination event. The W.I.P badge belongs inside the
Storyline tab, with bold red text.

Animation previews use Play/Pause and a Loop checkbox. Play replays a finished
animation; unchecked Loop holds the last frame after one pass. This applies to
combat poses, sequence comparisons, effects, Art Library, sprite editing,
transforms and scene/dialogue previews. The Attacks before/after example box is
removed. The focused UI, export/reopen and native instruction checks pass.

Custom classes, items, attacks, weapon types, families, shops and encounter pools
can be deleted from their editor or **Edit → Delete custom content…**. Used entries
show their references and must be unassigned first. Deletion is undoable and
persists through project save and ROM export/reopen. IDs stay stable, and creating
another entry reuses an available deleted slot.

Selected tabs consistently use red; unselected tabs use gold. The scenario map's
border-coordinate toolbar is removed; border handles still support dragging.

# Feature inventory and completion tracking

**Save Editor** opens on Army Management. Character clicks open the editable
portrait/stats/gear card. Squad changes apply immediately with Undo; drag members
between formations and Reserve using their sprite base for placement. Form Squad
highlights eligible reserve leaders. Legion commanders and followers move into a
side column. Army inventory and carried items use the searchable icon picker.
New recruits receive a random game-list name, with Reroll and manual editing.
The card uses ROM portraits/icons/menu artwork with native editable controls,
not the game's complete card renderer.

**Story and Cutscenes → Names and Descriptions** edits class, equipment, consumable/treasure, attack,
personal, random, map-location, town, family and custom weapon-type names through
their existing shared models. Descriptions and help text reuse the shared text
editor. Add name / Remove name controls
extend the three random-name lists beyond their original256 entries (up to1024
per list); original entries remain renameable. The runtime reads the exported
count, and the Save Editor and personal-name picker share the same lists.
These count extensions await the next build/export/instruction checks. Existing
name edits retain their established project/ROM roundtrip and undo coverage.
Consumable names retain their existing resident allocation.

Scenario Neutral encounters follows the outer scenario list, without a second
map list, search or scope dropdown. All encounters opens a separate overall view.


ROM export and Test mission builds use a
themed progress window with overall stages, current compilation progress, elapsed
time and a live, copyable report. Export success and errors remain in that window;
successful Test mission builds continue automatically. UI delivery/failure checks and byte-identical no-edit export checks pass.

**Campaign** brings World Map, Scenarios and Storyline together. Scenarios contains
Shops and Neutral encounters with **This scenario / All** views; town inspectors
open their assigned shop. Storyline connects world entry rules, event rows,
scenarios and cutscenes, with editable flag conditions and branch destinations.

World Map displays the current ROM's map, map locations and dotted roads.
Create map location enters on-map placement
and creates an independently named location with no inherited connections, story
entry or unlock rules. Names are editable in the location inspector; Storyline
contains entry branches and an Unlock location dialog. Add connection picks its
destination on the map. Dragging a road dot pulls the path with gradual falloff;
dots are added/removed and spaced along the path at about11px. Shared cached art
and map-only undo updates replace full-editor refreshes during geometry editing.
The native40 location slots include eight unused retail slots, and authored
connections support up to96 roads. Project/ROM round trips, UI creation/Undo/Redo, native route movement and
actual dot-render submissions pass. Full-console gameplay is not covered.


Project and export reviews show only newly introduced equipment incompatibilities
by default. **Existing ROM warnings** has its own view. Changes to class equipment
rules or item types are checked even when the squads themselves were not edited.
The opened ROM is the baseline; choosing a comparison ROM updates the warning
classification as well as the change report. Copy/Save report follows the selected view.

**Items → Rename item…** edits the name and its **Normal / Small** in-game font.
Small uses the game's native font controls and supports up to two lines; Normal
joins them into one. Existing formatting is retained on an unchanged save, and
inline renames keep the current font. Font changes appear in project review and
support undo/redo, project saving and ROM export/reopen.

ROM exports use a source-built baseline covering all 2,611 currently accepted
C/hybrid-C functions. The application build checks each code/table region against
its accepted bytes; exports preserve modified and unknown data. An untouched US
Rev0 ROM exports byte-for-byte identically, including its original byte order.
Effect previews use the completed accepted attack-effects C batch.

For a repeated-strike attack, **Edit attack effect → Sample targets** can cycle through five formation slots or put one actor in a chosen slot. **Go to contact** lists each observed visual contact with its tick, army and slot. Select one to see its frame. The supplied targets are preview inputs. Battle target selection also depends on the live formation and target-selection rule.

In **Logic → Player decisions**, retaining one branch shows both answers reaching the same outcome. For an inserted flag condition, **Preview decision → Test story flags** lets you supply the missing campaign flag and play the answer. Sample flags last for the current scene selection. Re-export an older project containing an inserted condition to use the corrected mission-event jump helper.

A gift in **Cutscenes** shows the item supplied by the selected event, the verified flags that follow it, and a recognized consumable inventory grant when present. Changing the sample reward changes the picture for the preview. For example, changing the Bacchus gift's displayed item in the event can leave the Pedra of Bane unlock intact.

In **Shops → Purchase preview**, select a stock item and enter the game date, Goth and number already owned. Annihilation uses a date-dependent shop price. Squad order conditions in **Scenarios** now identify source squads, inclusive map areas and transient gameplay flags for three additional retail condition types.

Town editing separates **Morale** from the **Takeover penalty** stored in its
high bit. Both survive project save, ROM export/reopen and objective toggles.
The penalty adds 40 to the game's takeover score. Retail towns carrying this
flag no longer display invalid morale values or reject valid edits.

Edited class-family lookups now compile a C adaptation with the existing
two-register return contract. The broader [source audit](source-selection-audit.md)
also identifies remaining assembly patches and hooks; compiling the accepted
baseline does not mean every editor extension is implemented in C.

Shop consumers, configurable Goth settlement/reserve-XP loading and the
Chaos-counter call now compile complete C adaptations. Older exports remain
readable and upgrade on export; expanded classes/items/armies and custom weapon
categories retain their behavior. Mixed C/assembly feature groups remain
deferred as recorded in the source audit.

Attack/effect previews list sound requests by use, request ID and trigger time
in ticks and seconds. Click a cue to seek the visual preview; **Play sound** and
**Stop** audition a selected resolved cue with a separate preview-volume control.
Class animation previews expose the same list through **Sound cues…**. Each
list uses its own effect/pose clock; it is not a complete battle soundtrack.
Names describe verified use (for example Gaze of Terror opening/impact), rather
than claiming an auditioned waveform catalog. The sound preview reads samples
and executes libmus sequencing from the opened ROM. Its dry mix uses approximate
filtering/panning, omits N64 reverb and stops long/looping sounds at 15 seconds.
Linked spatial cues still require their battle actor/equipment context and
cannot be auditioned until resolved. No project or ROM audio bytes are changed.

The **Attacks** workspace edits US Rev0 physical attacks, spells, healing and
status abilities. Search by name, effect, element or ID; rename a shared name or
make it independent; choose a starting attack for Create or duplicate the selected entry.
There are 254 usable attack IDs, including the 158 retail entries (96 additions).
ID0 is the empty entry and ID255 remains the class-inheritance sentinel.

Spell arrays have editable element, fixed-spell and spellbook links. Create can
copy an array into an independent command; its linked attacks remain shared
until duplicated separately. Class usage includes these indirect assignments.
Custom targeting includes a clipped 3×3 area around the selected unit. Targeting
also explains repeated physical strikes versus a shared class animation.
**Repeated strikes near target (Pedra)** selects from the surrounding 3×3 area,
favoring the primary target and allowing repeated hits on the same unit. Its
**Number of strikes** control supports 1–18, defaulting to the retail six.
The count can also be edited directly on retail attacks using this pattern.
Undo, project files, ROM export and reopening retain the count.
Physical attacks offer **One strike — hit all targets together**: one attacker
sequence against the closest affected unit for melee (first selected target for
ranged attacks), with simultaneous per-target hit,
miss, damage/healing and status results. Accuracy and amounts remain independent;
the action consumes one attack count and applies its total-loss drain/recoil once.
The default **Strike each target separately** retains the existing behavior.
The setting supports undo/redo, project saving, duplication and ROM export/reopen.
Undead slaying is an additional effect with an explicit killing-blow chance,
independent of element, retaining native death handling and drain/recoil.
Copied magic attacks carry their own names into battle labels and action logs,
independently of the retail animation used.

Named controls cover elements, main effects, the recovered amount rules, incoming
power percentage, target side and formation patterns. A nine-position diagram
edits custom masks. Original targeting, additional effects and drain/recoil show
their decoded game rules, including equipment-based effects and accuracy-based
activation, without changing the attack while it is viewed. Unidentified rules
retain their IDs. Additional ailments have per-target activation and percentage
chance controls; immunity, ailment priority and natural recovery still use game
rules. Drain/recoil can use total main-effect HP lost, the last calculated amount,
or the attacker's current/maximum HP. Combined spells apply that after-effect to
the first caster; Pedra items have no persistent acting character.

“Used by these classes” edits all three formation-row assignments and counts
through the same records and Undo stack as Classes. Elemental templates identify
their resolved spells and link to them; the template's own effect controls are
disabled because combat uses the resolved spell. Behavior edits are shared by
all users of that attack ID. A duplicate has independent behavior and name but
starts with its donor's class-specific animation routes; the animation editor
can assign its own sequence. Duplicating a template retains its resolved-spell
links, which are identified as shared.

The selected-class preview shows the body sequence, with a direct route to
Combat Animations. **Preview / edit attack effect…** opens a separate effects
window covering all 133 retail visual programs, including spell particles,
screen effects, breaths, combined spells and Pedra effects. The Player / Enemy
view toggle defaults to Player; the native program receives the selected caster
side and opposing targets. The toggle affects the preview only. Imported
sequences retain their game orientation on both sides. Replace an effect
from the current ROM's named catalog, an independent Art Library copy, PNG files,
an exported frame-sequence ZIP, or an asset JSON file. Native effects support a
visual delay, size (25–400%), and horizontal/vertical offsets. Colour shift and
Single colour apply only to the selected artwork; each texture keeps its own settings.
Older whole-effect colour edits are preserved and have an explicit removal control. Size scales around the screen centre; offsets are screen pixels. The artwork
list shows the original textures used by the effect. Replace a selected texture
from PNG or Art Library, fitted to its original dimensions, while retaining the
native movement and timing. Retail artwork retains RGBA32 colour and alpha.
**Copy effect from attack…** copies a complete edited effect onto the selected
attack, including a newly created attack, without linking subsequent edits.
Imported frames support painting, per-frame timing,
resizing and origin placement, with an Original / Game result color comparison.
Imports use RGBA5551 (5-bit RGB and on/off alpha); embedded profiles convert to
sRGB, and original artwork remains available for editing. Imported effects are
screen-centred sequences, not per-target 3D programs.

**Art Library → Effects → Create effect** builds a new effect from independent
artwork pieces. Add pieces directly from the game-effect browser, Art Library
or files; no intermediate PNG export is needed. Each piece has its own appearance
time, duration, start/end position, size, rotation, opacity and movement easing.
Drag start/end positions on the preview, scrub or step the timeline, repeat a
piece's artwork sequence, and change the drawing order. Soft glows and fades
retain full RGBA32 colour/alpha in the exported game frames.

Compositions support up to 24 pieces, a 256 × 240 canvas, 300 ticks (10 seconds),
four million source pixels and sixteen million rendered pixels. Larger canvas
sizes therefore allow shorter effects. Placement defaults to **Each target**, including
allied healing targets; multi-target attacks repeat the complete effect. **Caster**,
**Target side** (one copy over the affected squad), and **Screen centre** are also
available. Movement is relative to that position; artwork retains its orientation.
Older compositions retain screen-centred placement. Saved effects retain their editable pieces,
local Undo/Redo and recovery drafts. They appear at the top of Effects; More
provides duplicate/delete, and Edit effect reopens the composer. Artwork keeps
ordinary images/sequences separate from these composed effects.

**Save and assign…** or **Assign to attack…** can create a new attack using a
selected attack's mechanics as a starting point, or replace an existing attack's
visual. Assignment copies the composition independently, is undoable, and does
not assign the new attack to classes automatically. The attack effect window
also has Create effect / Edit pieces, applying its result through the normal
Apply/Cancel and project Undo workflow.

The Effects browser still covers all 133 retail programs and edited attacks.
Use artwork offers Create effect from this piece or Save piece to Artwork;
Export PNG retains full dimensions/alpha. Animated models such as Fenrir's creature
are not sprite textures. **Full rendered animation** makes a fixed-view copy of
the whole visible effect available as a piece, fitted to composition limits.
**Export sequence** in the library and **Export** in the attack effect window save
the complete preview as animated PNG, PNG frame-sequence ZIP, or WebM, retaining
320×240 output and 30-Hz timing. ZIPs can be reimported; WebM uses the existing
FFmpeg requirement. These captures include every visible part, not isolated models.
Ordinary Artwork can still combine saved
pieces as layers for replacing a native texture while retaining native motion.

The full effect preview has **Step frame** (one game tick at 30 fps, paused) and
**Export frame PNG**. PNG output captures the complete displayed scene at the
preview render's 320 × 240 resolution, including the chosen Player/Enemy side.

The effects window has local Undo/Redo and Apply/Cancel; Apply creates one project
Undo step. Unconfirmed effect and frame-painting changes participate in recovery.
There are 119 independently edited effect slots. Imported effects accept up to
300 frames, 256 × 256 pixels, 16 million frame pixels and 900 ticks; export also
checks the permanent game allocation. Changes are shared by users of that attack
ID; the source attack and Art Library artwork remain independent when copied.
Preview uses neutral actor positions, without character motion or sound, and
approximates console filtering, depth and blending. It is not a full battle replay.

The before/after amount example uses the recovered common calculation with
explicit power, defense, resistance, Luck and HP inputs. It is a neutral,
noncritical example, not a full-battle prediction. Advanced shows preserved raw
field IDs, including unidentified D10/D11. All authored settings use project
folder/archive persistence, shared Undo/Redo, compiled ROM export and reopening.

Items offers **Create weapon type…**. A new named category is assigned to the
selected item and becomes available in equipment-type dropdowns. Creation is
undoable; names persist in projects and exported ROMs. Give a class a default
weapon of that category to allow its weapons in the corresponding equipment
slot. For a golem-only set, create new items, assign the new category, and use
one as the golem's unlocked default weapon. Other classes retain their existing
categories. A category does not create animations or weapon artwork.

US Rev0 supports 230 new weapon categories (ID6 and IDs26–254), for 243 weapon
categories including the 13 used by retail. Equipment items share a separate
limit of 510 usable IDs across weapons, armor and accessories; retaining all
277 retail items leaves 233 additions. Existing raw category assignments are
reserved when allocating a new name. The game still has 278 inventory entries
holding item IDs and quantities; adding categories does not enlarge that list.

Data tables offer selected-cell copying, copying with headers, and CSV export.
CSV follows filtering, sorting, visible columns and their order; it includes
headers, UTF-8 encoding with BOM, quoted text and named row headers where present.
Classes, Items and Consumables expose Export CSV beside search and permit extended
cell selection. Other data tables expose the actions through their context menus.

Animation file/library imports offer Original / Game result comparison by frame,
with animation playback in a separate preview tab. Dithering is off by default
and explained beside its control. Tagged image profiles convert to sRGB before
channel reduction; untagged input assumes sRGB. Existing tagged library layers
normalize on a copy before combat compositing. General help explains that sRGB
is the editor's input convention and the game stores RGB values, not profiles.

Combat Animations keeps class, named animation, Player/Enemy side, mode and artwork
variant selectors visible above a large preview and frame board. Select a frame
to **Edit sprite**, **Replace frame**, Duplicate
or Delete; drag to reorder. **Add frames** inserts after selection. Frame add and
replace share the Game animations / Art Library / Files chooser, with visual
source frames and a destination preview. Replacement keeps the frame's duration;
adding frames brings their timing. Native frame copies retain layers and equipment
policies. Imports and copies are independent, undoable edits; Cancel and unfinished
dialog recovery preserve the prior project.

**Import weapon layers…** assigns a weapon set to the selected class, action and battle side.
Choose an equipped item and assign a timed ZIP, a transparent PNG, or a numbered PNG
sequence. Repeat for the other drawings. Items sharing a retail appearance slot share
its drawing. Slot 0 supplies the fallback. Leave slot 0 empty for a transparent fallback.

Keep the current pose to retain its body frames, movement, sound and timing. A still
weapon can span the entire pose. Animated weapons must follow the current frame
boundaries, or you can choose a matching body track to import both timelines
together at 60 Hz. Select **Draw weapon behind the body** when appropriate.
For a new body, check **Loop imported body** for a repeating action. Use **Preview
equipped item** to see the first game frame, then **Apply layers**. The import replaces
the selected pose's weapon set and switches a fixed-item class to equipped-item artwork.
Its equipment permissions and front/middle/rear gameplay attacks are separate class settings.

To change an imported sequence later, select the class, animation and side in **Combat animations**.
Choose **Loop frames** to repeat until the battle selects another pose, or **Play once** to let
the game resume its normal idle selection at the end. This changes the displayed sequence and
its linked body part. Its drawings, frame timings and equipment layers stay intact. Scripted
retail poses with other control instructions retain their own endings. The CLI exposes the
same setting through `combat.loop` and `combat.loop.set` with the sequence number from `combat.assignments`.
Re-export earlier projects from the clean source ROM to apply the battle playback correction.

A pack can optionally supply **class-animations.json** at the class directory root.
**Open class animation index…** fills the dialog for the current action and side.
Version 1 uses format `lordly-class-animations` and a `sequences` array. Each entry has
either a numeric `motion` selector or gameplay `attack` ID, `side` (`player` or `enemy`),
optional `blocked`, `loop` and `behind` booleans, an optional relative `body` track path,
and `weapons` entries with a relative `path` and numeric `items` array. For example,
Crimson Note is attack 40 even when the source art was drawn for pose 42.

**Replace animation…**, or **Create animation…** for an empty/new animation,
replaces a whole sequence using the same source choices. PNG frames, exported
frame-sequence ZIPs and sprite assets are supported. Advanced assignment holds
reassignment controls. Advanced holds layers, comparison and
restoring the complete side/artwork animation set, with the restore scope explicit.
Export also saves a selected frame or preview playback to Art Library. Playback
timing is converted to the library's 30 Hz timebase, including preview speed.
Class-copy and comparison pickers use animation names instead of raw pose IDs.
The main selector includes all forty native motion/reaction slots and every
named action, including actions not currently equipped by the class. Guard,
dodge, death, Sleep, Paralysis, Petrification and their recovery sequences have
named entries; unidentified slots retain their number. Empty destinations offer
Create animation. Each frame card has its own editable tick control; typing
commits on Enter or focus change, arrow bursts are combined, and timing changes
keep the card and thumbnail alive. The separate Duration field is removed.

ZIP import checks the manifest, frame order, dimensions, origin and checksums;
stored and deflated archives are supported without extracting files. Frame rate
converts to the game's 30 preview steps per second. Consecutive identical images
share their decoded data. PNG files sort naturally by filename. File and library
imports create fresh frame programs, so baked movement/fades are not applied a
second time. Long sequences chain native programs. Class copies retain movement,
sound and loops, with equipment selected for the destination class. File imports
use the game's sprite color conversion; the dialog previews that result.

Actor, sprite and scene previews use recovered game sine/cosine and camera math
for rotations and projection. Point placement, plane clipping and mouse picking
share the same rounded camera basis. Original-instruction comparisons cover
trigonometry, camera matrices and actor/channel/shadow transforms. Desktop
rasterization and remaining host math services retain their existing limits.

Classes → Combat includes leader-affinity strengths, member classes and score
multipliers. Manage groups adds, renames and removes groups, moves member classes,
and assigns leader classes with individual strengths. A member belongs to one
group; leaders can affect several groups. Default-current-class links identify
shared strengths. Group changes use one undoable edit and persist with Tools.
Export uses a compiled C lookup in the permanent class allocation, retaining the
native leader-selection and eligibility checks. Older projects and in-place
leader-affinity exports remain readable. These November 3 changes are source-only;
build, UI and exported-instruction verification are held at Joe's request.

Encounters → Persuasion shows an editable affinity matrix with leader groups across
the top and target groups down the left. A cell edits every leader in its group in
one undoable action. Mixed cells preserve existing individual scores until edited.
Add/Edit leader group and Add/Edit target group support named groups and explicit
class membership on both axes. Leader and target membership are independent.
New leaders start from Other leaders; moving leaders preserves their scores, and
removing them from a group leaves individual columns. New target groups copy an
existing target group's scores. Group names and membership persist in projects
and exported ROMs, including compatibility with earlier persuasion exports.
Health and temperament remain in the existing
resolver, and custom squads using a fixed chance retain their override.
The former Scenario rates sub-tab is named Custom Scenario Rates.
Built and installed October 17. Focused native, UI and instruction-level checks
cover editing, Undo, persistence, export/reopen and retail/default equivalence.
No live emulator playthrough is claimed by those checks.

Testing separates **Use my saved army in missions** from **Assign a saved game to a ROM**.
The compact assignment box contains **Select Save** and **Select ROM**. Selecting both
assigns the entire battery file using the configured Project64 folder, without building
or launching. Both paths persist; reopening does not reinstall them. For mission tests,
current-project mode builds changed projects and reuses an unchanged verified build.
The test ROM has a persistent visible location; mission seeding launches Project64.
Future direct launches of the assigned ROM use its save without the editor.
Reassigning backs up the previous save. Existing-ROM mission testing remains available.
Mission test saves follow the exported road network, including added connections.
Removed retail connections no longer prevent the Testing tab from loading. If the
story journey leaves no usable path, the test save opens a path through the current
connections; it does not change the project's roads or story rules.

Rules and Balance → Status effects provides global Poison, Power Up and Power Down strength
(0–100%) plus Sleep and Paralysis recovery (Luck-based retail or fixed 0–100%).
Live examples, Retail reset and Undo are available. Sleep's physical-hit waking
uses the same setting. Petrification has an explanatory card; no new timers are
introduced. Settings persist in projects and exported ROMs, including weapon
status patches. Authored high-strength Power uses full-width clamping so repeated
applications do not wrap derived attributes before the game's existing caps.

Automatic recovery saves project edits and unfinished animation/sprite dialogs
every minute, including when only a dialog has changed. Compressed snapshots reference the
original ROM. Retention is two per session, ten overall, 128 MiB total including
staging, with a 64 MiB single-snapshot limit and 14-day cleanup on later writes.
File → Recover unsaved work lists interrupted sessions and checks ROM identity.
Restored work is marked unsaved. Unfinished painting, frame layers, copy/translation,
frame/sequence imports, sprite creation/resizing and image-placement previews
become named, undoable edits when recovered. Normal Apply/Cancel behavior is
unchanged. Other pending forms, invalid text and Save Editor data remain excluded
and explained in Help. A persistent status reports backup failures.
Help → Open crash logs exposes bounded local session logs and Windows exception,
abort or uncaught-C++ reports. Forced termination/power loss need not produce a
crash report. No automatic upload occurs.

Items → Stats includes Status effect on hit: None, Poison, Sleep, Paralysis,
Petrification, Power Up and Power Down. The Stats table shows the same named effects
in an editable dropdown column beside the item name; edits synchronize with the
side panel and support Undo. Armor and accessories show no applicable effect.
It applies to the first equipped weapon's
physical hits when the target survives, with existing immunity handling and no
extra chance roll. Poison cannot replace another ailment. Power Up strengthens
the struck target and Power Down weakens it; repeated hits stack the configured
strength (retail: approximately 10% of baseline attributes per hit), without changing HP or permanent stats.
Selection supports Undo, copy/new items, saved projects, named change summaries
and ROM export/reopen. Other weapon flags and existing combinations are preserved
until explicitly changed. The extension compiles within the original battle
routine's allocation and upgrades earlier Poison exports. The retail shop summary
still omits the three extended effects; editable item descriptions are independent.

Scenario → Events lists the selected mission's story and investigation scripts,
with researched labels for all 113 original event programs, including named flags,
register arguments, cutscene purposes and handlers. Storyline also exposes the
world-routing, report and chapter programs. Contextual labels are checked against
the loaded instructions; edited scripts use current-byte decoding. Existing Boolean
writes and recognized checks edit through flag and Set/Clear/Check dropdowns;
branch destinations and unsupported commands are preserved. Edits support Undo,
project persistence, change summaries and compiled ROM export/readback. See
[Scenario event instructions](scenario-events.md) for supported controls and scope.

Scenario authoring supports up to 30 enemy/allied squads combined (150 members).
All maps support a configurable maximum of 20 deployed player squads. Tools
enforces this limit and export rejects larger settings, including older projects
and already edited ROMs. Older values remain visible with an undoable Use 20
correction. Game-rule edits avoid refreshing unrelated content editors. The player roster
remains 99 ordinary characters, with all 30 organized squads and reserves kept.
A separate temporary slot protects player/map squads during wild encounters.
Waiting enemy squads and groups can activate up to the expanded30-squad limit.
Exports rebuild the storage, member readers, lifecycle and save routines together.
Normal slots and suspend remain in a 32 KiB battery save. Older suspend saves are
migrated on read; compression overflow refuses the new save and retains the
previous image rather than dropping army data. This is not a guarantee that
every possible edited state compresses to fit.

Scenario → Squads and Map → selected squad → Members and supplies include
Battle strategy: Autonomous, Attack Strongest, Attack Leader or Attack Weakest.
The selected strategy has a short targeting explanation. Changes apply immediately
with Undo/Redo and survive project saves and ROM export. Fresh squads start with
Autonomous; copied squads retain their strategy. Unknown loaded values remain
visible and preserved until replaced. Save Editor retains its existing Tactic control.

Map → selected squad → Orders shows an ordered step list with Action,
Destination, Continue when and Next step. Select a step or its numbered map badge
to edit it while retaining the squad selection. Actions, named destinations,
map-picked positions, triggers, all/any combinations and branch targets
apply with Undo. Add follow-up inserts a step without losing the previous link;
loops and branch targets retain their displayed numbers. Plain Guard orders can
be converted to a step list. Shared steps require enabling shared editing, and
group followers link to their leader. Multiple native destinations keep separate
lettered markers; overlapping stops remain selectable. Unknown extended scripts
remain in Advanced. The special terminal action is
explicitly labeled Remove squad from field. A mission retains its native limit
of 16 orders and 16 conditions. Numbers identify steps, not a guaranteed path
through conditional branches. Terrain previews retain their existing limits.

Continue when includes inline trigger cards. Create or reuse a trigger, change its
type and parameters, and combine two triggers with all/any or branching rules.
Area triggers test this squad's current position; choose two corners on the map
or edit the inclusive bounds. Highlighted A/B rectangles stay with the selected
step. Escape, tool changes and selection changes cancel unfinished picks.
Squad-count triggers test 1 through the chosen limit (1-30), excluding zero and
the player's army; scenario allies can count. Success is consumed each scheduler
check. The editor separates duplicate count IDs in an all-triggers gate.
Changes apply automatically with Undo. Original and shared predicates are copied
before edits; a private custom trigger edits in place, including type changes.
Unknown mission events can be reused or replaced with a supported trigger, while
the original event remains intact. Original special scripts still need Advanced.

Review project changes includes a searchable entry list with before/after details
and Open selected edit navigation. Record links preserve identity through sorted
tables; town reports show name, population, morale, facility and shop values.
The comparison is explicitly against the loaded source ROM.
The project toolbar's ? button finds known uses of a selected class, item, shop,
Art Library asset or shared combat sprite and opens the consuming editor. Searches
include class fields, inventory, squads, encounters, treasures and art assignments;
story-computed IDs and untracked independent artwork copies are not live references.
Export now opens a summary before the output picker, highlights missing references
with edit links, and refuses to continue while blocking problems remain. The None
class's sentinel values are excluded. Compilation retains the existing final bounds,
resource and checksum checks.

Art and Animation → UI and Icons groups Item icons and Class category icons.
Items and Consumables have an **Edit icon…** button that opens the selected item's
icon directly, selecting its category and clearing any previous icon search.
The category editor reads all eight original List Classes symbols from the ROM.
Create or copy an icon, paint pixels, replace it from an image, or export a PNG;
colors use the game's existing palette. Class family editing shows an icon
picker and Edit/Create shortcuts. Assigning an icon gives that family its own
in-game List Classes tab, including linked families. Unassigned families keep
the original category rules. Tabs appear when their classes are discovered and
page eight at a time with the game's left/right navigation. Undo/Redo, projects
and ROM export preserve the art and assignments. See
[class category icons](class-category-icons.md) for the export contract and limits.

Selecting a squad on the Map shows a gold terrain-aware planned route and its
movement type in the sidebar. It uses the accepted game pathfinder, current class
movement settings, movement groups and the same terrain grid used by export.
Terrain, boundary, squad and order edits refresh it. Dashed lines still show order
connections. Unreachable or unresolved destinations explain why no route appears.
The preview follows fixed starting orders up to a scripted condition; live enemy
reactions, follower offsets and the game's fine turn smoothing are not simulated.
See [terrain route preview](terrain-route-preview.md).

Scenario section navigation sits directly below the main workspaces, matching
Encounters and Art. Its shared scenario picker includes the search field and
retains selection across Map, Squads and Orders. Map opens first. The Scenarios
button collapses the mission list; the current mission name remains visible.
The map object list has name search and type filters. Selected squads share an
Orders / Members and supplies sidebar with a draggable formation board and a
validated member/equipment popup. Save commits the popup as one Undo step; Cancel
leaves the project unchanged. Squads remains an overview with Show on map.
Base level, supplies, side, drops, map coordinates, boundary numbers and city
rotation apply automatically. Invalid ordinary changes restore the saved values
and explain the refusal. Placement-point selection remains available. Map edits
name the scenarios sharing the map. Day/night duration remains explicitly global.

Site inspector fields apply directly to the project with Undo/Redo. Checkboxes
and choices update immediately; typed numbers commit on Enter or leaving the
field. Checking Shop creates stocked inventory when needed, or reuses that site's
inventory after toggling it off. Unchecking Shop or choosing Shop ID None removes
the facility; another Shop ID attaches existing inventory. Shop and Witch's den
replace each other. The separate Apply, create-shop and remove-shop buttons are
gone. Treasure item/type and coordinate fields also apply automatically, retain
their collection flag, and support Undo; changing item type selects its first
usable item in the same Undo action. ROM export is still explicit.

Map renders the ROM's actual battlefield geometry, textures, roads and buildings
in a top-down daylight overview. Town allegiance edits and Undo refresh building
colours. Terrain and road brushes update native surface geometry plus movement
and encounter terrain; highlands and forest raise the surface. Every brush rebuilds
the affected terrain borders. Painting through native forest or highlands cuts
away the replaced surface and updates movement heights; matching extensions share
one outline. Rebuilt landforms use approximate slopes and texture mapping. Painting
outside the playable edge changes scenery; expanding the visible, draggable
boundary opens its movement cells and cursor limits. Fort Romulus uses a separate
scripted boundary and cannot yet be resized. Ordinary towns and standalone
strongholds can be dragged with their complete geometry and gameplay position.
Undo/Redo, restore, project persistence and ROM export share these edits. Fixed
fortified interiors remain outside independent building movement. Export regenerates
the edited battlefield's briefing image, including moved buildings. The minimap
reads the edited terrain grid directly. Road textures follow bends and repeat the
continuous strip body; brushes prefer the current map's materials and preserve its fog. See
[battlefield maps](battlefield-maps.md) for remaining rendering approximations.
Brush radius supports half steps, including 1.5. Bridges form straight spans from
the ROM's bridge mesh, retaining deck, rails, support faces and atlas mapping;
the movement-height grid follows the deck.

The map tool selector groups work into Select / move, Terrain and Scenery.
Terrain contains painting, roads and erasing; Scenery contains city pieces and
mountain peaks. Select / move exposes the visible border's corner handles;
clicking or dragging a corner opens its numeric bounds. Ordinary object picking
still works away from the handles. Add squad places one Knight leader with no
followers at the clicked position and opens its member inspector. Placement is
one Undo action, can be cancelled, and observes the 30 enemy/allied squad limit.

Mountain peaks mode adds selectable peak markers. Drag a marker's base to move
the peak across the map; drag its diamond to change height, or enter a height in
the sidebar. No drag-mode selector is needed. Add peak on map places a
summit inside Highlands; Remove peak deletes the selected summit. Restore all
peaks keeps terrain painting and town edits. Release redraws slopes; Escape
cancels. Undo/Redo, saved projects and native geometry/movement-height export
share the same layout. The straight-down preview shows height through shading;
changing summit height/position leaves the terrain's painted outline in place.
Peaks in the same mountain automatically join with raised ridges and shallow
saddles. Connections follow the mountain's interior, recalculate after peak or
terrain edits, and stop at cuts that separate mountains. Rocky texture follows
the crest; exported geometry and movement heights share the connected profile.
Low points between higher peaks form saddles. Their rock texture darkens with
their height relative to the adjoining summits, instead of showing a bright
summit stripe through a nearly flat pass.

Map's separate City pieces dropdown adds 19 current-ROM houses, towers, keeps,
gates and wall pieces from keys 39/47/51, plus cobblestone paving and three road
brushes. Click placement, dragging, rotation, removal, Undo, projects and native
ROM export share the map editor. City pieces are static scenery; they do not
create town records, movement blocking or gate scripts. Paving/roads use Highway
gameplay terrain and rebuild affected terrain borders. Briefing regeneration
includes the placed pieces.

Scenario squads and custom Encounter squads share the same member editor:
individual class/level/equipment rows, member count, and drag/swap formation board
with compatible gear choices and large-unit checks. Scenario squads support one
through five members, including five distinct classes. New, Duplicate and Restore
loaded squad accompany Undo; formation editing opens a popup from either the map
or the squad overview, with supplies and drops alongside it. The source-built scenario member constructor reads appended
individual specifications when a composition exceeds the stock follower cohorts.
Original Soldier groups retain their cohort format.

Source reference: the browser Editor preserved at `559b231`, including its
README, interface, parsers, exports, and tests. Preserve behavior and data
compatibility while redesigning implementation and interaction for native use.
An entry is complete only after its editing, persistence, export, and relevant
preview behavior work; a visible tab alone does not count.

Scenario maps use circular squad-leader portraits and treasure-item icons from
the current ROM/artwork edits. Enemy/allied portrait selection falls back to the
other portrait slot when absent. Colored rings retain allegiance and selection;
icons draw above sites/waypoints. Icons also identify entries in the object list,
refresh with record edits and Undo, and preserve the grab offset during dragging.
Selecting a site or treasure opens its editor in the scrolling Map sidebar;
clicking its visible map label also selects it, including labels shifted around
nearby objects. Labels select without dragging; marker drags still move objects.
There is no separate Sites and treasure page or second object picker. Site
metadata/facilities/shops/allegiance and treasure items/coordinates apply
automatically with Undo; Restore and treasure removal remain explicit actions.
Squad selections show members and levels;
waypoints show route context, with links to their full editors. Add treasure on
map opens the new treasure's inspector immediately.

Town facilities follow the native menu's single facility entry: choosing Shop
clears Witch's den, and vice versa. Existing loaded metadata remains intact until
edited. New town shops start with the seven ordinary consumables; Shop ID zero
cannot be applied as a new shop. The inspector marks unapplied facility choices.
Site changes apply automatically; export before testing. Fresh mission entry loads the ROM's
facilities; a suspended mission retains its previous facility flags.

Map encounters follows map → terrain → encounter. Each terrain row shows its
active creature choices or named squad and member count. Choose creatures,
Assign squad and Edit assigned squad act on the selected row. Creating a squad
from here starts its draft on the selected map version and terrain group.
Choosing creatures can disable the existing squad without deleting its data.
Copy from map explicitly includes or excludes squads; inclusive copies replace
the selected map version's assignments, including clearing absent source squads.
Creature choices remain shared across map versions in the same native group,
while squads apply to the selected version. The page explains shared terrains
and versions before edits. Global terrain mappings, rates and pool expansion
are in an Advanced dialog instead of a second main tab. Dragging to share,
move or swap pools remains available there, with all-map scope explicit.
Global rates leads with a bordered summary of the first encounter check: large,
bold percentages for Area Investigation and In Mission update as counts change.
The existing eight-decimal precision and later-check explanation remain.

Description editing starts with the selected record: Classes, Items and
Consumables show a preview and Edit description button in their inspector.
For an ordinary consumable, select **Assign effect and animation…** to pick a
gameplay effect, enter its amount and preview the four animation frames. Select
gold or pink sparkle, reuse another item's artwork, or keep the current animation.
Choosing a gameplay effect replaces the item's conditions. Keeping the current
effect lets you change the artwork alone. Review the in-game description beside
the amount. The checkbox supplies wording for a fixed effect, or you can keep
and edit the existing wording. **Save** commits the assignment in one Undo step.
On the battlefield, a fixed heal shows the selected member's current and resulting HP.

Click a condition or action in the Consumables overview to open that step in the
effect tree. Select an IF to add to its THEN branch, ELSE to add an alternative,
or **WHEN item used** to add a top-level step. In the overview or the tree editor,
drag an existing effect onto THEN, ELSE or WHEN to move it to the end of that branch.
Selecting an action inserts the
next step immediately below it in the same branch. Each numeric action has its own fixed amount or random range. **Edit effects and conditions…** also opens the tree for adding and moving steps. Base-use
items (1–19, excluding Quit Gate) support nested IF/ELSE, named conditions,
ordered healing, fatigue, petrification cure, revival, level-up, permanent stat,
alignment and luck effects. HP effects can use percentages and numeric effects
can use ranges. Original target scope and consumption stay with the item. Custom
trees are independent per item, with undo, restore, project persistence and ROM
reopening. Special map items, Unity, carried passives, quest items and Pedras keep
their existing game behavior. In-game presentation shows the first applicable
effect; compound effects are not a new animation
system. Untouched items retain native execution, including Heal Pack's internal
native healing-eligibility probe.

**Edit use animation** assigns independent four-frame, 32×32 effects to ordinary use
items and Flag of Unity. Import a sequence or replace one frame from ROM sprites,
ROM attack-effect artwork, Art Library or files. The picker opens on effect artwork.
Choose the four source frames
explicitly for longer sequences. Artwork fits without changing its proportions,
with smooth/nearest resizing and a source/game-colour comparison. Copies and
names are independent per item. Play, Step and Loop preview the artwork. The
game's native movement, fades, result icons, numbers and gameplay timing remain.
Project save/import, undo/redo, restore and ROM reopen retain these assignments.
Pedras continue to use full combat attack effects; ordinary combat scroll
activation is outside this menu-visual feature.

Consumables shows ID, Name and Price. **Advanced** shows the original metadata
columns and, where applicable, the original ROM values and their description controls.
Record tables and one-line name pickers display game line breaks as spaces;
the stored names and multiline class-name editor retain their original text.
Classes and Items use matching New… / Copy… button order and dialog titles.
Class attack fields and combat/advanced action selectors open the selected
action's shared description. Dialogs validate drafts before Save, support Cancel
and restoring the original, and commit one Undo step. New class IDs use their
expanded description indices. There is no standalone Descriptions tab;
description changes still use the same project text banks and Undo history.

The editor now also bundles the complete accepted pure-C source library, with
per-source provenance and dependencies. Imported source availability is distinct
from active use; existing animation and gameplay adaptation baselines remain
independent. This source import introduces no automatic ROM patches.

## Accepted C integration — 2026-10-09

Save editing and export share the accepted checksum kernels, with expanded
records, Controller Pak conversion, Undo and unknown data preserved.
`game/accepted/gameplay-imports.json` records the save and pursuit baselines.
Routes edits authored orders. The accepted pursuit producer remains available
for research in the source library.


## Accepted C integration — 2026-10-08

Save's Add reserve character and Recruit squad dialogs now accept levels 1–99,
using accepted-derived initialization and growth with the current class/item
tables. Existing atomic Undo, save export/reopening and expanded class IDs remain.
Shop exports compile the full accepted-derived stock function in its original
space, retaining expanded stock and the empty-category guard. Earlier native
shop descriptors remain readable and upgrade on export. Sources are bundled;
users need no Decomp checkout. See `game/README.md` for adaptation boundaries.

## Current checkpoint — 2026-10-07

Combat frame editing shows a numbered thumbnail for every authored frame, including
repeated artwork. The grid wraps and scrolls beside a large preview, beneath the
existing class/action/side/mode/variant assignment controls. Click a card to inspect
it; double-click to paint. Drag one card or use Earlier/Later to reorder. Ctrl/Shift
selects multiple frames for timing, duplicate/delete and artwork positioning.
Drag the artwork in the preview to position the selected frames together. Each
drag is one Undo step; Escape cancels it. The background or middle mouse button
pans, and the wheel zooms. The previous-frame overlay stays fixed while dragging.
Duration changes apply immediately; the previous-frame overlay helps with alignment.
Delete and Ctrl+D work while the frame grid has focus. Playback speed is adjustable;
a green outline follows the playing frame without changing the editing selection.

A fixed ground line and origin cross keep standing feet aligned between frames.
The preview defaults to moving Everything; choose a thumbnail-labelled body or
equipment layer to position it independently. Other layers fade for clarity and
stay fixed. The layer number applies across the selected frames.

The first frame edit creates an independent copy in the same Undo action. Canceling
painting or import does not leave an unused copy. Paint, Layers, Add frame and Copy
artwork are beside the frame tools; Animation tools holds whole-animation copying,
comparison, Art Library transfer and restoring the side/variant's animation set.
Thumbnails and the static preview use common sprite bounds. Playback follows the
original movement, waits and loops; thumbnails show authored order, and sound is
not played. The detailed instruction editor remains under Advanced animations.

Combat animations now provides class, assigned action, player/enemy side, mode,
artwork variant and animation selectors, an explicit Assign button, playback,
frame timing/order/layers and per-frame sprite painting. Existing detailed editors
remain under Advanced animations. Normal assignments retain the existing modes0/1
patch semantics; Blocked is mode2. Linked fixed motions copy both component
programs. Preview selection does not modify the project, and incomplete class
searches disable editing instead of leaving the prior class active.
Class searches show case-insensitive substring matches by name or decimal ID.
**View assignments** lists formation attacks, other configured attacks and all 40 motion slots for the selected side and artwork variant. The two normal modes and the blocked mode have separate rows. When a selector reads another program, the Sequence column shows both numbers. The Sprites column identifies source ROM and project sprite objects referenced by the program. The optional import name comes from the saved project. Older imports can still be inspected when their names were never recorded. Choose **Show in editor** to preview a row. Importing Idle changes the selected Idle motion only. Its variations have their own entries.
One Export menu provides selected-frame PNG, animated PNG, numbered PNG sequence
ZIP and WebM. Animated exports follow preview playback, including movement,
waits, state changes and opacity at the selected speed, through one cycle or end.
They share stable transparent bounds and include project artwork and equipment;
live playback, project and Undo remain unchanged. ZIP contains one PNG per step
plus timing and origin metadata. PNG/APNG/ZIP need no external encoder. WebM uses
installed FFmpeg (`libvpx-vp9`) on PATH. Editor guides, onion skins and sound are
excluded; WebM color conversion can change RGB values.
The animation choices contain combat selector targets and the fixed combat
motions, including private attack assignments; unrelated bank poses are excluded.
Action descriptions are edited from Classes rather than this animation page.

Army artwork shows copied/new classes individually and separates both facings on
first edit. Legacy boss labels are restored without changing ROM names. Save's
front/rear display is corrected; the enemy boards already used front cells7–9.
The live development folder is native/live; package.ps1 -Live updates it without
a ZIP and refuses to replace an open live executable.

Focused class-name/Save, Army isolation/shared editing, combat artwork, guided
animation/linked-motion/pixel/Undo, existing sequence editing and full desktop
workflows pass. Real-ROM Army and animation exports pass allocation/reference/
checksum validation, project persistence and reopening. The live folder passes
isolated startup and bundled compile/export/reopen. Captures were inspected.
No new emulator session or complete in-game combat acceptance is claimed.

Boot/runtime correction: exported class relocation now preserves the original
BSS clear and protects persistent data during the lower title/new-game heap reset.
Old native exports are repairable by re-exporting. The reported black screen was
reproduced; a one-word write watch then identified image decompression overwriting
class data after the earlier partial repair. Focused entry-point execution and
normal/title heap checks now pass, as do original-export repair and source rebuild.
Project64 cold boot now passes the new-game ceremony into the throne room, with
correct portraits and the entire persistent data allocation unchanged. Later gameplay
and custom encounters are not covered by this focused boot/cutscene check.


Encounter authoring update: Copy Class replaces the longer copy label. Advanced
fields distinguish name pointers, unknown class bytes, combat LCK and partially
known anti-dragon item flags. Global context labels are corrected; mean waits show
0–10 eligible moving squads per terrain with an explicit cadence assumption.
Rewards use the shop's ROM-icon modal. Fixed terrain rows accept draggable Pool
1…32 tiles; the palette shares assignments, row dragging moves/swaps them, and
pool/custom-squad labels follow the current mapping. Add pool expands all scenario
groups and compiles/reopens through the maintained selector. New pools are empty.
Custom squad additions no longer reuse occupied cells, gear choices are filtered,
portraits follow dragging, and small windows scroll instead of overlapping cells.

Focused workflows pass for these controls, Undo, import and formation/layout.
Eleven pools without custom squads and 32 pools with a last-pool squad pass project
folder/archive, compilation, allocation/checksum validation, export, reopening
and repeat export. Exported selector checks pass both pair sides and squad capacity
refusal. Existing custom-core checks pass. Portable 20261007-164441 passes isolated
startup/export/reopen and bundled recompilation of the 32-pool candidate. No new
full-game validation or measured encounter polling cadence is claimed.



Authoring refinements: Promotion supports explicit bidirectional family links,
an editor feature not used by retail. The section appears last in Promotion and
explains splitting Male into Warriors and Spellcasters with separate icon tabs;
linked groups share manual-change destinations while masks, behavior, discovery,
stats and equipment still apply. Automatic death/attack transformations remain
separate and are explained in the panel. Items has New item (blank accessory)
as well as copy. Shop stock filters use the first ROM icon in each type; the
stronghold picker lists every stronghold by scenario and follows the selected
shop. Refreshing lists retains view positions. A dropdown accepts wheel selection
changes only after an explicit click, until focus moves elsewhere. Hovering or
automatic/keyboard focus leaves the wheel available to scroll the page; open
option lists still scroll normally. Unfocused numeric controls also ignore wheel
edits. Custom rewards are edited independently under leader-based
squad names, with numbering for repeated leaders. Both squad editors support five
individual members; Scenario export extends the original follower-cohort format
when needed. Talk affinity has an explicit heading for neutral encounters.

The Map tab places new treasure with one click and one Undo step. Routes has a
squad/start selector and clickable behavior summary above the detailed node,
condition and group editors. Town objective/type fields explain their scope;
Treasure/Mine capability flags are marked advanced because their full gameplay
effects are unverified. They do not author hidden map treasure records.

Focused UI checks pass for creation/Undo, filters/assignment/scrolling, independent
squad rewards, routing and treasure placement/export/reopen. Existing item and
family export checks pass with blank items and linked families; the 256-class
family-data check passes. The existing five-distinct-class custom-constructor
and insufficient-capacity checks were reused. No full-game boot is claimed.
Portable: native/dist/LordlyCaliber-0.5-dev-20261007-102207.zip. Its isolated startup,
user-time compilation, export/reopen and source-preservation check passes.


The Items workspace now creates equipment IDs through 510, with independent
names, descriptions, icons and weapon appearance entries. Project folders,
archives, Undo, repeated export/reopen and original save-codec checks pass.
Shops now grow through ID 255 and attach/detach through Shops or Scenario Sites;
the stock picker shows ROM/project icons in a modal. Site facility bit 1 is labeled
Witch’s den. Terrain IDs include known names; global branches use In Mission and
In Area investigation. Reward classes used by pools/custom squads sort first.
Custom formations use square ROM portraits, drag movement/swapping and Front
at the bottom; Enabled and configured Talk rules have explicit labels/help.


Inherited scene launch is now implemented: current event bindings choose the
predecessor chain, shared Actors/dialogue/scenery survive entry, and ending callers
select the branch leading to the chosen resource. World, room and both ending
paths complete and reproduce their frames when seeking backward. Event assignment
and Undo/Redo refresh the launch context. Room scale, explicit Actor height and
Stage prop program resets are connected to native execution. Earlier milestone
notes below retain their historical limits; these launch gaps are now resolved.

Joe deferred revision 1 on 2026-10-06 and accepted the existing editor map
alignment for now. Neither is a blocker for completing the current revision 0
rewrite. The subsequent code audit found additional revision 0 gaps: complete
animation sequence import/replacement and comparison/batch movement; cutscene
playhead-linked authoring, named template replacements and playback-input import.
The earlier revision-1-only blocker report was incorrect. Implement these useful
workflows rather than broadening map calibration or validation infrastructure.

Complete Sprite studio sequence import/replacement now prepares every frame with
shared sizing/placement and color reduction, retaining durations and destination
control instructions. It creates a private copy when needed and commits one Undo
step. Cancellation or rejected instruction counts leave the project untouched.
Focused desktop/project/source-export/reopen check passes (2.3s), including exact
two-frame colors and placement; pose alias/control-loop check passes (7ms).
Evidence: `build/Release/sequence-batch-{ui,controls}.txt`.

Class-to-class pose copying now transfers independent layers/sprites, equipment
selection policies and optionally source control/dependent poses. Copy art and
Copy art and duration operate on one chosen frame. Side-by-side comparison uses
a common origin, scale and clock; native pose preview now exposes automatic fit
with stable origin as default. Batch translation covers selected frame rows or
checked poses, all layers or one layer, with before/after preview and one Undo.
`sequence_editor_tests copyCompareAndTranslate` passes (7.4s): two equipment
choices, dependent-pose playback, source/unselected-frame preservation, Undo,
copy-duration distinction, common origin and compiled export/reopen. Screenshot
`build/Release/sequence-comparison.png` inspected. The cutscene gaps remain.

Use as template now names an existing scene replacement without allocating a new
selector. Its actors/actions and existing game triggers remain attached to the
same resource. Names persist in the Project, import from browser friendlyName,
appear in preview/catalog and support Undo/Redo. Project names are not inserted
into game script bytes. Existing scene export checks retain all selector aliases
and pass (2.4s); creation/rename desktop checks pass (0.9s); browser authored/wiped
import including replacement names passes (8.4s). Logs:
`build/Release/scene-template-{engine,ui,import}.txt`.

Action selection now seeks to the actual reached command, with update/second
labels and an At playhead marker. The PC session's optional observer leaves the
recovered C dispatcher unchanged. Preview traces exclude other resources and
mode-skipped instructions, survive seeking, invalidate future times on input
branching, and respect inherited-entry time zero. Unreached actions report that
limit. `sceneActionExecutionTimeline` passes the five-update wait/next-action at6,
backward seeking, stale-scene rejection and unchanged project; existing
`storyCompleteReplay` completes1349 updates with exact seek samples (17.5s total).
Dispatcher snapshot/continuation checks pass (0.33s). Logs:
`build/Release/scene-action-timing-replay.txt`, `scene-observer-director.txt`.
Add at playhead and Actor dragging now insert native actions at reached boundaries
or split a timed wait while retaining its later deadline. Selected movement actions
update their destination instead. Drag previews preserve grab point/height, Escape
cancels, Control-drag pans, and a placement commits one Undo. The special native
(-1,-1) retain sentinel is avoided for deliberate placement at those coordinates.
Executed exits report pending movement/fade/pan; Hold until finished inserts native
completion queries plus the observed remaining pan duration. Paused motion must be
resumed first. Condition/completion-wait interiors require selecting an executed
action boundary instead of guessing a new branch.
`ui_tests sceneTimedPlacementAndHold classActorCreationControls
sceneActionExecutionTimeline sceneCompletionControls` passes (8.0s). The new flow
checks drag cancellation, class identity/height, update3 placement, unchanged
update6 exit, Undo, warning/hold, project persistence, compiled export/reopen,
identical reopened playback, checksum and master preservation. The added sentinel
field-edit check also passes (2.4s with the same export flow). Logs:
`build/Release/scene-timed-authoring.txt`, `scene-timed-sentinel.txt`.
Playback-input import now accepts browser-schema Actor/input rows, unit members,
scheduler branch, static captures and captured cameras. Inputs remain transient,
are keyed by source asset identity across scene edits, and Clear restores ROM
startup. Invalid JSON, wrong identity, oversize files and unavailable artwork
retain the previous preview. Native movement/seek and unchanged Project/Undo
pass in `importedPlaybackInputs` (0.74s initially). Schema validation is extracted
at build time from the browser validator; Qt evaluates only that pure validator,
not the browser playback runtime. No browser, Node, or source checkout is required.
Callback histories, explicit fresh-launch service memory and captured resume
profiles currently stop with a named adapter boundary; these are still being
integrated. The existing timed edit/export and complete 01FA8BF4 replay pass with
input import added (23.4s combined); `build/Release/scene-input-integration.txt`.
Captured movement-query resumes now restore an actual command boundary and run
only their declared update window. Mode-two inputs check native owner/Actor/job
agreement and supply cameras/projection; current-ROM pose registries are checked
before use. Missing terrain/proximity inputs remain boundaries. Captured bodies
can render with explicitly labeled class-default equipment when army rows are
absent; linked sound still requires its owner when consumed. Synthetic one-update
resume passes (0.77s); existing Graduation capture passes its69-update limit,
observed Actor1 position and exact seek replay (0.81s). Its screenshot was inspected.
Logs: `scene-input-resume.txt`, `scene-graduation-input.txt` in build/Release.
Captured continuous playback now imports dialogue context/text speed and declared
controller/page policy. Graduation resumes eight Actors, advances its dialogue,
and releases at update697; neutral input keeps its dialogue awaiting input.
Held69-update and synthetic import/rollback checks also pass (11.3s combined).
Audio B4 now reads all four indexed gain entries, including the actual closing
fade's index3; original-instruction comparison passes (119ms). Automatic page
acknowledgement is scoped to dialogue and does not skip Director input waits.
Logs: build/Release/scene-capture-dialogue-2.txt and scene-audio-index.txt.
Fresh room-launch input now runs the native camera reset, supplied cast/tint,
controller history and scene services. The existing room fixture reaches its exit
at update3391, with exact backward seek and background omission. Native0x57 now
implements the controller-mask wait; A/B controls work outside dialogue. Imported
automatic choices produce the same two visible outcomes as manual selection.
Input direction/history remain distinct, and playback honors the declared input
window up to30000 updates. Input-owned cast/launch controls are disabled until Clear.
The integrated check passes eight product cases (10 QtTest entries,92.3s), including
timed edit/source-export/reopen,01FA8BF4 through1349 updates with exact replay, and
MainWindow startup. Log: build/Release/native-integrated-scenes.txt.
Specialized research captures with recorded callback outcomes or active inherited
dialogue payloads still name that unsupported context; normal native playback
computes those services directly. These are not required inputs for scene editing.
The final invalid-import context/controls rollback check passes (742ms). Room
controls stay inside the settled layout; its final full-route check passes
(46.5s), and the settled screenshot was inspected. Portable ZIP: native/dist/LordlyCaliber-0.5-dev-20261006-161230.zip, product
commit b1c788a. GUI and CLI rebuilt together. Isolated package startup,
bundled compilation/export, independent class readback, reopening and source
preservation pass (2.6s); browser scene conversion/export/reopen matches all2648
expected bytes (7.5s). Logs: build/native-final-portable-check.log and
build/native-final-portable-scenes.log. No clean-machine or full-game run is
claimed. Nothing was pushed or published.

Preview approximations remain explicit: sample party/terrain where gameplay
context is unavailable, inherited event timing and setup acknowledgement, clear
saved story flags, silent audio and desktop rasterization. Full-game emulation,
Hugo's interactive menus, live save injection and exact hardware pixels are not
acceptance requirements for the editor rewrite.

| Area | Required capabilities | Native status |
|---|---|---|
| Workspace | ROM byte orders/revisions, project folders/archive/import, undo, validation, changelog, safe export | Readable project change review now supports background generation, search, copy and text export relative to the loaded source ROM, with persistence and source-preservation checks. Remaining workspace audit in progress |
| Classes | Complete records, names/descriptions, growth, attacks, equipment, promotion requirements, family selection/creation, new class IDs, dynamic rebuild allocation | Record fields, names/descriptions, promotion, compatibility, equipment-list availability, families and class creation through ID 255 now persist, undo and export through coordinated source rebuilds. Dynamic allocations and reopened-ROM growth verified; full-game validation and remaining feature audit pending |
| Items | Equipment creation, names/stats/prices/resistances, packed growth, descriptions, preserved raw fields | New IDs 278–510, independent ROM artwork, dynamic record/name/description allocation, dependent pickers, Undo/project/save/export reopening implemented and checked. Original-ID scripted effects stay with their original IDs. |
| Shops | Original shops plus new shops through ID 255, stronghold assignment, equipment/consumable inventories, expanded capacity and reopen | Search, add/remove/reorder, copy/restore, undo, project persistence/import and source-built export implemented. Supports 50 equipment/30 consumables in the original RAM arrays. Export/reopen and instruction checks pass, including empty stock; full-game validation remains |
| Consumables | Values/descriptions, base-effect trees, rebuild ownership | 45 price/metadata records, ten legacy magnitude/range models, and independent base-effect trees edit, undo, persist, import and compile/export. Trees support nested IF/ELSE and ordered healing, fatigue, petrification removal, revival, level and stat effects. Legacy stat ranges remain shared; authored trees are independent. Special map, passive, quest and Pedra behaviors retain their source. Export/reopen and instruction checks cover ordinary and expanded armies; full-game validation remains |
| Encounters | Pools, terrain/scenario/global rates, custom squads, persuasion/retreat/rewards/card text | All 45 pools, 32 terrain rates/slots, global and independent scenario rates, weighted class rewards, and custom squads now edit, undo, persist, import and compile/export, including added class IDs. Squads support independent members/equipment, formation, card text, persuasion, retreat and rewards. Selectors and callers rebuild from source; the custom runtime uses reclaimed resident memory within 4 MiB. Full pools decline custom encounters before spawning. Full-game validation remains |
| Scenarios | Enemy squads/formations/equipment, placements/routes, triggers/treasure/towns, added squads | Squad/cohort records, equipment, formation, base levels, placement, drops, supplies, added squads, movement nodes, conditions and groups edit with undo, persist and rebuild/reopen. Browser imports preserve these edits and explicit level intent. Global site metadata, per-scenario allegiance and treasure edits/additions also persist and compile/export; original collection links support independent scenario resources. Class-size/capacity changes receive cross-feature checks. Unknown extended gates are preserved; original condition identities cannot yet be deleted because mission scripts may consume them. Browser imports also preserve site/treasure edits and shared-resource semantics. The coordinate map supports selection, field navigation, route links and undoable movement, with ROM imagery alongside. Calibrated current-ROM terrain overlays now cover49 of57 image selections with an optional view toggle; eight uncertain image/reference matches retain the separate preview. Site lists now follow the original initializer count, exposing all six initial sites in key64 while preserving its one-row header. Dynamic special placements, alternate-overlay key54 and full-game validation remain |
| Cutscenes | Resource catalog, native scheduler/cast/camera/rendering, seeking/selection, actor/action/dialogue editing, new/wiped scenes, events/backgrounds, export | Native Director directory/stream reader, C condition scanner and bounded C dispatcher control core implemented; 51 original-MIPS control comparisons pass. Continuation ownership, scene replacement and explicit launch translations are implemented and checked. All 1,498 streams preserve 193,771 commands; CLI inspection works. Searchable desktop scene/image catalog and command fields with insert/remove/restore, undo, project persistence and compiled dynamic resource export are implemented. Background preview and dialogue navigation consume edited commands. A dedicated current-ROM background selector now supports preview-before-apply, restore and undo for qualified room and fresh environment launches, preserving every other command;172 original-MIPS selector checks and four scene rebuild/reopen checks pass. All 1,998 game event launch sites support target assignment, restore, undo, persistence and compiled export, including authored scenes and short launches. Blank scenes from current-ROM setups, duplication, naming and removal of authored scenes after static transfer and event reference checks support undo, persistence, compiled export and reopening with stable authored identities. Both dialogue archive tables support source editing, new entries, restore, undo, persistence and source-built ROM export with dynamic allocation. BF navigation and standalone native dialogue playback use edited text, stepping, input, script resume and current-ROM artwork. Resume editing with a clean source ROM and saved `.lcproject`. Converted native scene snapshots retain their edits. Unconverted browser scenes and browser-exported ROMs are unsupported. Shared window tracking advances within ScenePlayback. Native 64/K/B5/HUFF/raw previews preserve signed layers and frame/palette banks; all 366 images and the six-part composite checked. Asynchronous decoding, layer selection/visibility and zoom work. Actor bodies, entrance/return presentation lifecycle, poses, height, scale/opacity, cameras, projection, fades and resumable update ordering now have native execution components. Manual Actor channel assignment and the automatic layer divider execute before movement, preserving native boundary rules and release behavior. Mode-zero transform keyframe resources and completion queries execute with native integer interpolation, verified against all 61 populated resources. Packed channel/background matrices and clipped projection now drive an isolated transform preview with command navigation, channel selection, playback and backward seeking. Mode-zero Actor main and shadow matrices preserve native packed intermediate steps, camera roles, facing and shadow-height modes, with atomic pool preparation and 468 original-instruction comparisons. World main and two-shadow matrices, camera basis, light modes, terrain-height input and depth attachments also have atomic preparation, matching 732 original-instruction cases; the inspector supports both placement paths. Depth queue construction and the original tie-sensitive sort now agree across 648 instruction cases; mode-zero per-channel shadow/main/object pass selection matches 288 original-driver cases. Mode-two shadow, Actor and world/projected-object pass selection matches 192 original-driver cases, including independent shadow opacities. Ordinary and class-body layers now project through native matrices with primitive color, opacity and shadows; a reference-camera placement inspector supports command navigation, layer controls and seeking. Native tint and material color programs now consume separately retained color/alpha textures, with command state and inspector color controls. Sampling, coverage and blending remain approximations. Composed Actor passes now join queue selection, matrices, draw-driven material updates and the native world environment gradient, with atomic rollback. The Scene playback panel executes current edits with step/play, cancellable seeking, draw snapshots and explicit reference-stage assumptions. Missing scene services pause. Layered backgrounds retain original channels and native image geometry, with all31 groups loaded and room occlusion checked; world backgrounds and regular sprites now use native orthographic matrices and common-launch camera defaults, including projection pans and independent foreground selection in the engine. Layered scene sprites now render before each channel’s Actors with verified packed transforms and overlap/seek checks. Orthographic Stage props now retain normal/randomized placement, draw-driven pose updates, three image-relative depth phases, intensity textures and exact desktop seeking. All 80 selectors render with 116 flat and 102 perspective instances. Perspective props retain world depth ordering, separate screen positions, below-ground pose changes and scrolling materials; original record/matrix and desktop seek checks pass. Authored scene-color transitions now reach layered backgrounds, sprites and mask-selected world images/props with exact desktop seeking and original mask-routing checks. Captured-frame sepia/restore transitions now render with native timing, persistent vignette, source color conversion, resource restoration and exact desktop seeking. The special black pass and conditional Actor crossfade now retain original first-match selection and opacity behavior. Sepia setup and Actor color selection now preserve ordinary image-cache behavior, repeated conversion, expiry and seeking. Linked secondary bodies now follow their primary before matrix preparation and depth sorting, verified against 240 original prepasses. Body layers now use native equipment-child and item-palette selection, replacement frames and warm tint; scene rendering consumes actual appearance rows. Scripted image pan/zoom executes recovered timing with explicit image context, retargeting and snapshot replay; the launch-selected source, native vignette constructor and image compositor now render with pan and exact desktop seeking. Image transitions now retain native interpolation, three trail matrices, alpha aging, query timing and draw order. The image owner renders special sprite records800/801 with the enclosing channel transform; their launch creation remains open. Dynamic launch context, gameplay lighting and special sprites remain incomplete. ScenePlayback connects supported stages with explicit pauses at missing domains; terrain data, other scene services, complete native scene playback and structured timeline authoring remain pending. The native Actions inspector adds, removes and reorders complete actions at checked script positions and edits creation/state/movement, turns, room channels, release, cameras, fades, scale/opacity and recognized waits. Shared counter waits shift later deadlines consistently when added, edited or removed. Complete dialogue actions retain linked window IDs, placement/portrait fields and direct text editing; their lifecycle and source export/reopen checks pass. It supports these edits with game-unit coordinates, shared selection/undo, project persistence and source rebuild/reopen; control compounds and unknown words remain intact Ordinary sprite creation, pose changes and release now have Actions fields with independent slot allocation, current-ROM pose checks, live preview undo and source-built export/reopening. |
| Art/animation | Portraits/item/army/combat sprites, frames/layers/sequences, pixel/asset import/export; current animation patch semantics | Native 0x5554 sprite decoding, child deltas, palettes and alpha implemented; 22,867 actor variants checked. Current-ROM bank/pose/frame reader and layer assembly cover all 68 cutscene banks, 2,275 poses and 5,696 frames. Compiled C animation-key resolution agrees with 4,620 original-MIPS cases. Ordinary C pose scheduling passes 54,600 original-MIPS invocations; independent 2D scheduling passes 55,040. Desktop selection, stepping, seeking, adjustable playback and layer inspection work for ordinary actors, class bodies and 2D sprites, with opacity and source-adapted sepia. Class-body assets and execution pass 108,900 resolver and 141,064 sequencer comparisons; body initialization passes 675 cases. Sprite lifecycle, native draw-pass selection, transform arguments and primitive color are implemented. Actor tint/material commands and render-driven color updates now match 3,600 original-instruction snapshots, including masking and cleanup. Linked sound requests preserve native arguments; final audio, equipment drawing and complete scene rendering remain pending. Item-icon models, browser/native project persistence and source-built dynamic ROM export/reopen now pass checks for both packs, all 321 images and coexistence with expanded Classes; native icon painting, palette selection, PNG/library transfers and quantized assignment previews now work with undo and project persistence; portrait models, browser/native persistence and source-built independent resource/class-selector export now pass reopening and growth checks; portrait painting, quantized image preparation, library/PNG transfers, undo and edited-project dialogue previews now work; Army atlas models, missing-plane creation, project/browser persistence and source-built paired-resource export now pass pixel, original-MIPS, class coexistence and allocation-growth checks; Army exact-index painting, dual-palette preview, missing-plane creation, PNG/library assignment, undo and persistence now work; dynamic model slots through 63 and source-built class assignments now support new classes, with authored artwork retained when cloning; combat artwork models, descriptor-local edits, dependent-frame preservation, project/browser persistence and source-built dynamic export/reopen now pass checks; combat descriptor/child browsing, exact index/opacity and combined painting, PNG/library transfers, image preparation and undo now work; staged artwork now reaches composed pose/scene previews with immediate undo and exact seeking; new classes now inherit all five class animation tables, with dynamic resource/C export and original-loader/selector checks; native class animation-set copying, body routes, speeds and default action selectors now edit with undo and source export; Normal/Blocked override models now support browser/native imports, source-built installation/removal and template inheritance; native override controls now edit and undo with class inheritance and project persistence; current class animation assignments and Normal/Blocked overrides now drive pose/scene previews with new-class rendering, shared undo and deterministic seeking; the shared descriptor directory now relocates and expands through 4095 entries with all six original loaders and new-class export checked; private per-class/body descriptors now persist, preview, clone to new classes and compile/export/reopen with allocation ownership; native private-copy controls now edit timing/frame order with shared undo and synchronized equipment/projected preview; private frame layers now edit sprite selection, position, dimensions, flips, scale and order with live preview and undo while retaining shared frames; wide equipment markers now rebuild within the original code allocation and preview correctly; private frame image imports from PNG/JPEG and the sprite library now append independent resources with native preview, undo, project persistence and source-built export/reopening; ordinary-body private attack copies now assign Normal/Blocked selectors with atomic undo, saved prior-assignment restoration and source-built export/reopening; linked-body private attacks now retain independent primary/companion programs with C rebuilt into the original function allocation, native preview, undo, project persistence and source-built export/reopening; fixed-pose private attacks and wide companion self-transfers now rebuild from C within the original code allocations, with matching native preview and export/reopen checks; leader normalization now rebuilds in its original allocation and preserves registered primaries while excluding companions; equipment artwork and item-layer policy now copy with animation sets and new classes, edit with undo, and rebuild their original selection blocks with native preview/export checks; body construction and fixed-pose policies now copy with animation sets and new classes, edit with undo, and rebuild their original runtime allocations with native roster/entrance parity and legacy-export upgrades; browser private-sequence schemas one through four now convert copied pixels, layers, timing, deleted frames, alternate body children, idle recovery and ordinary/linked attack assignments with project persistence and compiled export/reopening |
| Sprite workspace | Reusable assets, pixel tools, layers, transparency, undo, PNG/JPEG imports and exports | Native RGBA assets, frame/layer editing, paint/fill/erase/selection/move, transforms, clipboard, timing/playback, undo, PNG/JPEG and version 1/2/3 asset import/export now work and persist in project folders/archives. Browser comparisons and desktop checks pass. Artwork tabs support individual game-image transfers and assignment; class/cutscene pose frame lists now copy with independent layers, timing, source variants, undo and project persistence. Prepared PNG/JPEG import into selected layers preserves placement, partial alpha, hidden RGB, undo and project persistence. Cancellable MP4/H.264 video export now uses Windows media services, preserves frame timing and supports scale/repeats/background, with independent decode and desktop checks. Lossless transparent animation export uses APNG with exact pixels/timing, finite or continuous looping and independent decode checks. Used-color browsing now covers layer/frame/sequence scopes, hidden RGBA, background collection, cancellation, paging and exact paint-color selection; game artwork preparation now offers optional ordered color dithering while full-RGBA workspace imports retain exact pixels |
| Save editor | Supported save formats/slots, characters/stats/equipment/inventories/Goth/Chaos Frame, valid save export | Native/word-swapped and expanded SRAM, raw RDRAM/libretro and RZIP load with slot validation. Characters, independent classes, full-width stats/equipment, inventories, Goth/Chaos Frame and calendar edit with Undo/export/reopen. Regular battery squads support formation, Unity/tactics, stock-aware supplies, ordinary/Soldier exchanges and reserve transfers, leader changes, creation/disbanding, legion creation/disbanding, follower detachment/joining, and coordinated legion movement/capacity. Original-MIPS and desktop checks cover these workflows with immediate Undo-backed edits. Current-Class export checks refresh affected regular-slot squad/legion movement and reject formation/carry/command conflicts before atomic writes. Regular slots also create level-one reserve characters from current class rules and remove unassigned characters. Active-state membership and raw time/progression/location semantics remain incomplete; no emulator injection. |
| Tools | Experience weight, Chaos Frame, luck, alignment, attack stream split | Experience size-weight scale now edits with undo, persists, imports browser projects, assembles maintained source during export, reopens and restores retail bytes. Unknown code is preserved. Chaos Frame now toggles with undo, persists/imports, assembles its maintained source and ROM-derived artwork during export, migrates packed version 3, restores retail code and reopens. Its existing Expansion Pak requirement is explicit. Luck and six-row Alignment also edit with independent undo, persist/import, assemble maintained loaders/renderers and current-ROM fonts, migrate current legacy modules, restore and reopen; unknown owners stay untouched. High Attack now edits, persists/imports, compiles maintained source, migrates v21 and restores/reopens with guarded overlay/context lifetime checks. It remains explicitly experimental, Expansion Pak/Project64 Interpreter only; full-game validation remains |
| Delivery | Reproducible current dependencies, portable Windows ZIP, notices, clean-machine validation | Bootstrap, package and isolated-environment checks implemented; clean-machine validation remains |

Promotion compatibility: native loading recognizes and validates the earlier
direct-loader OBSG-v2 export, reads its actual requirements, and migrates an
edited table to the source-built family resource. Unchanged exports retain the
existing bytes. OBSG-v1 shared-DMA redirects remain unsupported and are explicitly
rejected by the promotion loader; it does not silently show retail requirements.
The Compatibility category dropdown names the original category bits separately
from Class family. Common combinations include Male + Female; Custom combination
edits all eight bits by name and preserves uncommon combinations with Undo.
New class starts with family None and Male compatibility, stated in the dialog.
Character compatibility is explicitly described as a separate eligibility filter,
not family assignment, with Lich's family None / Male + Female example.
Retail family numbers display descriptive names (Male, Female, Angels, Undead,
Hawkmen, Dragons, Wyrms, Griffins, Hellhounds and Golems) in Classes, UI and Icons,
and change summaries. Generic labels in older projects resolve the same way;
stored catalogs, family IDs and user-authored names remain unchanged. Lich is
the only retail class with combined Male + Female compatibility; it has family None.
Assigning a family's own icon still selects its independent List Classes tab.
The Promotion and Overview panels resolve each class's creation default through
its existing named-character menu mapping. Troi therefore shows Phalanx's Male
family and requirements; Lurud shows Archer's. Shared settings are read-only with
a Go to requirements button that opens the actual class for editing. Records
without a manual entry show that explicitly and hide unavailable controls;
selection never leaves the preceding class's requirements on display. This
preview describes a newly created character; an existing character's current
class can give different class-change options.

## Additional native capabilities

Placement and movement actions now offer Choose in preview. Click or drag while
positioning to set that action's X/Z coordinates in one Undo, preserving height.
The picker inverts the native forward matrix path for the current Actor, camera
and layer transforms; linked secondary bodies direct users to their primary.
Cancel, seeking, restart, scene changes and incomplete-input guards preserve edits.
`scene_runtime_tests actorPlacementCoordinates` passed (146ms) for world/layered
mapping and source preservation. `ui_tests classActorCreationControls
sceneRoomComposition` passed (2554ms): actual point clicks, cancellation, placement
Undo, independent movement destination fields, visible replay and project reopening.
Existing ROM coordinate export is reused; no new ROM code is introduced.


Actions now expose world Camera pan/zoom and a completion checkbox for movement,
fade and camera pan. Movement uses the native arrival query, fade its completion
query, and camera pan a linked duration gate. Each action and wait remain one unit
for edits, moves, removal and Undo; unknown control boundaries remain guarded.
`scene_action_tests actionCompletion choiceActions insertedWaitTimingAndExport`
passed (4507ms), including real movement/fade/projection completion before the
next action and source-built export/reopening. `ui_tests sceneCompletionControls
sceneChoiceAuthoring` passed (2125ms); duration edits retain their gate, project
reopening works, and the integrated Actions capture was inspected.


New Dialogue actions now create independent text entries and complete window
lifecycles in one Undo operation. A speaker/text dialog wraps 30-character lines
and groups three lines per page, up to eight pages, preserving the browser text
format. Recognized authored lines reopen in this dialog; shared raw text remains
available explicitly. `scene_action_tests dialogueActions` passed (1816ms), with
three real A confirmations for a three-page line before and after source-built
export/reopen. `ui_tests sceneActionInsertion sceneChoiceAuthoring` passed (3359ms):
existing-entry preservation, atomic Undo, speaker/text edits, raw-source navigation,
project reopening and both choice previews. Actions capture inspected after layout.


Two-option Choices now have native Actions authoring, editable option text,
branch insertion positions and branch-aware move/remove. Creating a choice owns
its new dialogue entry and Director block in one Undo operation. Reopened ROMs
recover the native choice layout without editor-only metadata. Preview controls
select either option through the real text interpreter; only its actions execute.
`scene_action_tests choiceActions authoringBoundaries insertedWaitTimingAndExport
 actionOrdering` passed (5278ms), including source-built export/reopen, branch waits,
checksum and source preservation. `ui_tests sceneChoiceAuthoring` passed (956ms)
for cancellation, validation, atomic Undo, options, branch fields and two different
preview outcomes. Existing dialogue/action checks also pass. No natural-game
validation is claimed.


Existing class-body actions now expose class-pair and pose fields with native retain
sentinels, preserved body flags, readable symbolic launch values, undo, persistence
and compiled export/reopen. Generic body creation still requires its launch context.

Mode-2 scene previews can branch on the body-pose cycle query (0x2B). Its first
word selects both the comparison and the actor. The final frame of a looping
pose counts as finished when its timer drops below two. The command editor
also identifies the anchor actor slot and initial pose for mission-briefing
command 0xC2. Playing that construction requires its launch and resource state.

Live Actor inspection shows current class pairs/art banks and XYZ, retains selected
slots across seeking, and navigates to the active script's Actor placement/action
with incomplete-input protection. This is slot-based navigation, not branch provenance.

Dynamic event66/67 scenes expose five paired primary/secondary preview selectors.
They can use the open Save workspace's selected-slot launch cast, with source labels,
validation and sample restore. Project class additions/names and undo reach the
selectors. Launch translations change bodies and dialogue branches while preserving
authored coordinates; these choices do not edit the game army or scene source.
Saved inputs do not rerun the parent event's current-army cast selection.
Scene playback now displays edited dialogue with native text/window execution,
current-ROM artwork, explicit preview names and recorded confirm/choice input.
Window state and input survive seeking and checkpoints. Actor anchors use current
packed drawing matrices; shared-pass cadence and composition remain desktop
assumptions. Automatic Actor portraits now use the recovered lookup with bounds
checks; unsafe ordinary-Actor resource reads require an explicit portrait. Audible
playback remains unfinished.
Scene audio commands now emit native service requests, including deferred program
replacement, gain envelopes and controller writes. Cutscenes runs the source-built
gain and request routers. The preview shows the current volume envelope, controller
commands and the last routed request. A RAM capture at the matching scene's first
script word supplies its initial channels, active voice count and envelope.
Fixed preview inputs apply when the scene has no entry capture. Story playback
is silent while the resident music sequencer and mixer are unimplemented.

Scene images support native vignette construction, scripted pan/zoom, forward
and reverse trails, and manual direction/zoom controls with animated boundary
indicators. Keyboard/button input is recorded for deterministic seeking and can
be changed after rewinding. Image scenes can select an external launch image for
preview. Map-path ribbons read current-ROM paths and preserve native curve,
endpoint, reveal and release timing; strip texture/edge drawing is approximate.
Reward panels accept an explicit preview item and execute native dismissal/query
behavior with current-ROM names. The unchanged dynamic story01FA8BF4 now runs
through scene release and checkpoint replay. Reward icons now use the current
ROM equipment/consumable packs and native content placement.
Map help, briefing choices and confirmation panels now execute with native
animation, input, handle lifetimes and current-ROM text, including deterministic
seek/replay. Desktop frame/glyph drawing is approximate. Other panel services
and automatic event/army launch context remain unfinished. Roster materialization
now uses adapted accepted C for class/source selection and pose policy, with
native construction and leader normalization; upstream party/Stage building is
still required before the UI can supply these inputs.
Iris close/open transitions now retain captured frames and background layers,
move and release Actor/sprite owners, render the native mask mesh, and replay
across checkpoints. Desktop capture timing and edge blending remain explicit
approximations.
Authored screen crops now advance with native draw timing, retain or release their
final edges, and replay through seeking. The default game scissor is also visible.
The title variant now uses its separate updater and both resolution paths, with original-instruction and desktop seek comparisons. The original primitive-only combiner makes its edge rectangles opaque black even when a texture is loaded. Desktop rectangle coverage is approximate; title menus and the People board remain unfinished.

Dockable workspaces, searchable model-based tables, independent engine API,
background jobs with useful failures, explicit allocation ownership, deterministic
runtime snapshots, and performance measurements on representative workloads.
Unknown game behavior remains identified rather than silently approximated.

Display blackout/reveal commands now use an explicit graphics-completion boundary.
The preview hides displayed output while retaining the underlying scene, reports
blackout in the status line and restores pending state when seeking. Original
request/task/VI-bit comparisons and desktop blackout/reveal checks pass. Hardware
queue latency and PAL scaling remain outside the NTSC desktop preview.

Repeat-briefing confirmation (preset2) now joins end-briefing confirmation,
briefing choices, map help and reward panels. Duplicate-preset completion queries
match native identity rules, and Yes/No labels read the correct current-ROM strings.
Original multi-panel/input/lifecycle and desktop replay checks pass.

Visible scene sprites now join Actors in the live-object picker and rendered-frame
selection. Their identities remain separate, with real draw-order occlusion,
current-state readback, seek retention and action/source-command navigation.

Direct sprite rotation Actions now create or reuse native sprites with explicit
angles, safe source-field preservation, shared undo, visible preview and compiled
export/reopening. Launch-supplied action coordinates remain read-only.

Path-oriented sprites now obtain sampled and resource-path headings during playback,
including the game's angle approximation and linked replacement positions. Original
instruction comparisons and desktop checkpoint seeking pass; missing paths pause.

Sprite path-heading creation and reuse now have Actions fields, current-ROM
reference validation, active-path slot checks, preview/undo and compiled export
reopening. Context-dependent path availability is checked during playback.

Path ribbons now have creation, endpoint and release Actions with native precedence,
independent slots, current-ROM point limits, dependent-endpoint validation, visible
palette/reveal edits, undo and compiled export/reopening.

Image-scene Actions now expose native pan/zoom rates and duration, preserve unused
and symbolic operands, and explain transition prerequisites. Editing, preview,
Undo/Redo, project persistence and source-built ROM export/reopen are checked.

Image transition Actions now expose direction, byte-sized duration and echo tail;
editing, persistence, source-built export/reopen and preview replay are checked.

Image construction Actions now expose native position, signed scales, vignette
opacity, orientation and drawing channel. Construction order, pixel/source
preservation, editing, persistence and compiled export/reopen are checked.

Image completion waits now sequence later Actions against the native finished
state, including echo draining, with counter isolation and export/replay checks.

Normal battery squads now support Soldier reserve creation/disband with native
HP/count/allocation behavior, Unity preservation, atomic Undo and save export.
Direct Soldier transfer/swap and active/suspend lifecycle work remain open.

Normal battery squad leaders can now change with coordinated saved order and
character flags, Unity/position preservation, original fixed-leader and legion
command-type checks, atomic Undo and save export. Legion demotion remains guarded.


Direct saved-squad moves and swaps now include Soldier groups and retain both
squads' Unity, matching the original exchange/commit path. Ordinary reserve
moves still reset Unity. HP, companion state, group IDs and the Soldier reserve
are preserved by direct exchange; native instruction, save roundtrip, UI and
Undo checks pass. Squad creation/deletion, legion coordination and active-state
membership edits remain unfinished.


Saved player squads can now be created from eligible reserve leaders, including
an empty army, with native number/record allocation, appended Army order, leader
flags, initial fields, Undo and export/reopening. Lists display saved squad numbers.
Deletion, legion coordination and active-state membership remain unfinished.


Carried consumables now share owned stock across squads: choices require free
copies, removals restore availability, and ownership cannot fall below assigned
copies. Runtime inventory quantity editing preserves the separate assignment
byte. Original bookkeeping, save export/reopen and desktop workflows pass.


Saved squads outside legions can now be disbanded atomically: members and Soldiers
return to reserve, supplies release their stock, Army ranks compact, and the
inactive slot can be reused. Undo/export/reopen and original native lifecycle
checks pass. Coordinated legion changes remain the next squad workflow gap.

Whole saved legions can now be disbanded while keeping their squads and contents.
Membership labels, order compaction, Undo and export/reopen pass original-code
and desktop checks. Command restrictions follow actual legion references because
original saves retain old commander flags. Individual legion changes/creation
and active-state membership remain unfinished.

Existing legion followers can now detach independently, with native formation
column shifts and derived movement/count updates. All follower positions and
successive removals through a lone commander pass original save-codec checks,
Undo and desktop export/reopen. Adding followers and creating legions remain.

Independent squads can now join existing legions with Soldier-supported capacity,
original squad eligibility and first-free-position assignment. Native assignment/
commit/save, full preservation, Undo and desktop export/reopen checks pass.
New legion creation and command-squad membership coordination remain.

Squad membership and leader edits now refresh affected legion movement/count
inside the same Undo action and refuse changes that would undercut Soldier
support. Reserve creation/removal, exchanges, transfers and leader changes pass
native finalizer/save-codec and desktop workflow checks. New legions remain.

New saved legions now allocate records/numbers, retain complete order, coordinate
commander flags and support adding followers within Soldier capacity. Creation,
reused gaps, disband/recreate, Undo and export/reopen pass original-code and
desktop checks. Product order deliberately avoids the original vacant-slot
writer's duplicate-entry defect. Save consistency and roster lifecycle remain.

Regular battery primary/secondary character-class edits now coordinate formation,
carrying capacity, command roles, squad/legion movement and one-step Undo.
Replacement leader choices refuse non-command classes and incapacitated members.
Native finalizer/eligibility and table-edit/export checks pass. Cross-slot/current-
project export consistency remains under audit.


Dynamic story scenes now select their five class pairs from the current Save
workspace army using native event priority, aliases, HP/status restrictions and
fallbacks. Stored launch casts and manual choices remain available. The01FA8BF4
coordinate/seek workflow and existing complete-scene playback check pass. This
selects preview participants; it does not simulate the event's date/trigger gates.


Party preview launch data now connects class/formation/member bindings and roster
reset to the existing native body/presentation engines. Sample classes and inferred
encounter portraits follow the browser feature, using current class equipment and
animation routes, including new IDs. Source queries, secondary height and projection
reset/countdown now execute; presentation reload ends at the gameplay boundary.
Preserved and caller-selected battle stages use environment zero. Flat terrain and
sample formations are stated approximations. Event predecessors remain separate work.

## Testing and ROM artwork import (2026-10-10)

The native **Testing** tab incorporates the standalone Scenario Seeder without
Python or a Project64 debugger dependency. It keeps the ROM and emulator-folder
pickers, wiki-ordered mission list, Use my army, and Use my save game. Each row's
**Cold boot** button closes the selected Project64 installation, waits for its save
to flush, installs that row's save, then starts the selected ROM. Selecting a row
alone does not write a save. Imported full saves get their own launch row.
Generated world-entry saves retain normal story roads and use the game's
normal entry initialization. Existing saves are backed up before atomic replacement;
slot 2 survives generated seeds and stale suspend data is disabled. Retail seeds
can be installed into expanded saves; either side is upgraded when needed using
the game's save converter. Expanded saves can also supply the tester army. Full-save
installation preserves the supplied file unchanged. Later routes retain the
standalone tool's game-testing limits; this port adds file/readback qualification.

**Edit Tester Army** opens the Save Editor tab; **Use as Tester Army** stores that army
in per-user app data and returns to Testing. Imported and edited army stats are
not boosted again. Settings and edited defaults are not shipped with packages.

Save Editor supports dragging members directly between the left squad boards,
the selected formation, and Reserve. The left boards use the same geometry and
sprite silhouettes for hit detection. Empty-cell drops move members; occupied
member drops swap between squads. A nameplate drop uses the first compatible
empty cell. These changes use the existing atomic save operations and Undo;
five-place size limits, large-unit spacing, carried items, leaders, legions and
pending drafts remain validated for both squads.
Double-clicking a character on a squad board or in Reserve opens a stats and
equipment popup, leaving the squad boards in view. Save commits all fields as
one Undo action; Cancel discards the draft. Empty cells and Soldier groups do not open it;
pending squad edits still need to be applied or discarded first.
The Items table defaults to Stats columns. Its view dropdown also offers Identity,
Resistance, Growth, Advanced and All fields, keeping the full item list available
for comparison. Choosing a field group also opens that section in the side panel.
Classes → Equipment uses a named Locked equipment slots dropdown for the four known
slot locks, including No slots locked and All slots locked. Its explanation uses
Soldier's fixed Short Spear and Half Armor; unknown upper bits remain unchanged.

Scenario **Orders** now starts with commands: Guard, Intercept nearby enemies,
Move, Move and attack, Hit and run, Evade, and Retreat. Destinations can be named
towns/strongholds or map positions, with waypoints movable directly on Map.
These same commands appear in the Map sidebar when a squad is selected. Choose
destination on map keeps the squad selected and applies a complete simple order
without moving its starting position. Replacing a complex script requires the
explicit Replace scripted orders button. Pending choices survive object selection;
Discard restores the current order. Escape or switching objects/tools cancels
picking. A labeled destination diamond, starting-position label and visible route
legend distinguish placement from orders. Pending script replacements show a
preview without changing project data. Advanced route controls scroll at smaller
window sizes; pending step, condition and movement-group fields survive selection
and have explicit Apply/Discard actions. Underlying record changes invalidate a
stale advanced draft with an explanation. Readable route steps are shown outside
Advanced, using town names for known destinations.
Changing an order replaces only the selected squad's starting behavior. Shared and gated
routes are retained, and a private simple order is reused for subsequent edits.
New orders respect the native 16-step capacity; group followers must be made
independent or commanded through their group leader. Original scripts, route
steps, conditions and group settings remain under **Advanced routes and conditions**.
Nearby-enemy commands enable native target acquisition; runtime target/state
checks still determine whether pursuit begins.

Main tabs now include **Art and Animation** and a final **Art Library**. Distinct
outlined buttons enclose the Cutscenes inline red W.I.P label. **Import from ROM**
copies current-ROM or another ROM's actor poses, item icons, portraits, army
sprites, and scene images into the reusable library. A bounded resource-key
loader also accepts native sprite containers; resources needing external palettes
must use their actor/pose selector. Imports retain pixels and independent pose
layers with Undo and project persistence. Game assignments remain separate.

### Scenario starting time and completion items

Scenario Settings edits the native ESET starting hour/minute and the primary
and fallback boss drops used by the completion screen. Changes apply immediately
and share Undo with squad edits. Starting time applies on mission entry; suspended
missions retain their saved clock. Map site selection already edits shared town
names/populations automatically. Export preserves unknown ESET/town bytes.

### Clock and battle rule controls

Scenario Settings has independent day/night duration percentages, global to all
missions (25–400% in 25-point steps). A longer day or night slows the clock
while keeping seconds in the normal 0–59 range, including in a mission save.
Reloading preserves hours, minutes and seconds. The pacing accumulator starts
fresh when the game reloads its clock code. Tools has named tactic alignment contributions
(−5..+5 per kill), movement fatigue and rest recovery rates (25–400%). Eligibility,
night/equipment modifiers, fatigue/HP caps and the native calendar remain. Cycle
rates are rounded to whole native update intervals; they are not real-time timers.
The final alignment limit is independently editable from 0 to 100 points per
credited kill (retail 5), after the tactic, alignment and level terms combine.
Zero disables kill-based changes; total Alignment still stays within 0–100.
Resting restores a separate 0–999 HP per eligible member per cycle (retail 1).
Zero disables HP healing while fatigue recovers. Ordinary maximum HP and native
Soldier recovery stages remain. Live examples show the combined healing amount
and cycle rate: 5 HP at 200% is roughly ten times retail healing before caps.
All controls apply immediately, support Undo and a Retail reset, and persist in
Tools schema5. Exports authenticate code owners, assemble in original allocations,
check exact output, update CRC and reopen. Unknown modified owners are preserved
and their controls disabled.

Tools separates Character elemental affinity (same/opposed percentage points),
Weapon bonus to spells, and final physical/elemental resistance
strength (0–400%). Shared affinity also affects target resistance; Virtue/Bane
alignment terms retain their existing behavior. Fixed-damage branches and minimum
damage are unchanged. Code and tables rebuild within original allocations.
Live examples explain units: weapon affinity 2 changes a neutral magic attack
factor to 102% for a match or 98% for an opposed weapon. Element affinity 4
changes a neutral factor to 104%/96% and adds/subtracts 4 target resistance points.
These are contributions to the damage calculation, not guaranteed final-damage
percentages. The examples update when their controls change.
The Flame sword example separates normal weapon hits (character affinity) from
spellcasting (character affinity plus weapon bonus). The combined spell example
shows the current sum and resulting neutral attack factor. Swords, spears and
other elemental weapons qualify as well as staves; normal weapon hits receive
no weapon-to-spell bonus. Target defense/resistance still affect final damage.
Resistance effects includes a live damage example: 100 pre-resistance damage
against 40 resistance becomes 80/60/20 damage at 50%/100%/200% strength. The current
setting updates the example, including zero strength and the one-damage minimum.

Mission completion Tools expose separate Goth population-bonus divisors below
and above Chaos Frame50, Soldier population contribution, and minimum per captured
town. Wallet/reserve caps and special scenario exclusions remain. Soldier UI
explains native total wrapping; zero contribution and zero minimum disable the
Soldier award. Authenticated source recompiles and restores retail byte-for-byte.


Tools / Training edits each available world-map location's five regular opponents,
price factors and training XP bonus. It previews fees at a chosen player level,
uses the shared formation/equipment editor and Undo, and preserves special story
opponents. Private opponent templates append to the shared library without changing
mission donors; independent members use a source-built constructor in its original
allocation. Tested with native fee/XP execution and original-versus-authored
constructor comparisons; complete emulator training remains untested this session.


Tools also offers a player deployment limit (1–20, retail 10), consistently used
by the deployment menu, available-slot count, Legion check and refusal message.
Reserve XP grants a fixed 0–100 at normal mission completion (off by default).
Assigned, fallen, petrified, Soldier and level-99 characters are excluded; native
class/equipment growth handles one level-up and XP resets to zero. This optional
feature requires 8 MiB RAM. Offline instruction tests cover settlement calls,
member exclusions, register/record preservation, loading bounds and coexistence
with Goth rewards. Complete emulator mission completion remains untested.


Project changes can compare with the opened ROM or a separately chosen retail ROM.
The latter includes supported edits already baked into an edited source, as well
as current project edits. Reports compare decoded artwork and semantic records;
relocated name pointers are not changes. Unknown code/data and the separate Save
Editor document are not interpreted in this report. Comparison never rewrites either
ROM. Named rule, scenario time/reward, training opponent, dialogue and art entries
open their editing controls. Find uses also lists consumers of shared army-board
sprites; an independent class copy stops appearing as a user of the old sprite.

Project review also lists incompatible stored equipment choices across scenario
squads, training opponents and custom encounters. New warnings appear by default;
**Existing ROM warnings** has a separate view. Searches include the item name/ID,
class and location. Opening a warning selects that member's equipment field.
Export review shows the same advisory warnings without blocking export.
Compatibility follows the current class defaults and linked current class, using
the same check as the squad editor. Reviewing does not change equipment assignments.

Tools groups controls into Battle and squads, Training, Mission rewards, and Display
and options. Training formations are checked again when a class size changes, even
if the opponent record itself is untouched.


Native review improvements (2026-10-14): project opening preserves the actual input
ROM identity, including expanded-army runtimes. Pending consumable, advanced-route,
squad-order and event-flag forms survive selection and are resolved before project
save, export or close. Failed/conflicting drafts remain available for review.

Classes has a selected-class Overview with stats, equipment, actions, family,
portrait and direct editing links. Export selects the exact output in Testing;
new project edits and drafts mark it stale. Scenario Test this mission opens the
matching supported story entries without starting Project64. Named links beside
town details, encounter creatures and route steps show the affected missions or
squads. Find uses remains available for item/class/art/shop references.

Map Undo retains changed paint runs and metadata for the affected map, with a
128-operation project history. Previews invalidate only the edited battlefield.
Export reuses verified owned field allocations and collects unused generated model
blocks; unknown original geometry stays intact. Reopening older exports keeps their
unmarked drawing data; only newly tracked generated blocks can be reclaimed.


Current class is the user-facing name for a character's stored secondary class.
Classes / Growth calls the class-definition link Default current class; zero is
shown as Same as this class. It sets the starting current class for new characters
and the match used by supported class/appearance lookups. Ordinary level-up growth
reads the stored current class directly. Changing the default does not rewrite
existing character records. Project keys, IDs and ROM/save layouts are unchanged.

The explanation directly below Default current class explains the nonzero identity anchor used by
manual class changes: it preserves the primary identity while current class changes.
A zero link allows the class change to replace both IDs. The retail Asnabel example
shows 76/76 -> 76/05 -> 76/76 (hex), with his existing named-class menu mapping
restoring his special Berserker class. The help distinguishes Asnabel's special
Berserker record 76 from standard Berserker 06. This is separate from class-data storage reuse.

Classes has a Rename class button beside New class and Copy class. Its dialog
shows the selected class ID and edits the actual in-game name, with up to two
lines, inline validation, Save and Cancel. Renames use the existing Undo history
and keep the selected class visible after sorting or filtering changes.

Copy class starts with the selected class's current settings, including its
leader eligibility, field-map sprite, Army and battle art, equipment, attacks,
promotion settings, personal-name assignment, combat leader bonuses and neutral
Talk scores and groups. Importing a battle animation replaces the selected
assignment. A copied Sword Master can use custom Ronin battle art and still
use the Sword Master sprite when its squad deploys. Existing squads and story
events keep their assigned class IDs.

Field speech uses the speaking character's class portrait, including either
portrait edited under Portraits. In the story dialogue picker, select a custom
class by name for an explicit face, or use the window owner's game portrait for
a roster actor. Story NPC portraits keep their own entries even when their
numbers overlap a custom class.

## World-map road follow-up — source only (November 3)

Overlapping dots share a drawing position in the editor; connections remain
independent. A selected road takes priority when picking a shared dot. Dragging
uses a three-dot neighborhood with fixed outer boundaries. If its two sections
cannot fit the shape without deleting a real corner elsewhere, the drag is not
applied and a short message appears.

Roads support two internal sections of seven bends, 14 total, while remaining one
map connection. They use one availability flag and require no extra Map Location.
The runtime pages each section through the native travel buffer; the drawn road
and travel use the same full path. Version 4 exports store both sections and
continue to read earlier seven-bend exports. These changes and the new regression
cases have not been compiled or run; the current live editor is unchanged.


### Map Location descriptions - pending build, 2026-11-03

World Map now has a description preview and Edit description button for the
selected Map Location. Names and Text includes Location descriptions under
Descriptions and help text. Both edit the same records and share Undo/Redo;
renaming a location updates its label without changing its description ID.
Project persistence, ROM export and reopening are wired through the shared
text banks. Longer text banks can relocate without overwriting adjacent
resources. Native lookup checks passed; compiled/UI/export checks await the
next authorized build. No live update was made.


2026-11-03 follow-up: the affinity groups, local road dragging/appearance merge,
14-bend road paging and shared Map Location description changes above are now
built, tested and installed in native/live. Focused project/export/reopen and
Undo/Redo checks passed, as did exported-instruction regressions. A combined
affinity/road/expanded-description export passed. Full-console gameplay was not
run; overlapping-dot appearance merging remains an editor drawing feature.


2026-11-03 road follow-up: repeated drags no longer retain tiny redundant local
bends until the road stops moving. The editor refits only the edited span while
retaining the grabbed point, distant geometry, three-dot reach and 14-bend limit.
Thirty consecutive model and mouse drags plus Undo/Redo passed.

### Scenario authoring, 2026-11-04

Create scenario connects a new or existing Map Location to a new mission. Choose a copy
of a supported map and squads, a map copy without squads, or a blank battlefield
to paint. Opening and victory templates produce editable event trees, with a
separate completion flag and a connection unlocked after a selected mission.
The expanded tables support 64 additional missions and independent battlefields.
Missions may revisit one of the 40 physical Map Locations, with separate
completion flags and prerequisites. Standard endings retain the native rewards,
undead recovery and Angel Knight/Zombie processing before running the closing
event, then clear completed mission state and return to the world map.

The rule cards and inspector support creating events, adding actions/conditions,
removing branches, and copying rules across scenarios. Supported original comparisons can
receive additional conditions or retain a chosen branch. Project persistence,
undo/redo, export/reopen and native instruction checks cover the workflow.
Town definitions remain shared. Special battlefield donors and full-console
rendering verification limits are recorded in scenario-events.md.

### Expandable Graduation Oath, Gifts & Starting Squads

Accessible from Event Row 1 (`Edit Graduation Oath & Gifts…`) and the Graduation Ceremony
cutscenes (selectors 2, 541, 542), the Graduation Oath modal unlocks full Stock 4 MiB
in-place expansion through matching C: 1 to 12 questions (with inline Odiron prompt and
Magnus `@%7` reply editing and automatic Cutscene 542 / Dialogue Archive 1 export sync),
2 to 8 choices per question, 4 to 16 custom-named archetypes (persisting >4 ranks across
SRAM, Controller Pak, World Map, and Quick Saves via `lc_custom_story_flags[60..63]`),
variable-length gift lists across 1st through 4th place + bonus (up to 64 total awarded
items with dynamic `x2..x99` stack counts), extra starting squads joining at Graduation or
Tenne Plains, and live per-stat net-roll tooltips on the Stat Bonuses table. All expanded
fields are mirrored in `LordlyCaliber-cli` (`graduation.oath` / `graduation.oath.set`).

### Editable attack-effect audio (2026-11-10)

Attacks → Preview / edit attack effect → Edit sounds / timing shows one list of
the original or edited sounds. Import WAV adds a full sound or replaces the
selected part. Copy from sound shows all donor sounds with their parts expanded;
select a full sound or one part to copy into the destination selection. Replace
keeps the destination's timing. Remove and Restore
original are explicit actions. Delays are entered in seconds and rounded to the
game's 1/30-second ticks; original-cue timing can also be retained.
Sound groups can contain multiple sampled parts. Both tables show the parts
under their full sound, with start times and durations. Select a row and use
**Play selected**, or double-click it, to audition exactly that sound or part.
Repeated triggers reuse a full sound; its parts may overlap. Each part can be
replaced from a WAV or donor sound/part, muted, restored or retimed independently.
Part start times are seconds after their full sound begins, rounded to the
native 1/60-second audio clock. Other parts and donor attacks remain unchanged.
Play runs the effect and its sound timeline together, with pause/resume, looping
and a Sound checkbox. Audio decoding completes before playback begins, and audio
output position drives the visual clock. Imported sounds require PCM
WAV, 32 kHz mono signed16, up to two seconds each and256 KB per attack; these
requirements appear beside Import WAV. Projects embed the clips. Exported ROMs
use private libmus/raw16 banks without replacing shared retail sounds. Copied
native parts retain their original samples, pitch and envelope sequencing.
Original class-motion cues remain separate. Classes → Movement Types shows base
speeds in the overview and permits editing base speed and terrain costs.

**Sprites and Portraits → Attack names** edits the 90×15 battle-name artwork.
Attacks → Edit battle name artwork opens the selected attack; Open attack returns.
Pencil, eraser, fill, eyedropper, PNG import/export, Generate from attack name and
Restore loaded artwork use project undo/redo. Imports require exactly90×15 pixels
and reduce opaque colors to the three native shades plus transparency. Preview
uses a sample green tint; combat uses the attack's native element palette.
Renaming through Attacks or Names and Text generates lettering sampled from the
opened ROM's original battle captions, with the matching outline and shadow.
Symbols absent from those captions use the ROM font adapted to that height and
outline. Generate from attack name refreshes labels made by earlier generators;
existing independent artwork is otherwise preserved.
Older project manifests with renamed attacks and no caption field
also generate their missing captions on import. Independent attack captions save
with the project and exported ROM. Both animated battle captions and the action
log shown with animations disabled use the edited artwork. Spell arrays use
their resolved spell's caption. Physical attacks show their artwork in the
action log; their animated playback keeps the original absence of a caption.
