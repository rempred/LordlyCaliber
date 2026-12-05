"""Check packaged agent discovery, diagnostics and exported instruction comparisons.

Uses only the supplied CLI, its package and a read-only US Rev 0 ROM. Exported
routine fixtures establish the CLI comparison contract, not gameplay behavior.
"""

import argparse
import hashlib
import json
import os
import subprocess
from pathlib import Path


class PortableAuthoring:
    def __init__(self, options):
        self.cli = options.cli.resolve()
        self.rom = options.rom.resolve()
        self.work = options.work.resolve()
        self.work.mkdir(parents=True, exist_ok=False)
        self.env = {key: value for key, value in os.environ.items()
                    if not key.startswith(("QT_", "LORDLY_")) and key not in {"QTDIR", "PATH"}}
        self.env["PATH"] = str(Path(os.environ["SystemRoot"]) / "System32")
        self.env["LORDLY_COMPILER_CACHE_DIR"] = str(self.work / "compile-cache")
        self.base = [str(self.cli)]
        for name in ("library", "tools"):
            path = getattr(options, name)
            if path:
                self.base += ["--" + name, str(path.resolve())]

    def invoke(self, flags, payload=None, failure=None):
        process = subprocess.run(self.base + list(map(str, flags)), input=payload,
                                 capture_output=True, encoding="utf-8", errors="strict",
                                 cwd=self.work, env=self.env, timeout=600)
        if failure is not None:
            assert process.returncode != 0, process.stdout
            assert failure.lower() in process.stderr.lower(), process.stderr
        else:
            assert process.returncode == 0, process.stderr
        return process

    def commands(self, operations, *flags, rom=None):
        process = self.invoke(["--rom", rom or self.rom, "--commands", "-", *flags],
                              json.dumps(operations))
        return json.loads(process.stdout)["results"]

    def output(self, label):
        directory = self.work / label
        directory.mkdir()
        return directory / self.rom.name


def protocol_checks(client):
    startup = subprocess.check_output([client.cli], cwd=client.work, env=client.env,
                                      encoding="utf-8", timeout=30)
    schema = json.loads(client.invoke(["--schema"]).stdout)
    assert schema["schemaVersion"] == 1
    extension = schema["operations"]["extension.options"]
    assert "page" not in extension["request"]["properties"]
    assert extension["request"]["properties"]["hook"] is not None
    assert schema["operations"]["records"]["supportsPage"]
    for name in ("capabilities", "search", "fields", "choices", "patch.check", "routine.check", "extension.options"):
        assert name in schema["operations"], name
        definition = json.loads(client.invoke(["--schema-op", name]).stdout)
        assert definition["operation"] == name and definition["schemaVersion"] == 1
        assert definition["definition"]["request"]["type"] == "object"
    report = client.work / "quiet-report.json"
    quiet = client.invoke(["--rom", client.rom, "--commands", "-", "--report", report,
                           "--report-only"], json.dumps([{"op": "domains"}]))
    assert not quiet.stdout.strip(), quiet.stdout[:500]
    saved = json.loads(report.read_text(encoding="utf-8"))
    assert saved["results"][0]
    flags = json.loads(client.invoke(["--capabilities"]).stdout)
    welcome = flags["onboarding"]
    for pointer in ("--guide", "--systems", "--system TOPIC", "--rom ROM --extract-sources NEW_FOLDER",
                    "assembly", "matching C", "CLI or editor", "Discord", "explicit approval", "GitHub"):
        assert pointer in welcome, pointer
    assert welcome in startup and "--help" in startup
    assert " ".join(welcome.split()) in " ".join(client.invoke(["--help"]).stdout.split())
    assert saved["onboarding"] == welcome
    assert "onboarding" in schema["operations"]["capabilities"]["unpagedResponse"]["properties"]
    preferences = client.work / "private preferences"
    script = client.work / "workspace.jsonl"
    command = json.dumps({"op": "pages"}) + "\n"
    script.write_text(command, encoding="utf-8")
    for source, stdin in (("-", command), (script, None)):
        session = client.invoke(["--rom", client.rom, "--settings-dir", preferences,
                                 "--workspace", source], stdin)
        ready, reply = map(json.loads, session.stdout.splitlines())
        assert ready["ready"] is True and ready["protocol"] == 1 and ready["onboarding"] == welcome
        assert reply["ok"] and reply["result"][0]["path"] and "onboarding" not in reply
    named, = client.commands([{"op": "capabilities"}], "--settings-dir", preferences)
    assert preferences.is_dir() and named == flags
    assert set(flags["operations"]) == set(schema["operations"])
    client.invoke(["--rom", client.rom, "--report-only"], failure="requires --report")
    for payload, message in (("{\"op\":\"domains\"}", "array"), ("[{", "byte"), ("42", "array")):
        client.invoke(["--rom", client.rom, "--commands", "-"], payload, failure=message)

    fields, expanded = client.commands([{"op": "fields", "table": "classes"},
                                        {"op": "fields", "table": "classes", "includeChoices": True}])
    assert fields and len(fields) == len(expanded)
    assert len(json.dumps(fields)) < len(json.dumps(expanded)) / 2
    for compact, full in zip(fields, expanded):
        assert "choices" not in compact and "choiceCatalog" in compact and "choiceCount" in compact
        assert "choices" in full and compact["key"] == full["key"]
    field = next(row for row in expanded if row["choiceCount"])
    choices, filtered = client.commands([{"op": "choices", "table": "classes", "field": field["key"]},
                                         {"op": "fields", "table": "classes", "query": "strBase"}])
    assert choices["choices"] == field["choices"]
    assert any(row["key"] == "strBase" for row in filtered)

    reads = [{"op": "fields", "table": "classes", "query": "strBase"},
             {"op": "fields", "table": "does-not-exist"},
             {"op": "catalog", "namesOnly": True}]
    result = client.commands(reads, "--read-batch")
    assert [row["index"] for row in result] == [1, 2, 3]
    assert [row["ok"] for row in result] == [True, False, True]
    assert result[0]["result"] and result[2]["result"]
    assert result[1]["error"]["message"] and result[1]["error"]["schema"] == "fields"
    recovered = client.commands([reads[0], {"op": "unknown_test_operation"}, reads[2]], "--read-batch")
    assert [row["index"] for row in recovered] == [1, 2, 3]
    assert [row["ok"] for row in recovered] == [True, False, True]
    assert recovered[1]["error"]["code"] == "unknown_operation"
    assert "--schema" in recovered[1]["error"]["hint"]
    project = client.work / "atomic.json"
    client.commands([], "--save-project", project)
    before = project.read_bytes()
    edit = {"op": "set", "table": "classes", "ids": [5], "values": {"strBase": 300}}
    client.invoke(["--rom", client.rom, "--commands", "-", "--read-batch", "--save-project", project],
                  json.dumps([reads[0], edit]), failure="no commands were executed")
    assert project.read_bytes() == before
    client.invoke(["--rom", client.rom, "--commands", "-", "--save-project", project],
                  json.dumps([edit, dict(edit, values={"nonexistentField": 1})]), failure="Command 2")
    assert project.read_bytes() == before
    print("PASS schemas, quiet reports, compact choices, parse diagnostics and transactional/read batches")


def discovery_checks(client):
    assert "mechanics-status-effects.md" in client.invoke(["--systems"]).stdout
    chapter = client.invoke(["--system", "status-effects"]).stdout
    assert "## Petrification" in chapter and "## Modder reference" in chapter
    client.invoke(["--system", "../outside"], failure="topic ID")
    mechanics, = client.commands([{"op": "search", "query": "petrification",
                                    "layer": "reference", "limit": 1}])
    first_hit = mechanics["items"][0]
    assert first_hit["path"] == "reference/mechanics-status-effects.md"
    assert first_hit["text"] == "## Petrification"
    first, second, complete, missing = client.commands([
        {"op": "search", "query": "clock", "limit": 2},
        {"op": "search", "query": "clock", "start": 2, "limit": 2},
        {"op": "search", "query": "clock", "limit": 4},
        {"op": "search", "query": "impossibleconceptxyz", "limit": 2}])
    assert first["total"] > 2 and len(first["items"]) == 2
    assert first["items"] + second["items"] == complete["items"]
    assert first["hasMore"] and first["coverage"]["owners"] > 0
    assert missing["total"] == 0 and not missing["items"] and missing["next"]
    assert missing["coverage"]["missMeaning"]
    midnight, alias = client.commands([{"op": "search", "query": "midnight", "limit": 3},
                                       {"op": "search", "query": "clock_next_date", "limit": 8}])
    assert midnight["expandedVocabulary"] and midnight["items"]
    assert alias["items"] and "clock_next_date" in json.dumps(alias["items"])
    symbol, = client.commands([{"op": "symbol", "name": "clock_next_date"}])
    calls = symbol["resolved"]["directCalls"]
    assert calls["available"] and calls["total"] > 0 and calls["items"]
    assert len(calls["items"]) <= calls["limit"] and calls["qualification"]
    call = calls["items"][0]
    assert call["kind"] == "encoded direct call" and call["instruction"] == "jal"
    listing, = client.commands([{"op": "assembly", "offset": call["romOffset"], "size": 8,
                                 "address": call["ramAddress"]}])
    assert listing[0]["word"] == call["word"]
    word = listing[0]["word"]
    assert word >> 26 == 3
    assert (((call["ramAddress"] + 4) & 0xf0000000) | ((word & 0x03ffffff) << 2)) == call["targetRamAddress"]
    assert call["callerAssembly"] and call["callerPlacement"] and call["evidence"]
    print("PASS bounded deterministic cross-library search, aliases, vocabulary and qualified misses")


def patch_checks(client):
    byte_order = client.rom.read_bytes()
    if byte_order[:4] == bytes.fromhex("37804012"):
        normalized = bytearray(byte_order)
        normalized[::2], normalized[1::2] = byte_order[1::2], byte_order[::2]
    elif byte_order[:4] == bytes.fromhex("80371240"):
        normalized = byte_order
    else:
        raise AssertionError("Expected a z64 or v64 source ROM")
    patch = {"id": "preflight_size", "language": "asm", "source": "nop\nnop\n",
             "offset": 0x1000, "address": 0x80000400, "size": 4,
             "expectedSha256": hashlib.sha256(normalized[0x1000:0x1004]).hexdigest()}
    too_large, invalid_id = client.commands([
        {"op": "patch.check", "patch": patch},
        {"op": "patch.check", "patch": dict(patch, id="hyphenated-id")}])
    assert invalid_id["status"] == "validationFailed"
    assert "my_patch" in invalid_id["diagnostics"][0]["message"]
    assert too_large["compiled"] and not too_large["fits"] and too_large["status"] == "fitFailed"
    assert too_large["capacityBytes"] == 4 and too_large["emittedBytes"] > 4
    assert too_large["overageBytes"] > 0 and too_large["instructions"]
    assert not any(key in too_large for key in ("installedBytes", "headroomBytes", "preservedTailBytes"))
    patch.update(size=32, source="/* heading */\njr $ra // return\nnop # delay\n",
                 expectedSha256=hashlib.sha256(normalized[0x1000:0x1020]).hexdigest())
    retained = client.work / "preflight-artifacts"
    accepted, forbidden = client.commands([
        {"op": "patch.check", "patch": patch, "outputDirectory": str(retained)},
        {"op": "patch.check", "patch": dict(patch, source='.include "host-file.s"\n')}])
    assert accepted["compiled"] and accepted["fits"] and accepted["preflightPassed"]
    assert accepted["preservedTailBytes"] == 32 - accepted["installedBytes"]
    assert not accepted["behaviorVerified"]
    assert not forbidden["compiled"] and forbidden["diagnostics"]
    assert "line" in json.dumps(forbidden["diagnostics"]).lower()
    (client.work / "preflight-report.json").write_text(json.dumps(accepted, indent=2), encoding="utf-8")
    assert accepted["artifacts"] and all(Path(item["path"]).is_file() for item in accepted["artifacts"])
    source_file = client.work / "source-file.s"
    source_file.write_text(patch["source"], encoding="utf-8")
    from_file = {key: value for key, value in patch.items() if key != "source"}
    from_file["sourceFile"] = source_file.name
    project = client.work / "source-file.json"
    client.commands([{"op": "patch.put", "patch": from_file}], "--save-project", project)
    reopened, = client.commands([{"op": "patches"}], "--project", project)
    assert reopened[0]["source"] == source_file.read_bytes().decode("utf-8")
    assert "sourceFile" not in reopened[0]
    client.invoke(["--rom", client.rom, "--commands", "-"],
                  json.dumps([{"op": "patch.check", "patch": dict(patch, sourceFile=source_file.name)}]),
                  failure="source")
    print("PASS authentic compiler preflight, failed fit listings, preserved tails and assembly diagnostics")


def routine_checks(client):
    owners, = client.commands([{"op": "owners", "query": "func_002831E0"}])
    owner = next(row for row in owners if "func_002831E0" in row["targets"])
    assert len(owner["parts"]) == 1 and owner["parts"][0]["size"] >= 12
    outputs = {}
    for label, source in (("routine-original", "lw $v0,0($a0)\njr $ra\nnop\n"),
                          ("routine-candidate", "jr $ra\naddiu $v0,$zero,42\n")):
        outputs[label] = client.output(label)
        client.commands([{"op": "patch.put", "patch": {"id": "routine_fixture", "language": "asm",
                         "owner": "func_002831E0", "source": source}}], "--output", outputs[label])
    original, candidate = outputs["routine-original"], outputs["routine-candidate"]
    base_case = {"name": "loaded-seven", "registers": {"a0": "0x80020000"},
                 "memory": [{"address": "0x80020000", "hex": "00000007"}],
                 "expectOriginal": {"v0": 7}, "expectCandidate": {"v0": 42},
                 "allowDifferences": ["v0"]}
    request = {"op": "routine.check", "candidateRom": str(candidate),
               "entry": {"owner": "func_002831E0"}, "cases": [base_case]}
    unexpected = dict(base_case, name="unapproved-return", allowDifferences=[])
    unknown = {key: value for key, value in base_case.items() if key != "memory"}
    unknown["name"] = "undeclared-input"
    passed, rejected, incomplete = client.commands([
        request, dict(request, cases=[unexpected]), dict(request, cases=[unknown])], rom=original)
    assert passed["conclusive"] and passed["passed"], passed
    assert rejected["conclusive"] and not rejected["passed"], rejected
    assert not incomplete["conclusive"] and not incomplete["passed"], incomplete
    assert incomplete["cases"][0]["original"]["error"]
    unchanged = dict(request, candidateRom=str(original),
                     cases=[dict(base_case, expectCandidate={"v0": 7}, allowDifferences=[])])
    same, = client.commands([unchanged], rom=original)
    assert same["passed"] and same["conclusive"], same
    (client.work / "routine-comparison.json").write_text(
        json.dumps({"intended": passed, "unexpected": rejected, "incomplete": incomplete,
                    "unchanged": same}, indent=2), encoding="utf-8")
    print("PASS executed exported routines, intended/forbidden returns and undeclared-memory rejection")


def extension_checks(client):
    result, = client.commands([{"op": "extension.options", "module": "nonexistent_test_module",
                                "newStorage": True, "requiredBytes": 4096, "limit": 1}])
    assert not result["mutated"] and not result["modules"]
    assert result["selection"]["status"] == "unsupported"
    assert result["requestedExtension"]["status"] == "available"
    assert result["requestedExtension"]["allocation"] == "expansionPak"
    assert result["requestedExtension"]["ramBaseHex"] == "0x80500000"
    assert result["fitsExpansionPak"] is True
    assert result["memoryMap"]["userExpansionPak"]["availableBytes"] > 2000000
    print("PASS extension.options reports inactive module rejection and Expansion Pak 0x80500000+ arena")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("cli", "rom", "work"):
        parser.add_argument("--" + name, type=Path, required=True)
    for name in ("library", "tools"):
        parser.add_argument("--" + name, type=Path)
    client = PortableAuthoring(parser.parse_args())
    before = hashlib.sha256(client.rom.read_bytes()).digest()
    protocol_checks(client)
    discovery_checks(client)
    patch_checks(client)
    routine_checks(client)
    extension_checks(client)
    assert hashlib.sha256(client.rom.read_bytes()).digest() == before


if __name__ == "__main__":
    main()
