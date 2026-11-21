# A workbook for a new game change

Use this with [the CLI guide](agent-cli.md) and [the game-code guide](agent-game-code.md). Save a short checkpoint in your own work folder. Update it before context compaction, before choosing a hook, and before a final export. The shipped reference files supply code and metadata. They do not supply a gameplay observation for your custom change.

## Define the behavior first

Write one example of the requested change and two examples of behavior to preserve. Include a boundary such as zero, maximum, rollover, an alternate story answer, another caller or an item with a different category. Record the expected return value and state changes when those are known. A precise unknown is useful. An invented expected value is not evidence.

```json
{
  "request": "Describe the player's intended behavior",
  "inputs": {"cliVersion": "", "sourceRom": "local path", "project": "local path"},
  "observations": [],
  "hypotheses": [],
  "candidateTargets": [],
  "alternativeCallers": [],
  "cases": [
    {"name": "intended change", "input": {}, "expected": {}, "observed": null},
    {"name": "preserved ordinary case", "input": {}, "expected": {}, "observed": null},
    {"name": "preserved boundary or other caller", "input": {}, "expected": {}, "observed": null}
  ],
  "artifacts": {},
  "unverified": [],
  "nextAction": ""
}
```

Add evidence to each observation. Record a packaged path and line, symbol and placement, exact command and saved response, or exported-ROM instruction range. Keep an interpretation in `hypotheses` until its evidence supports it. A global read by one caller may be temporary scratch state. Its name or a plausible value alone does not establish a safe lifetime.

## Find the intervention and its other consumers

Start with gameplay terms, then follow the returned sources, aliases, symbols and ROM/RAM placements. Search one concept at a time. When a query is empty, try a shorter term and inspect related files rather than treating the miss as proof of absence. Use the command schemas to discover valid fields and bound list results.

Read the original routine, callers, binding metadata and relevant headers before drafting a replacement. Record every discovered alternative caller, including callers that do not match the requested gameplay context. A binding reference may be a call, a data access or unused metadata. Inspect the source. Indirect calls and assembly-only callers can remain unknown. If a RAM address belongs to several overlays, record all candidates and the missing load-context evidence.

Compare at least two interventions when a shared helper is involved. A change inside the helper affects its other callers. A change in one caller can preserve the helper's existing contract. The right intervention depends on the requested scope and evidence about load placement, ABI and state ownership.

## Compile, inspect and preserve

Read the preflight's capacity and emitted size before rewriting code to fit. Inspect the candidate listing even when compilation exceeds its allocation. Assembly pseudo-instructions can emit several words. A fitting source body can still have incorrect branches, delay slots or state updates.

Preserve the original calling convention and required side effects. If a replacement emits fewer bytes, determine which original trailing bytes remain reachable. Record why they are safe, or deliberately replace the complete allocation with appropriate code or padding. Padding cannot repair a missing original behavior.

Save source in a named project file. Keep a baseline with the patches disabled, and export the enabled version separately. Reopen the saved project and inspect its patches, changelog and effective state. Inspect the final exported ROM's instructions and data. An earlier candidate listing is not evidence for a later edited export.

## State exactly what verification proves

| Check | What it establishes | What remains |
| --- | --- | --- |
| Schema validation and source compilation | The command and source meet the compiler's contract. | Whether the routine implements the intended rule. |
| Patch preflight | Placement, size, digest status and candidate words within its documented scope. | Other export steps and runtime loading context. |
| Export checks and ROM reopening | Declared allocations, references, checksum and readable installed edits. | Gameplay behavior and preservation of other paths. |
| Original-versus-exported routine cases | Outputs and memory effects for the supplied state and supported instructions. | Unmodeled callers, overlay loading, timing and other inputs. |
| Relevant game route | Observed behavior on that route with the tested inputs. | Untested routes, states and hardware differences. |

When an isolated case fails, retain the original inputs and both outputs, fix the implementation and rerun affected cases. Do not change the expected retail result merely to make a replacement pass. When a case cannot run, put its exact missing input or unsupported operation in `unverified`.

The final user report should name the saved project, installed artifact and checks performed, then state the remaining limits. Alert the user to CLI or editor inconsistencies as described in the guide. A successful export is a useful intermediate result. Gameplay claims require behavioral evidence.
