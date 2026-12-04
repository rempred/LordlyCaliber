"""Build a two-function mod with the portable CLI. Run with --help for the three required paths."""
import argparse
import re
from pathlib import Path
from lordly_client import Client


def author(cli, rom, destination, library=None, tools=None):
    destination.mkdir(parents=True, exist_ok=False)

    def make_client(input_rom=rom):
        return Client(cli, input_rom, library=library, tools=tools)

    def run(ops, *options, input_rom=rom):
        return make_client(input_rom).request(ops, extra_args=options)["results"]

    # Begin with a gameplay term from the guide. Every target, address and digest
    # below comes from this installed release and the ROM the user supplied.
    hits, = run([{"op": "lookup", "query": "actor identity"}])
    note = next(h for h in hits if "interchangeable identities" in h["text"])
    predicate = re.search(r"`(func_[0-9a-fA-F]+)`", note["text"]).group(1)
    relation, = run([{"op": "symbol", "name": predicate}])
    predicate_canonical = relation.get("canonicalName") or predicate
    original, = run([{"op": "read", "path": relation["owner"]["source"]}])

    # The matching source tests exact equality first, then five adjacent ID groups.
    groups = list(dict.fromkeys(
        (int(base, 16), int(count))
        for base, count in re.findall(r"\(\w+\s*-\s*(0x[0-9A-Fa-f]+)\)\s*<\s*(\d+)", original)
    ))
    if groups != [(0x51, 3), (0x54, 2), (0x56, 2), (0x5f, 2), (0x63, 2)]:
        raise ValueError("This release has a different actor identity predicate")
    groups[1:3] = [(0x54, 4)]

    body = [".set noreorder", "andi $a0,$a0,255", "andi $a1,$a1,255", "beq $a0,$a1,matched", "nop"]
    for start, count in groups:
        body.extend([
            f"addiu $t0,$a0,-{start}", f"sltiu $t0,$t0,{count}",
            f"addiu $t1,$a1,-{start}", f"sltiu $t1,$t1,{count}",
            "and $t0,$t0,$t1", "bne $t0,$zero,matched", "nop",
        ])
    body.extend(["jr $ra", "addu $v0,$zero,$zero", "matched:", "jr $ra", "addiu $v0,$zero,1"])
    predicate_patch = dict(
        id="actor_identity_groups", owner=predicate_canonical, language="asm",
        source="\n".join(body) + "\n"
    )

    # Batch-read all referencing single-target C sources in one CLI invocation and
    # match the 100-slot roster scan loop regardless of local loop variable naming.
    single_refs = [ref for ref in relation["referencedBy"] if len(ref["targets"]) == 1]
    read_rows = make_client().read_batch([{"op": "read", "path": r["source"]} for r in single_refs])
    loop_pattern = re.compile(r"for\s*\(\s*([A-Za-z_]\w*)\s*=\s*0\s*;\s*\1\s*<\s*100\s*;\s*\1\+\+\s*\)")
    call_pattern = re.compile(rf"\b{re.escape(predicate_canonical)}\s*\(", re.IGNORECASE)

    candidates = []
    for ref, row in zip(single_refs, read_rows):
        if not row.get("ok"):
            continue
        source = row["result"]
        if loop_pattern.search(source) and call_pattern.search(source):
            candidates.append((ref["targets"][0], source))
    if len(candidates) != 1:
        raise ValueError(f"Expected 1 roster scan caller, found {len(candidates)}")

    caller, source = candidates[0]
    patched_caller_source, count = loop_pattern.subn(r"for (\1 = 0; \1 < 50; \1++)", source, count=1)
    assert count == 1
    caller_patch = dict(id="roster_scan_limit", owner=caller, language="c", source=patched_caller_source)

    # Compile before exporting. A failed fit still returns its candidate listing.
    preflight_report = destination / "preflight.json"
    preflights = make_client().request(
        [{"op": "patch.check", "patch": p} for p in (predicate_patch, caller_patch)],
        report=preflight_report,
    )["results"]
    for preflight in preflights:
        if not preflight.get("preflightPassed"):
            raise RuntimeError(f"Patch preflight failed. Inspect {preflight_report}")

    project = destination / "Actor identity.lcproject"
    output = destination / rom.name
    baseline = destination / "baseline"
    baseline.mkdir()
    run([{"op": "patch.put", "patch": dict(p, enabled=False)} for p in (predicate_patch, caller_patch)],
        "--output", baseline / rom.name)
    run([{"op": "patch.put", "patch": p} for p in (predicate_patch, caller_patch)],
        "--save-project", project, "--output", output, "--build-dir", destination / "build")

    caller_info, = run([{"op": "symbol", "name": caller}])
    caller_part = caller_info["owner"]["parts"][0]
    pred_part = relation["owner"]["parts"][0]
    instructions, installed = run([
        dict(op="assembly", offset=caller_part["start"], address=caller_part["address"], size=caller_part["size"]),
        dict(op="assembly", offset=pred_part["start"], address=pred_part["address"], size=pred_part["size"]),
    ], input_rom=output)

    target = pred_part["address"]
    assert any(row["instruction"] == f"jal 0x{target:08x}" for row in instructions)
    assert any("slti" in row["instruction"] and row["instruction"].endswith(", 50") for row in instructions)
    assert installed[0]["instruction"].startswith("andi $a0")
    assert any(row["instruction"].startswith("bne ") for row in installed)

    # Compare behavior on the final exported predicate, preserving unrelated
    # groups and the exact-equality rule as well as testing the intended merge.
    cases = []
    for name, a, b, orig_val, cand_val in (
        ("merge adjacent groups", 0x54, 0x56, 0, 1),
        ("preserve another group", 0x51, 0x53, 1, 1),
        ("preserve separate groups", 0x51, 0x54, 0, 0),
        ("preserve exact equality", 0x80, 0x80, 1, 1),
        ("preserve upper boundary", 0x54, 0x58, 0, 0),
    ):
        case = dict(name=name, registers=dict(a0=a, a1=b),
                    expectOriginal=dict(v0=orig_val), expectCandidate=dict(v0=cand_val))
        if orig_val != cand_val:
            case["allowDifferences"] = ["v0"]
        cases.append(case)

    comparison = make_client().request(
        [dict(op="routine.check", candidateRom=str(output), entry=dict(owner=predicate_canonical), cases=cases)],
        report=destination / "routine-cases.json",
    )["results"][0]
    if not comparison["passed"] or not comparison["conclusive"]:
        raise RuntimeError(f"Predicate behavior check failed. Inspect {destination / 'routine-cases.json'}")

    print(f"{project}\n{output}\n{caller} calls {predicate_canonical} at RAM 0x{target:08x}.\n"
          f"Disabled-patch baseline: {baseline / rom.name}\n"
          "Checks establish source fit, installed instructions and five isolated predicate cases.\n"
          "Roster caller behavior and gameplay remain unverified.")
    return project, output, installed, groups


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("cli", "rom", "destination"):
        parser.add_argument("--" + name, required=True, type=Path)
    parser.add_argument("--library", type=Path)
    parser.add_argument("--tools", type=Path)
    opts = parser.parse_args()
    author(
        opts.cli.resolve(), opts.rom.resolve(), opts.destination.resolve(),
        library=opts.library.resolve() if opts.library else None,
        tools=opts.tools.resolve() if opts.tools else None,
    )
