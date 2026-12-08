# Lordly Caliber

Windows x64, Qt 6.12 and C++. Extract the portable ZIP and run
`LordlyCaliber.exe`. Open a clean US Ogre Battle 64 ROM, edit its records or
descriptions, save a project, and choose Build and export ROM. The source ROM
is read-only. The included N64 toolchain compiles game sources and edited data
during export; no Decomp checkout is required.

Agents can inspect game code and assets, operate the editor, create project-owned C or
assembly patches, and build a ROM with `LordlyCaliber-cli.exe`. [Agent CLI guide](docs/agent-cli.md)

Repeat exports reuse unchanged compiled C and data locally. The first export
populates this disposable cache; subsequent exports compile changed units and
run the normal ROM allocation, reference and checksum checks. The build report
shows how many C units were reused.

Building from source? Follow the
[Windows build instructions](https://github.com/rempred/LordlyCaliber#build-from-source-windows-x64).
The repository does not contain a `native/live/` folder. After compilation,
`native/tools/package.ps1 -Live` creates it with the editor and runtime files.
Close the editor after saving your work before updating that generated folder.

Project edits and unfinished animation/sprite dialogs are backed up automatically
about once a minute. **File → Recover unsaved work** restores a snapshot using
the original source ROM. The editor keeps two snapshots per session, at most ten
overall, within 128 MB including a write in progress. Snapshots never contain a
ROM copy. A snapshot larger than 64 MB is skipped with a visible warning; the
previous snapshot remains. Older snapshots expire after 14 days when another
backup is written. Saving or deliberately discarding a project clears its recovery.
Painting, frame layers, animation copy/translation/import, sprite creation/resizing
and image-placement previews are included before Apply is clicked. Recovered
unfinished edits are named in Undo history; Cancel removes them from the next
snapshot. Other unapplied forms, invalid text and Save Editor game-save changes
must be applied or saved separately. **Help → About Lordly Caliber** shows the editor
version and copies version details. **Help → Open crash logs** opens the local reports
folder. Share the matching `.crash.txt` and `.session.log` when reporting a crash.
These files rotate; nothing is uploaded automatically.

**Rules and Balance → Status effects** controls Poison's attribute penalty, Power Up/Down's
per-application strength, and Sleep/Paralysis recovery. Recovery can use retail
Luck-based checks or a fixed 0–100% chance. Sleep also uses that setting for
eligible physical-hit waking. Petrification is explained without inventing a
timer; effects without natural recovery retain their existing cure behavior.

Open, Save, Build and Review are at the right of the File/Edit menu bar. The
workspace tabs and their section tabs remain below it. Advanced animations uses
the selector at the right of the Art tab row to choose its editing tool.

Data tables support **Copy selection** (Ctrl+C), **Copy with column names**
(Ctrl+Shift+C), and **Export CSV…** in their context menus. Classes, Items and
Consumables also have an Export CSV button beside search. Select cells with
drag, Ctrl or Shift; paste into a spreadsheet as a grid. CSV includes column
names and all filtered rows, using the visible columns and current display order.
Choose Stats, Growth or another column view before exporting. Files use UTF-8
with a byte-order mark for spreadsheet compatibility.

**Combat Animations**: choose a class, named animation, Player/Enemy side,
mode and artwork variant using the selectors at the top. The preview sits
beside its frames. Select a frame and choose **Edit sprite…** to paint, or
**Replace frame…** to change its artwork while keeping its duration. **Add frames…**
inserts after the selected frame; choose one or several source frames. Both use
the same **Game animations**, **Art Library** and **Files** choices, with a result
preview before Apply. Duplicate, Delete and drag-to-reorder work directly in the
frame list. Empty animations offer Add frames and Create animation.

**Replace animation…** replaces the whole sequence (or **Create animation…**
for a new class). Import PNG frames, an exported frame-sequence ZIP, a sprite asset,
another class's named animation, or Art Library. Cancel leaves the project unchanged.
File and Art Library imports have an **Original / Game result** comparison and a
separate **Animation preview**. Choose a frame to compare its source artwork with
the exact converted sprite pixels. **Dither colors** mixes nearby shades to soften
gradient bands; it can make pixel art look grainy and is off by default.

Use **sRGB** for artwork. Embedded color profiles are converted automatically;
images without a usable profile are treated as sRGB. The game does not read color
profiles: it stores 32 levels each of red, green and blue, plus separate
transparency. Both comparison panes use the normalized sRGB source, with game
color reduction applied only on the right. Source files and library assets are
not overwritten by importing an animation.

**Advanced assignment** shows controls for assigning an existing animation.
**Advanced** contains frame layers, comparison and restoring an entire animation set.
The import dialog identifies the affected side and artwork variant. Frame files use a
fresh sequence, preserving imported timing and origin without doubling baked
movement. Class copies include movement, sound and loops; equipment follows the
destination class. Normal assignments cover game modes 0 and 1; Blocked is mode 2.
Frame and sprite edits automatically create an independent class copy. Select a
frame to change timing/order, edit layers or paint; Play resumes sequence playback.
Edit duration directly below each thumbnail. Type ticks and press Enter, or use
the arrows. Restart shows the selected sequence's first frame. The animation
selector includes defensive reactions, status effects and recovery, death, all
native motion slots and all named actions. Unidentified slots are labeled by
number; empty slots offer Create animation.
Type part of a class name or its ID to see matching classes, then choose a result.
**Export…** offers a selected-frame PNG, animated PNG, frame-sequence ZIP and WebM.
It also saves the selected frame or one cycle of animation playback to Art Library.
Library playback preserves the selected preview speed when imported again.
Animated exports run the same interpreter as Play, including movement, waits,
state changes and opacity, at the selected preview speed. Capture starts at the
beginning and stops at the end or after one cycle. Every frame uses a common
transparent canvas; editor guides, onion skins and sound are excluded.
The ZIP includes one numbered PNG per playback step plus timing and origin
information in `animation.json`. PNG, APNG and ZIP need no extra software.
WebM requires FFmpeg with `libvpx-vp9` on PATH; its video color conversion can
slightly change colors. PNG/APNG preserve exact rendered pixels.
The prior detailed controls remain under Art / Advanced animations.

Art / Army sprites lists classes separately. Editing shared artwork automatically
copies both facings for that class, leaving others unchanged. Shared-model editing
is available explicitly in the advanced view. Legacy boss labels identify classes
without changing their in-game names. Save and enemy formation boards both show
cells7–9 in the front row.

Classes and Items provide
record editing, descriptions, undo, project persistence and source-built export.
US Rev 0 Classes also provides promotion requirements, family selection and
creation, compatibility masks, and new classes through ID 255. Choose New class
for fresh gameplay settings: 1 HP and 1 in each base stat, no equipment, attacks,
family or stat requirements, and alignment range 0–100. It initially uses Knight
artwork and animations, which can be changed in Art. Copy Class
remains available to copy a class's records, appearance, requirements and
description. Create and assign family creates an independent family containing
only the selected class. Choose its class-change rules directly: within family,
within family plus Lich, within family plus Lich/Vampire, or no manual changes.
Other members are assigned through Class family; compatibility, stat, equipment
and story requirements still apply. Rebuilds grow the owned tables and description resources, rebuild
their game readers, and install compatible save conversion within the 4 MB RAM
layout. Scenarios, Cutscenes, Art, Sprites, Tools and Save workspaces are also
available. Revision 0 is the implemented rebuild baseline. Revision 1 currently
offers basic records and text; its remaining browser workflows, including Shops,
Scenarios, encounter overrides and the Chaos Frame counter, still need porting.
Full-game boot and hardware memory/device behavior remain unverified
by the isolated instruction and save-file checks. Imported unsupported sections remain
in the project and block export so they cannot be silently dropped.

To resume editing, choose **Load ROM** and open the same clean, unmodified ROM
you started with. The exported ROM is the copy you play in an emulator.
Choose **Load project file** on the toolbar to open
a `.lcproject` or `.json` project. For an older project folder,
select its `project.json`. **Save project file** saves a `.lcproject` ZIP bundle
(containing readable `project.json` plus deduplicated binary files under `media/`,
with `.json` still available as a format option) and omits the source ROM.
**File → Save sharing archive** writes the same `.lcproject` ZIP bundle. The loader
also accepts legacy `.lcproject` archives and existing browser editor JSON projects.

Choose Review project changes from the File menu or toolbar to inspect the current
changes, find text, copy the report or save a text changelog. The comparison uses
the loaded source ROM, so project saves retain the changelog. It includes project
assets and summarizes binary scene/artwork changes. Pending changes lists unapplied
consumable effects, route orders and event flags. Saving, exporting and closing ask
you to apply, discard or review those drafts. The independent Save workspace is
outside this project report.

Classes opens with an Overview of the selected class's stats, starting equipment,
actions, family and portrait. Its edit buttons keep the selected class when opening
artwork and animation tools; Back to class setup returns to that overview.

Testing defaults to **Current project — build automatically**. Choose the Project64
folder once, choose an army, then **Test mission**. Pending forms are resolved
first; the editor compiles and validates changed projects, selects the output, and
assigns the mission save and launches Project64. An unchanged verified build is reused.
**Test ROM location** shows the persistent output and lets you choose another location.
You can open that same ROM directly in Project64 later.

**Use my saved army in missions** imports only the army for any listed mission.
The separate **Assign a saved game to a ROM** box has **Select Save** and **Select ROM**.
Selecting both automatically assigns the complete `.sra` file, including army,
inventory and story progress, using the Project64 folder already configured above.
This action does not build or launch anything. Both selections are remembered.
Select either file again to reassign. Assignment stores the battery save in
Project64's save folder for this ROM; neither future play nor normal in-game saving
requires the editor. Seeding again explicitly replaces progress (with a backup).
Mission seeds preserve slot 2 and clear suspend; complete-save assignment replaces
the entire battery save with the selected file. Selecting a row or reopening the
editor never seeds automatically.

**Existing ROM file** seeds a chosen ROM without building the open project.
After manual export, **Test this ROM** selects that mode. **Test this mission** in
Scenarios filters the supported world-map entries; in game, load slot 1 and travel
to the marked destination.

Items / Add item from selected creates a new equipment ID, with editable name,
independent description and ROM-sourced icon/weapon appearance. The current
nine-bit equipment format supports IDs through 510 (511 remains reserved for
class visual policy). Export relocates the complete item records and names with
the existing 4 MB loader, expands description/icon/appearance resources, and
updates their game references. Inventory slot capacity is unchanged. New items
appear immediately in equipment and reward pickers and can be saved in inventory.
Special behavior hardcoded to a particular original item ID stays with that ID;
copying an item copies its editable data and artwork, not new scripted effects.

Shops starts with the 35 original shops and supports adding shops through ID 255,
with up to 50 equipment items and 30 consumables per shop. Add opens a searchable,
multi-select modal with icons decoded from the ROM and current project artwork.
Create stock with Add shop, then assign it to a stronghold. Scenarios / Sites also
provides Create new shop here and Remove shop from site; removing a facility keeps
its stock available for other strongholds. The Witch’s den checkbox adds/removes
that facility when Apply site changes is used. Facility metadata affects every
scenario using that stronghold. Stock editing, assignment and creation support Undo. Consumables provides prices,
metadata and ten supported effect models in the Effects inspector. Items 11–16
share one stat-increase range. Healing amounts can update the description's HP
number; turn that option off when a custom description has no numeric amount.
Other item behaviors remain unchanged. Export rebuilds maintained sources in
the game's original RAM allocations and reopens the results before saving.

Encounters exposes all45 pools, their shared scenario references, and32 terrain
rates/slots. Pools can use added classes, be copied, or restored. Global rates
provide independent normal/alternate rolls, including zero and full chance for
that check; terrain and unit checks still follow. Their dispatcher rebuild fits
its original code allocation. Class rewards provide three weighted outcomes per
class, including added classes, with copy/restore and undo. Choose equipment,
consumables, or None; zero weights exclude an outcome. Their selector rebuild
also fits its original function and uses temporary stack space for one ROM row.
Scenario rates provide independent overrides for Area Investigation and missions,
or inherit the corresponding global setting. Shared creature pools do not force
shared rates. Removing every override restores the global-only dispatcher.
Custom neutral squads support independent members, equipment, formation, card text,
persuasion, retreat and weighted rewards, including added classes. Their square
formation cells use ROM portraits; drag to move or swap members, with the enemy
front row at the bottom. Apply squad saves the draft as one Undo step. Use this
squad for encounters controls whether it replaces the normal pool for its scenario
and terrain. Configured persuasion uses the entered chance and matching leader
bonus; it can only succeed for the last eligible target. Original game calculation
retains the native persuasion rules. Class rewards lists classes used in pools or
custom squads first. Global rates names the mission and area-investigation rolls;
terrain rates identifies the verified terrain names alongside numeric IDs.

In Cutscenes, Background preview offers the scene's available background groups or
environments. Choose one to preview its image and foreground pieces, then Apply
background. Restore original and Undo preserve your other scene edits. Actor positions
do not move with the setting. Inherited or gameplay-chosen scenery remains controlled
by the game; those scenes explain why direct selection is unavailable.

The Cutscenes Actions tab edits movement, placement, cameras, fades, scale, opacity
and recognized waits with named fields. Coordinates use game units and durations use
update counts. The list follows script order; conditions can change when actions run.
Actions and Commands share Undo. Add actions at the listed positions, move them to
another position, or remove them as complete units. Move, Fade and Camera pan offer
Wait until this action finishes. New Dialogue has speaker/text fields and its own
text entry; Choice provides two options and branch-specific insertion positions.
For placement and movement actions, Choose in preview lets you click or drag to set
the Actor's position or destination while preserving its height. Cancel leaves the
project unchanged. Complete or discard unfinished input before saving, exporting
or choosing another scene.

Party-dependent cutscenes now preview with sample members selected from class
requests and dialogue portraits. The preview labels these inferred participants;
they are not a claim about a player's saved formation. Class equipment and body
routes use current project edits, including added classes. Preserved battle stages
and caller-selected terrain use sample environment zero and flat ground. Party
entrance, binding and return operations execute in the native engine. Returning
to gameplay ends the preview without starting full-game emulation.

Scenes that inherit their cast, dialogue and scenery now prepare their preceding
scenes before starting the selected timeline. Launch context selects among known
event routes or ending callers. Changing an event assignment and Undo/Redo update
these choices. Setup can be paused; choosing another scene cancels it. Event timing
and setup dialogue acknowledgement are approximated. Saved story flags default to
clear and ending previews choose the branch leading to the selected scene. Stage
prop animation resets, explicit Actor height and the room camera scale are native.
Audio requests remain silent, terrain is flat, and unsupported gameplay services
show a boundary instead of modifying the source. Full-game menus are outside the
cutscene preview.

Animation sequences can be replaced from the Sprite workspace, copied between
classes, compared at a shared origin, and translated in batches. Single-frame
copy offers art only or art and duration. Prepared imports retain animation
controls and create independent artwork where needed.

Cutscene Actions display their executed times and seek from action selection.
Drag an Actor to insert placement at the playhead; Control-drag pans the view.
Add at playhead retains supported timed waits. If a scene exits with movement,
fade or camera work pending, Hold until finished inserts completion waits.
Use as template names an existing replacement while preserving its game triggers.

Import playback inputs accepts browser input JSON for the selected scene. These
are transient preview inputs, separate from project edits. Fresh room launches,
Actor rows, paired cameras, recorded controller inputs and qualified captured
movement resumes are supported, including Graduation's continuous capture with
dialogue. Clear playback inputs returns to the normal editor startup. Specialized
files containing recorded external callback outcomes or active inherited dialogue
payloads currently report that unsupported context. Normal native scene playback
computes its own callbacks; it does not require those research captures.

For scripting:

```powershell
.\LordlyCaliber-cli.exe --rom 'source.v64'
.\LordlyCaliber-cli.exe --rom 'source.v64' --project 'project.json' --output 'edited.v64' --report 'build.json'
```

For development setup, build/run commands, checks and troubleshooting, use the
[Windows build instructions](https://github.com/rempred/LordlyCaliber#build-from-source-windows-x64).
They include the required compiler components and the packaging step that creates
the runnable application. `native/tools/package.ps1` without `-Live` creates a
fresh portable ZIP under `native/dist/`. Nothing is published by these commands.
Qt and other dependency notices, sources and toolchain build recipes accompany
the ZIP. See [THIRD-PARTY.md](THIRD-PARTY.md).

The [GitHub release workflow](https://github.com/rempred/LordlyCaliber/blob/main/native/docs/releases.md) builds the full ZIP from Main,
checks package integrity and isolated startup, and attests the ZIP and both editor
executables. See [VERIFY-BUILD.md](VERIFY-BUILD.md) for download verification.

The Cutscenes Actions page also adds and removes actions at named script positions.
Waits preserve native counter spans and adjust later deadlines when possible;
unsupported control layouts explain why a structured wait cannot be inserted.

Dialogue actions keep window creation, completion, resume and close together.
Their text link opens the referenced entry in the dialogue workspace.

Select an action and a destination to move it. Moves retain complete waits and
dialogue sequences; separate native control sections remain in place.

Actor actions include turning, room drawing-channel assignment and release. New
follow-up actions inherit a nearby Actor slot; all values remain editable.


In the Save workspace, regular battery slots support squad creation/disbanding,
member and Soldier reserve transfers, leader changes, carried-item stock checks,
and legion creation, joining, detachment and disbanding. Legion capacity follows
the command squad's Soldier groups. These edits have a separate Undo history;
export the edited save separately from the ROM project. Active runtime and
suspend-save squad membership remains read-only.
