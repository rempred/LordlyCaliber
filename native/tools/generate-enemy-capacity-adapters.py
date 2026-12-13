"""Requalify maintained C adapters against their accepted physical owners."""
import hashlib
import json
from pathlib import Path
from accepted_members import AcceptedMembers

native = Path(__file__).resolve().parents[1]
accepted = AcceptedMembers(native)
path = native / "game/scenarios/capacity/owners.json"
catalog = json.loads(path.read_bytes())
for owner in catalog["owners"]:
    original = accepted.member(owner["start"])
    assert original["source"] == owner["source"]
    assert original["address"] == owner["address"]
    accepted.authenticated(owner["source"], owner["sourceSha256"])
    owner["headers"] = accepted.adaptation_headers(owner)
    source = native / owner["adaptedSource"]
    owner["adaptedSha256"] = hashlib.sha256(source.read_bytes()).hexdigest()
path.write_text(json.dumps(catalog, indent=2) + "\n", encoding="utf-8", newline="\n")
print(f"Qualified {len(catalog['owners'])} capacity adapters.")
