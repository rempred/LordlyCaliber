# Finding and changing game code in the portable editor

Start with your US Rev 0 ROM and the release folder. All commands below use the portable executable. Arguments to `--commands` are JSON arrays of operations. `--guide`, `--capabilities` and `--schema-op <operation>` work before selecting a ROM. Use the [standard-library client](lordly_client.py) or the literal-path PowerShell example in [the CLI guide](agent-cli.md). Keep the [research workbook](agent-research-workbook.md) in your work folder so evidence, alternative callers and unknowns survive context changes.

## Search the assembly and matching C as ordinary files

Run this once with the portable executable and the US Rev 0 ROM you want to inspect. Choose a new folder. To study a mod, use its exported ROM as the input.

```powershell
& .\LordlyCaliber-cli.exe --rom $rom --extract-sources '.\OB64 Sources'
Set-Location -LiteralPath '.\OB64 Sources'
rg -i 'func_0019bd14' matching-c.tsv regions.tsv
rg -n -F 'jal 0x8016c5bc' asm
```

Open the paths in the search results directly. For example, the Annihilation price routine has both `asm/original/rev0/lib/func_0019BD14.s` and `game/accepted/library/src/lib/func_0019BD14.c`. The folder is self-contained for reading and searching. Each indexed assembly word records its normalized ROM offset. CPU instructions carry decoded comments. RSP code and data retain their exact words. The listing header identifies all catalogued RAM placements.

| File | What to read |
| --- | --- |
| `matching-c.tsv` | Each placed section of an accepted C unit, its entry names, ROM span, RAM address, and the paths of all overlapping assembly regions. `retail_bytes_match` tells you whether that section still matches the accepted retail bytes in this input ROM. |
| `regions.tsv` | Every physical retail range, in ROM order, with assembly paths and C producers where available. An expanded ROM's unclassified tail is marked separately. |
| `assets.tsv` | Recognized archive member names, normalized ROM header offsets, stored sizes and decoded sizes. |
| `game/accepted/` | The packaged matching sources, included files and original metadata, including symbol bindings and source digests. |
| `source-workspace.json` | Which ROM and library produced this snapshot, its normalized SHA-256 and the extraction counts. |

On a modified ROM, the listing comes from the supplied bytes and the matching C comes from the retail library. Use `patch.put` or the desktop patch dialog to install an edit. To inspect another revision of your patch, extract its exported ROM to a fresh folder.

## Find the routine behind an edit

1. Start with `{"op":"search","query":"actor identity","limit":10}` or another gameplay term. The response joins evidence from gameplay references, original owners, editor adaptation aliases, regions and selected source text. Inspect `kind`, qualification, source and follow-up commands. `owners` covers accepted translation units in this release. `lookup` remains useful for literal reference passages, and `files` with `content` can recover an exact known substring.
2. Use `symbol` with a function or descriptive binding name returned by discovery. For an exact accepted name, its `owner` lists the translation unit, targets, headers, digest and placed parts. `referencedBy` lists accepted source units with a linker binding of that name. Unified alias resolution additionally supplies qualified matches and references. Inspect each source to determine whether a binding represents a function call or data access. Record all discovered callers before selecting a hook. Indirect calls and assembly-only callers can require tracing the instructions. An address join across overlays is a candidate relationship, not proof that both are loaded together.
3. Read the function and headers. Use `regions` with one of the part's ROM offsets, then `region` with the physical region name for the original words and annotations. `assembly` takes a normalized ROM offset, RAM address and byte length. Use the owner's or region's placement for this overlay. A RAM address can denote different loaded overlays.
4. To locate a fact in other shipped game files, `files` accepts a filename `query` and literal `content` substring. `read` without a range returns a text string or lossless binary object. With `line` or `count`, it returns an object whose `.text` holds the requested lines. `find` returns one-based matching line numbers. Use `page` on list operations to bound the response, or top-level `start` and `limit` for `search`. Unidentified assets remain readable by physical range. The release contains metadata and matching sources. Original game bytes come from the supplied ROM.

For an exact symbol query on US Rev 0, `knowledge.directCalls` also scans placed original code for direct `JAL` sites, including assembly-only callers. Inspect its scope, truncation and unplaced-region count. These are installed instructions that target the address. They do not prove execution, caller reachability, an indirect-call inventory or which overlay is live. Keep metadata references and instruction-confirmed sites separately in your checkpoint.

The same installation contains the editor's C++ feature consumers under `reference/editor/app`, game format readers under `reference/editor/engine`, and ROM builders under `reference/editor/rebuild`. For example, search `files` with `query:"reference/editor/app/"` and `content:"attackPower"` to find the desktop control. Use `find` on the returned file with `query:"powerPercent"`, then `read` with the returned one-based `line` and a `count` for surrounding code. Search the engine and rebuild folders for the same member. These files describe the shipped editor's behavior. Confirm original game behavior against the matched game source or the installed instructions.

## Choose a replacement

For a single-function owner, `patch.put` with `owner` fills the expected digest, RAM address, size, bindings and matching headers. The C entry name must match the function; the linker checks its address. In assembly, a source body can use the bound symbols directly, for example `jal function_name`. Supply the branch delay instruction explicitly. The assembler uses big-endian MIPS III, 32-bit ABI and no automatic reordering. Respect the original prototype, saved registers, stack alignment and return convention at every call site. Place branch labels on their own lines or before instructions. An assembler error includes the compiler tool's diagnostic.

For existing shared owners with several functions or separate tables, verify the exact allocation before using an explicit range. Do not treat a run of zeroes as an executable allocation. For a project using an editor-managed relocated module, use the build's original source digest and preserve the public entries. The feature builder places the replacement and updates its callers. Mutable global storage needs an existing verified game allocation. For in-place C using constant data, `inlineConstants:true` requests that read-only constants be included within the replacement's declared space. Validate their extent and the exported instructions.

Run `patch.check` with `patch` containing the candidate's ordinary `patch.put` object, or `id` naming a stored patch. Read `compiled`, `fits`, `capacityBytes`, `emittedBytes`, `overageBytes` and diagnostics. A successful fit also reports `installedBytes`, `headroomBytes`, `preservedTailBytes` and any `paddingTrimmedBytes`. Raw emitted C alignment padding may exceed the capacity while still fitting after safe padding trim. Use `fits` as the decision, rather than subtracting counts yourself. An oversized compiled candidate still returns its instruction listing, capped with explicit truncation information. An assembler or compiler failure has diagnostics without a usable compiled body.

The listing shows raw words, including data and padding. It has no source-line mapping. Assembly uses explicit delay slots, and pseudo-instructions can expand. The patch-body dialect accepts `#`, `//` and `/* ... */` comments but excludes includes, sections and file access. The CLI guide lists the supported directives. A short replacement leaves the original tail bytes intact. Ensure they remain unreachable or are deliberately used. If padding is required, emit it explicitly and check the complete installed range.

Use `extension.options` to discover active managed modules, public entries, original source digests and residency evidence. `requiredBytes` records a size request without allocating it. Permanent payload residency proves that payload's lifetime, while an individual external binding still needs its own lifetime evidence. Arbitrary executable allocation, generic hooks and new mutable globals remain unsupported without their required proofs. See [choosing an extension](agent-extension-selection.md).

Run `--build-plan --build-dir <folder> --report plan.json` against the project. The plan lists active modules and the ordered export steps with prerequisites, declared ROM ranges and recorded writes. The retained build folder contains the actual source files, included headers, assembly listings, link scripts, objects and ELF files. The ROM checksum is finalized after those steps. To compose with an earlier change, obtain the earlier step name from the plan, export that version and read the digest of the exact range with `bytes`. Use that name in `after` and that digest in `expectedSha256` on an explicit range patch. Check whether the earlier code is rebuilt or relocated when other project settings change.

## Build a two-function example

The release includes `reference/agent-patch-example.py`. It uses Python's standard library to send JSON to the CLI. It accepts three paths and creates a new destination folder.

```powershell
python .\reference\agent-patch-example.py --cli .\LordlyCaliber-cli.exe --rom $rom --destination .\actor-example
```

The example finds the matched actor-identity predicate from a gameplay reference and inspects the sources that call it. It writes assembly that merges the ID groups 0x54–0x55 and 0x56–0x57, preserving the other comparisons. It edits a C caller so that one roster operation scans its first 50 entries. The predicate change applies to its other callers too. Both sources are preflighted, and the example exports a disabled-patch baseline separately. It reads back the new predicate, the caller's loop bound and the installed jump target from the enabled ROM. Five original-versus-exported predicate cases check the requested merge, unrelated groups, exact equality and a boundary. Results go into `routine-cases.json`. Its output includes a sharing project, the game ROM and retained build artifacts. It does not play the game or establish the roster caller's behavior.

For your own mod, export once with the patches disabled for comparison, then enable the patches and export to another file. Inspect installed instructions against the expected behavior and reopen the sharing project to confirm the source and bindings. Exercise the relevant route in the game for gameplay verification. Descriptions of unknown functions, live overlay state and custom instruction behavior can require further investigation.

## Verify behavior beyond installation

Define named cases before writing a replacement. Include the requested behavior, an ordinary preserved case and a boundary or alternative caller. Track return values and relevant memory writes, including original side effects unrelated to your requested feature. The workbook provides a reusable checkpoint and explains the scope of each verification method.

For bounded routine comparison, discover the shipped `routine.check` contract with `--schema-op routine.check`, then read [the routine-check reference](agent-routine-check.md). It runs the original ROM and an actual exported candidate on independently initialized cases. Supply the entry placement, state and expectations required by that contract. The response reports unsupported execution or missing state explicitly. Check both `passed` and `conclusive` and inspect each case. This can verify a preserved edge case against final installed instructions. It does not emulate a complete console or establish overlay loading, gameplay timing or every caller.

Keep the final saved project and exported candidate together with the exact case input and result report. Repeat affected cases after a source change. Report game paths you actually played separately from isolated routine checks. Unknown memory lifetime, untested routes and unsupported instructions belong in the final limits.

## Follow a value into the game

A record read gives you the stored value. A shop, combat rule or story branch can compute a different value when it runs. Start with the record, find the code that reads or replaces it, and check each place where the player can see or use the result. For a price, those places can include the quote, affordable quantity and deduction. Multi-step actions can also use a value captured when the player confirms. Include a case where the first step changes the inputs for the next. Record any drawing or inventory services you substitute during the test.

Use C identifier syntax for patch IDs, for example `sliding_price`. Spaces and hyphens are fine in the project filename.
