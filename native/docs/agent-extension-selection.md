# Choosing a game-code extension

`extension.options` discovers the managed modules actually built by the loaded
project. It runs the ordinary rebuild without exporting a ROM or changing the
project. Use `module` for an exact build-module name, `query` to filter names and
public entries, or `residency:"permanent"` to require a module inside the current
build's authenticated permanent class payload. `requiredBytes` records a desired
size; it does not reserve or promise that much space.
Results use bounded `start`/`limit` pagination (default 20, maximum 100). Select an
exact `module` or request `details:true` to include its current C source, entry
addresses, bindings and header names. This operation uses its own pagination,
not the generic `page`.

A result supplies the original source digest, public entries that must remain,
bindings and headers. Read the source and owning feature builder through the
shipped library, then replace it with a C `patch.put` using `module` and
`expectedSourceSha256`. Every existing public entry must retain its original
calling convention. The owning feature must stay active. The candidate still
needs `patch.check`, export, behavior checks and relevant game verification.

For payload modules, the authenticated class descriptor maps RAM to the actual
ROM allocation in this build. The class loader DMA-loads that payload before the
first main-heap initialization; subsequent main-heap resets reserve it. This
establishes payload lifetime. It does not make an external overlay function or
data pointer permanently available. Treat the bindings independently.

Other active modules may have fixed original allocations or overlay lifetimes.
Their emitted byte length is not a capacity. The owning builder checks fit.
An inactive module, unknown residency, arbitrary new executable allocation or
generic hook request returns a structured unsupported reason and missing proof.
There is no automatic code-cave allocator. Mutable new globals also need proven
runtime storage. Growing an in-place owner's declared range into neighboring
code is not a supported workaround.

## Behavior checks

These checks verify discovery and refusal to invent an allocation. They do not
establish new gameplay behavior because this operation installs no game code.

| Configuration | Expected outcome |
| --- | --- |
| Retail ROM, list options | Lists only active rebuilt modules; no project edits or exported file |
| Existing active module selected | Original source digest and every public entry returned; replacement stays owned by its feature |
| Permanent feature project | Only module extents contained in the validated class payload pass the permanent filter; exact ROM/RAM mapping returned |
| Unknown module or overlay residency | Structured inactive/unverified result; no fabricated allocation |
| `newStorage:true` or `hook` request | Structured unsupported result with loader, lifetime, hook and preservation evidence still needed |
| Disabled module patch | Ordinary rebuild baseline restored; the disabled source does not become an active module replacement |

CLI invocation after integration:

```json
[{"op":"extension.options","residency":"permanent"}]
```

Game observation of a newly allocated generic extension remains unverified:
generic allocation is explicitly unsupported by this interface.
