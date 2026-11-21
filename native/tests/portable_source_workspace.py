"""Verify the portable bulk source workspace against a supplied US Rev 0 ROM and package."""

import argparse
from bisect import bisect_right
import csv
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess


def sha(data):
    return hashlib.sha256(data).hexdigest()


def normalize(data):
    magic = data[:4].hex()
    if magic == "80371240":
        return data
    step = {"37804012": 2, "40123780": 4}[magic]
    result = bytearray(len(data))
    for n in range(step):
        result[n::step] = data[step - 1 - n::step]
    return bytes(result)


def table(path):
    with path.open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))


def load(path):
    return json.loads(path.read_bytes())


def invoke(cli, rom, output, library=None, error=None):
    args = [cli, "--rom", rom, "--extract-sources", output]
    if library:
        args.extend(["--library", library])
    proc = subprocess.run(args, capture_output=True, encoding="utf-8", timeout=600)
    if error is not None:
        assert proc.returncode and error.lower() in proc.stderr.lower(), proc.stderr
        return
    assert not proc.returncode, proc.stderr
    return json.loads(proc.stdout)


def verify_retail(cli, rom, out, data):
    report = invoke(cli, rom, out)
    assert report["normalizedSha256"] == sha(data) and report["changedCParts"] == 0
    assert load(out / "source-workspace.json") == {k: v for k, v in report.items() if k != "directory"}
    relative = Path("game/accepted")
    index = load(cli.parent / relative / "rom-index.json")
    owners = load(cli.parent / relative / "rom-owners.json")
    original_files = {f.relative_to(cli.parent) for f in (cli.parent / relative).rglob("*") if f.is_file()}
    assert original_files == {f.relative_to(out) for f in (out / relative).rglob("*") if f.is_file()}
    for path in original_files:
        assert (out / path).read_bytes() == (cli.parent / path).read_bytes(), path

    rows = index["regions"]
    listing_paths = {r["assembly"] for r in rows if "assembly" in r}
    assert listing_paths == {p.relative_to(out).as_posix() for p in (out / "asm").rglob("*.s")}
    region_table = table(out / "regions.tsv")
    assert len(region_table) == len(rows) == report["indexedRegions"]
    words = 0
    for r, t in zip(rows, region_table):
        start, end = r["offset"], r["offset"] + r["size"]
        assert (int(t["rom_start"], 16), int(t["rom_end_exclusive"], 16)) == (start, end)
        maps = [(m["name"], m["address"] + start - m["start"]) for m in index["placements"]
                if m["start"] <= start and end <= m["end"]]
        assert t["ram_placements"] == "; ".join(f"{name}=0x{a:08x}" for name, a in maps)
        assert t["assembly_file"] == r.get("assembly", "") and t["name"] == r["name"]
        if "assembly" not in r:
            continue
        listing = (out / r["assembly"]).read_bytes()
        pairs = re.findall(rb"^\.word 0x([0-9a-f]{8}) #[^\n]*?\bROM 0x([0-9a-f]{8})", listing, re.M)
        expected = struct.iter_unpack(">I", data[start:end])
        assert len(pairs) * 4 == r["size"], r["name"]
        for i, ((word, address), (original,)) in enumerate(zip(pairs, expected)):
            assert int(word, 16) == original and int(address, 16) == start + i * 4
        if len({a for _, a in maps}) != 1:
            assert b"  RAM 0x" not in listing
        if r["kind"] != "code" or "processor" in r:
            assert all(line[17:].startswith(b"# ROM ") for line in listing.splitlines() if line.startswith(b".word"))
        words += len(pairs)
    assert int(region_table[-1]["rom_end_exclusive"], 16) == len(data)

    starts = [r["offset"] for r in rows]
    expected_links = []
    source_files = set()
    for unit in owners["sources"]:
        path = unit["source"]
        assert sha((out / path).read_bytes()) == unit["sourceSha256"].lower()
        source_files.add(path)
        for h in unit["headers"]:
            assert sha((out / h["file"]).read_bytes()) == h["sha256"].lower()
        for part in unit["parts"]:
            start, end = part["start"], part["start"] + part["size"]
            assert sha(data[start:end]) == part["sha256"].lower()
            for i in range(bisect_right(starts, start) - 1, bisect_right(starts, end - 1)):
                expected_links.append((path, start, end, rows[i]["name"], rows[i].get("assembly", "")))
                assert path in region_table[i]["matching_c_sources"].split("; ")
    c_rows = table(out / "matching-c.tsv")
    assert all(r["retail_bytes_match"] == "yes" for r in c_rows)
    assert [(r["c_source"], int(r["part_rom_start"], 16), int(r["part_rom_end_exclusive"], 16),
             r["region"], r["assembly_file"]) for r in c_rows] == expected_links
    assert report["matchingCUnits"] == len(source_files)
    assets = table(out / "assets.tsv")
    assert len(assets) == report["namedArchiveMembers"] and assets
    for asset in assets:
        start = int(asset["rom_header_offset"], 16)
        assert data[start + 2:start + 7] in (b"-lh0-", b"-lh5-")
        assert int(asset["decoded_bytes"]) == int.from_bytes(data[start + 11:start + 15], "little")
    samples = [rows[1], next(r for r in rows if r.get("processor") == "rsp" and "assembly" in r),
               next(r for r in rows if r["kind"] == "data" and "assembly" in r)]
    requests = [{"op": "read", "path": r["assembly"], "line": 1, "count": 2} for r in samples]
    single_reads = json.loads(subprocess.check_output([cli, "--rom", rom, "--commands", "-"],
                              input=json.dumps(requests).encode(), timeout=60))["results"]
    for row, read in zip(samples, single_reads):
        lines = [s for s in (out / row["assembly"]).read_text(encoding="utf-8").splitlines() if s.startswith(".word")]
        assert [s.split("  | ROM ", 1)[0].split(" # ROM ", 1)[0] for s in lines[:2]] == read["text"].splitlines()
    print(f"PASS {len(listing_paths)} assembly listings, {words} words and offsets, "
          f"{len(source_files)} matching C units, {len(expected_links)} C/region links and {len(assets)} assets.")


def verify_failures(cli, rom, work, out, data):
    marker = out / "source-workspace.json"
    before = marker.read_bytes()
    invoke(cli, rom, out, error="new source workspace")
    assert marker.read_bytes() == before
    revision = bytearray(data)
    revision[0x3f] = 1
    fixture = work / "revision-check" / rom.name
    fixture.parent.mkdir()
    fixture.write_bytes(revision)
    rejected = work / "rejected"
    invoke(cli, fixture, rejected, error="US Rev 0")
    assert not rejected.exists()

    # An altered library must not escape the staging directory or leave a partial destination.
    library = work / "invalid-library"
    base = library / "game/accepted"
    base.mkdir(parents=True)
    src = "game/accepted/probe.c"
    (library / src).write_bytes(b"int probe(void);")
    owners = {"revision": "fixture", "counts": {"producerSources": 1, "sourceAndHeaderFiles": 1},
              "sources": [{"source": src, "sourceSha256": sha((library / src).read_bytes()),
               "targets": ["probe"], "parts": [{"start": 0, "size": 4, "address": 0x80010000,
               "sha256": sha(data[:4]), "section": ".text"}]}]}
    index = {"profile": "us-rev0", "revision": "fixture", "placements": [], "regions": [
             {"name": "valid", "kind": "data", "offset": 0, "size": 4, "assembly": "asm/original/rev0/ok.s"},
             {"name": "invalid", "kind": "code", "offset": 4, "size": 4, "assembly": "../escaped.s"},
             {"name": "tail", "kind": "data", "offset": 8, "size": len(data) - 8}]}
    for name, value in [("rom-index", index), ("rom-owners", owners)]:
        (base / (name + ".json")).write_text(json.dumps(value), encoding="utf-8")
    invoke(cli, rom, base / "nested" / "workspace", library, error="outside the packaged")
    assert not (base / "nested").exists()
    invoke(cli, rom, rejected, library, error="assembly filename")
    assert not rejected.exists() and not (work / "escaped.s").exists() and not list(work.glob(".lordly-sources-*"))
    (library / src).write_bytes(b"altered")
    invoke(cli, rom, rejected, library, error="altered matching C")
    assert not rejected.exists()
    print("PASS occupied destination, wrong ROM revision, traversal, and altered matching source rejection.")

    (library / src).write_bytes(b"int probe(void);")
    index["regions"][1]["assembly"] = "asm/original/rev0/second.s"
    (base / "rom-index.json").write_text(json.dumps(index), encoding="utf-8")
    little = bytearray(len(data))
    for n in range(4):
        little[n::4] = data[3 - n::4]
    fixture.write_bytes(little)
    small = work / "Little-endian fixture"
    report = invoke(cli, fixture, small, library)
    assert report["inputOrder"] == "n64" and report["normalizedSha256"] == sha(data)
    assert ".word 0x80371240" in (small / index["regions"][0]["assembly"]).read_text(encoding="utf-8")
    print("PASS little-endian input with explicit fixture placements.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ("cli", "rom", "work"):
        parser.add_argument("--" + flag, required=True, type=Path)
    args = parser.parse_args()
    cli, rom, work = args.cli.resolve(), args.rom.resolve(), args.work.resolve()
    work.mkdir(parents=True)
    original = rom.read_bytes()
    data = normalize(original)
    out = work / "Retail Sources"
    verify_retail(cli, rom, out, data)
    modified = work / "modified" / rom.name
    modified.parent.mkdir()
    changed = bytearray(data)
    changed[0x19bd14:0x19bd18] = bytes.fromhex("2402002a")
    modified.write_bytes(changed + bytes(8))
    other = work / "Edited Sources"
    report = invoke(cli, modified, other)
    assert report["changedCParts"] == 1
    c_rows = table(other / "matching-c.tsv")
    hits = [r for r in c_rows if r["retail_bytes_match"] == "no"]
    assert hits and all("func_0019BD14" in r["targets"] for r in hits)
    assert ".word 0x2402002a" in (other / hits[0]["assembly_file"]).read_text(encoding="utf-8")
    assert table(other / "regions.tsv")[-1]["kind"] == "unmapped_extension"
    verify_failures(cli, rom, work, out, data)
    assert rom.read_bytes() == original
    print("PASS modified instruction, preserved retail C, expanded-ROM boundary and unchanged original input.")


if __name__ == "__main__":
    main()
