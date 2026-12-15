"""Authenticated physical member lookups for maintained C adapters."""
import hashlib
import json
import re
from pathlib import Path


class AcceptedMembers:
    def __init__(self, native: Path):
        self.native = native
        rows = json.loads((native / "game/accepted/rom-owners.json").read_bytes())["sources"]
        self.headers = {h["file"]: h for row in rows for h in row["headers"]}
        self.aliases = {}
        self.by_start = {}
        for row in rows:
            for member in row.get("members", []):
                name, alias = member["symbol"], member["ownerSymbol"]
                if name != alias:
                    self.aliases[alias] = (name, row["targetRanges"][name][0]["address"])
            parts = {p["start"]: p for p in row["parts"] if p["code"]}
            for name, ranges in row["targetRanges"].items():
                region = ranges[0]
                self.by_start[region["start"]] = dict(
                    row, name=name, address=region["address"],
                    parts=[parts[r["start"]] for r in ranges])

    def authenticated(self, file, expected):
        data = (self.native / file).read_bytes()
        if hashlib.sha256(data).hexdigest() != expected.lower():
            raise ValueError(f"Changed C input: {file}")
        return data

    def member(self, start):
        row = self.by_start[start]
        self.authenticated(row["source"], row["sourceSha256"])
        return row

    def bind_prototypes(self, data, symbols):
        text = data.decode("utf-8")
        for alias, (name, address) in self.aliases.items():
            if symbols.get(alias) == address and alias in text:
                text = re.sub(r"\b" + re.escape(alias) + r"\b", name, text)
                symbols[name] = address
        return text.encode("utf-8")

    def adaptation_headers(self, prior):
        result = {}

        def include(file):
            if file in result:
                return
            header = self.headers[file]
            result[file] = header
            body = self.authenticated(file, header["sha256"])
            for name in re.findall(r'^\s*#include "([^"]+)"', body.decode(), re.M):
                root = "game/accepted/library/include/" + name
                include(root if root in self.headers else (Path(file).parent / name).as_posix())

        for header in prior.get("headers", []):
            include(header["file"])
        return list(result.values())
