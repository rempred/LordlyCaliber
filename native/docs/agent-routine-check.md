# Compare routine behavior from exported ROMs

`routine.check` runs the same explicit inputs against an original ROM and a final
exported ROM. It uses the portable CLI's isolated integer MIPS interpreter; no
Python, JavaScript runtime, emulator installation or internal research is needed.
It never modifies either ROM or the project. Source compilation and structural
export checks do not establish that changed code preserves behavior. This command
can catch a wrong boundary result before a game test.

Start with `LordlyCaliber-cli.exe --schema-op routine.check` for the machine-readable
request and response definitions. Supply the original image with `--rom`, and
the actual exported image with `candidateRom` inside the command. A patched project
alone is not the candidate: export it first. Both images are normalized from
their detected N64 byte order before mapping. Reported ROM offsets use `.z64`
order, including when the input file is `.v64`.

Save an array of commands in `checks.json`, then run:

```powershell
& 'C:/LordlyCaliber/LordlyCaliber-cli.exe' --rom 'C:/ROMs/original.v64' --commands 'C:/work/checks.json' --report 'C:/work/check-results.json'
```

The CLI transport can succeed while a check reports `passed:false`. Inspect
`results[].passed`, `conclusive`, each case's `failures`, and each image's `error`.
`conclusive:false` means at least one image could not complete the fixture. A
completed case with unexpected differences is `conclusive:true, passed:false`.
Each image reports `guestInstructionAttempts` (including delay slots, excluding
host stubs) and `lastAttemptedPc`. For a completed call the count is the executed
guest instruction count. For an incomplete call it may include the instruction
that was rejected or failed, so it does not assert that every attempt completed.
Failure during instruction fetch or before execution can leave the count at zero.

## Define the actual runtime context

`entry` can select an exact accepted function with one target and one code part:

```json
{"owner":"func_002831E0"}
```

This selects its runtime address and normalized ROM range from the bundled owner
catalog. That catalog describes **US revision 0 only**. Implicit owner entries
require both images to be supported US revision 0 ROMs; an additional owner
mapping checks only the images selected by its `image` value. A US revision 1
image or another layout needs independently verified explicit
`offset,address,size` mappings. The CLI rejects unsupported implicit mappings
before reading the owner catalog, rather than guessing a revision conversion.
The mapping does not establish the function's purpose, argument types, callers or
required state. Read its source, bindings and callers first. Owners containing
multiple functions or sections need an explicit entry mapping instead:

```json
{"offset":"0x1000","address":"0x80010000","size":16}
```

Those numbers illustrate the mapping syntax; they are not a game function to
test. Discover actual ROM/runtime ranges through the CLI's `symbol`, `assembly` and
reference search operations. Never infer an overlay address from the early-boot
ROM-to-RAM delta.

`mappings` loads additional real code or read-only data required by the routine.
Each has `owner` or `offset,address,size`, optional `executable` (false unless a
catalog code part), and `image` (`both`, `original`, or `candidate`). Entries are
executable. Extra mappings allow callees, constant tables and a patched jump into
a relocated payload to run from the actual exported bytes. Map that payload only
for the candidate if it does not exist in the original. The initial entry address
is the same in both images. Explicit code mappings must be word aligned. Physical
RDRAM aliases cannot overlap, even if their virtual addresses differ.

Each named case supplies:

- `registers`: o32 integer input registers, unsigned 32-bit numbers or decimal/hex
  strings. For a negative signed input use its 32-bit bit pattern. Unspecified
  registers and HI/LO start at zero; this is an explicit fixture assumption,
  not captured game state. `zero`, `ra` and `sp` are controlled by the runner.
- `stackArguments`: up to 32 unsigned 32-bit values for the fifth and following
  o32 integer arguments. The first is initialized big endian at initial `sp+16`,
  the next at `sp+20`, and so on. The first four arguments belong in `a0`–`a3`.
  This models integer argument words, not floating-point or 64-bit argument ABI
  classification; establish those conventions separately when needed.
- `memory`: explicit input/output RAM regions. `hex` contains complete big-endian
  bytes without separators. Alternatively, `size` explicitly allocates that many
  zero bytes. `writable` defaults to false. Writes to undeclared or read-only
  memory and reads of undeclared memory fail, including accesses in delay slots.
- `observe`: optional named outputs: `{name,register}` or
  `{name,address,type}` with `type` `u8`, `u16`, or `u32`. The `v0` return register
  is always observed. Observe `v1` explicitly for a two-register return; scratch
  registers need not retain the same values after an equivalent implementation.
- `expectOriginal` and `expectCandidate`: expected unsigned values keyed by
  observation name. Use independently established expected results. Copying the
  implementation's output into an expectation does not validate game behavior.

For example, after separately establishing an actor predicate's input ABI and
results, its cases could look like this (replace the illustrative owner with the
actual function):

```json
[
  {
    "op":"routine.check",
    "candidateRom":"C:/work/exported.v64",
    "entry":{"owner":"func_002831E0"},
    "cases":[
      {
        "name":"new intended actor",
        "registers":{"a0":84},
        "expectOriginal":{"v0":0},
        "expectCandidate":{"v0":1},
        "allowDifferences":["v0"]
      },
      {
        "name":"unrelated actor retains result",
        "registers":{"a0":85},
        "expectOriginal":{"v0":0},
        "expectCandidate":{"v0":0}
      }
    ]
  }
]
```

## Compare outputs without hiding other changes

Every declared writable region is compared in full, in addition to observations.
The runner also verifies restoration of the o32 preserved integer registers
`s0`–`s7`, `gp`, `sp`, and `fp`. Input regions cannot overlap code, other input
regions or the runner's stack. The stack is 64 KiB of explicit zero memory at
`0x807e0000`, with initial `sp=0x807eff00`. Its bytes are excluded from automatic
comparison; observe relevant stack outputs explicitly.

An intended observation difference requires its name in `allowDifferences` **and**
an original and candidate expectation for that name. An intended differing memory
byte also requires an `allowMemoryDifferences` range **and** a covering typed
observation with allowed, checked expectations on both sides. A broad range alone
cannot conceal unrelated corruption. For a changed counter, a case could include:

```json
{
  "name":"counter boundary",
  "registers":{"a0":"0x80020000"},
  "memory":[{"address":"0x80020000","hex":"00000019","writable":true}],
  "observe":[{"name":"counter","address":"0x80020000","type":"u32"}],
  "expectOriginal":{"counter":26},
  "expectCandidate":{"counter":27},
  "allowDifferences":["counter"],
  "allowMemoryDifferences":[{"address":"0x80020000","size":4}]
}
```

Fixed service replacements are optional and always explicit:

```json
{"address":"0x80030000","name":"controlled external result","registers":{"v0":12},"writes":[]}
```

Place such objects in top-level `stubs`. They can set only `v0`/`v1` and write
fixed bytes through the same declared-memory protections. Each invocation records
its name, address and `a0`–`a3` arguments; sequences and arguments must agree
between images. A stub proves behavior only under that replacement. Prefer real
mapped callees when their behavior matters. Unknown calls are never silently
replaced with successful returns. Stack arguments to services are not traced
automatically: observe their relevant memory explicitly.

## Limits and useful case selection

The interpreter has 8 MiB of isolated RAM and a per-call instruction budget
(100,000 default; maximum 1,000,000). It supports the existing preview engine's
32-bit integer instruction subset. Unknown instructions or contexts return an
incomplete result. FPU instructions, division by zero, signed arithmetic overflow
traps and branches in delay slots are rejected. There is no device, OS, interrupt,
cycle timing or full 64-bit CPU emulation. Use console/emulator tests when those
semantics matter.

Use a small case matrix based on the game's actual callers: an ordinary input,
every relevant minimum/maximum/rollover, intended changed behavior, and preserved
behavior. Include the surrounding state that callers provide. Check more than
the first discovered caller. For a calendar edit, that means ordinary days,
month boundaries, year rollover and non-midnight callers, rather than a single
date increment. Explicit context errors identify missing investigation; do not
invent successful stubs or enlarge zero memory until they disappear.

At most 64 cases, 128 extra mappings, 256 memory regions and 256 observations per
case, and 128 stubs are accepted. A memory region is at most 1 MiB and an explicit
ROM mapping at most 4 MiB. Stub writes total at most 4 KiB per invocation, with at
most 4096 traced calls. All declared writable bytes are checked; reports show at
most 128 differing bytes to keep output bounded. Original and candidate hashes
identify the normalized bytes that were actually compared.

A passing result establishes only the supplied inputs, mapped code and controlled
context. Continue with the exported game's relevant path for story routing,
graphics, UI, save loading, timing or other integration behavior.
