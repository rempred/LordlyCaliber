"""Generate the portable, searchable chapters from the editor's offline Player's Companion."""

import argparse
from dataclasses import dataclass, field
from html.parser import HTMLParser
import json
from pathlib import Path
import re


NATIVE = Path(__file__).resolve().parents[1]
SOURCE = NATIVE.parent / "Editor-Old/docs/player-wiki.html"
IMPORTS = NATIVE / "game/accepted/library-imports.json"
OUT = NATIVE / "docs"


def load_symbol_renames():
    renames = {"func_00044aa4": "character_apply_level_up"}
    if not IMPORTS.exists():
        return renames
    doc = json.loads(IMPORTS.read_text(encoding="utf-8"))
    for imp in doc.get("imports", []):
        for owner in imp.get("owners", []):
            sym = owner.get("symbol", "")
            phys = owner.get("physicalOwners", [])
            if sym and not sym.lower().startswith("func_") and phys:
                rom_start = phys[0].get("romStart")
                if isinstance(rom_start, int):
                    renames[f"func_{rom_start:08x}"] = sym
    return renames


SYMBOL_RENAMES = load_symbol_renames()
SYMBOL_PATTERN = re.compile(
    r"\b(" + "|".join(re.escape(k) for k in sorted(SYMBOL_RENAMES, key=len, reverse=True)) + r")\b",
    flags=re.IGNORECASE,
)

TABLE_REPLACEMENTS = [
    (
        r"(\|\s*Leader affinity\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Rules and Balance → Leader Affinity (`rules` / `rules.set`)\2",
    ),
    (
        r"(\|\s*Evolution rows\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Classes → Promotion (`promotions` / `promotion.set`)\2",
    ),
    (
        r"(\|\s*Attack conversion rows\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Classes → Promotion (`promotions` / `promotion.set`)\2",
    ),
    (
        r"(\|\s*Action records\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Attacks and Effects (`attacks` / `attack.set`)\2",
    ),
    (
        r"(\|\s*Attack element\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Attacks and Effects (`attacks` / `attack.set`)\2",
    ),
    (
        r"(\|\s*Attack status bytes\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Attacks and Effects (`attacks` / `attack.set`)\2",
    ),
    (
        r"(\|\s*Weapon on-hit ailment\s*\|[^|]+\|[^|]+\|\s*)Items tab, raw B23(\s*\|)",
        r"\1Items and Shops → Equipment (`set` `statusOnHit`, including Poison / Power Up / Power Down)\2",
    ),
    (
        r"(\|\s*Element matchup\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Rules and Balance (`rules.set` `elementAffinity` scale; full matrix via `patch.put`)\2",
    ),
    (
        r"(\|\s*(?:Weapon/spell matchup|Weapon × spell element)\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Rules and Balance (`rules.set` `weaponAffinity` scale; full matrix via `patch.put`)\2",
    ),
    (
        r"(\|\s*Kill table: tactic\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Rules and Balance (`rules.set` `tacticAuto`..`tacticWeak`)\2",
    ),
    (
        r"(\|\s*Poison strength\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Rules and Balance → Status effects (`rules.set` `poisonStrength`)\2",
    ),
    (
        r"(\|\s*Power Up / Power Down step\s*\|[^|]+\|[^|]+\|\s*)Not exposed(\s*\|)",
        r"\1Rules and Balance → Status effects (`rules.set` `powerUpStrength` / `powerDownStrength`)\2",
    ),
]


@dataclass
class Element:
    tag: str
    attrs: dict
    children: list = field(default_factory=list)


class Articles(HTMLParser):
    def __init__(self):
        super().__init__()
        self.roots = []
        self.stack = []

    def handle_starttag(self, tag, attrs):
        if tag != "article" and not self.stack:
            return
        node = Element(tag, dict(attrs))
        if self.stack:
            self.stack[-1].children.append(node)
        else:
            self.roots.append(node)
        if tag not in {"area", "base", "br", "col", "embed", "hr", "img", "input", "link",
                       "meta", "param", "source", "track", "wbr"}:
            self.stack.append(node)

    def handle_endtag(self, tag):
        if self.stack and self.stack[-1].tag == tag:
            self.stack.pop()

    def handle_data(self, text):
        if self.stack:
            self.stack[-1].children.append(text)


def compact(s):
    return " ".join(s.split())


def plain(node):
    if isinstance(node, str):
        return node
    return "".join(plain(child) for child in node.children)


def render(node):
    if isinstance(node, str):
        return re.sub(r"\s+", " ", node)
    tag, attrs = node.tag, node.attrs
    classes = attrs.get("class", "").split()
    if tag in {"nav", "button", "script", "style", "select", "label", "img"} or (
        "article-kicker" in classes or "recipe-tool" in classes):
        return ""
    if tag == "pre":
        return "\n\n```\n" + plain(node).strip("\n") + "\n```\n\n"
    if "fraction" in classes:
        parts = [compact(render(x)) for x in node.children if isinstance(x, Element)]
        if len(parts) != 2:
            raise ValueError(f"Unrecognized fraction: {parts}")
        return "(" + parts[0] + " / " + parts[1] + ")"
    if tag == "tr":
        cells = [x for x in node.children if isinstance(x, Element) and x.tag in {"th", "td"}]
        values = [compact(render(c)).replace("|", r"\|") for c in cells]
        line = "| " + " | ".join(values) + " |\n"
        if cells and all(c.tag == "th" for c in cells):
            line += "| " + " | ".join("---" for _ in cells) + " |\n"
        return line
    if tag == "ol":
        items = [c for c in node.children if isinstance(c, Element) and c.tag == "li"]
        return "\n\n" + "\n".join(f"{i}. {render(c).removeprefix('- ').strip()}"
                                  for i, c in enumerate(items, 1)) + "\n\n"
    content = "".join(render(x) for x in node.children)
    if tag in {"h1", "h2", "h3", "h4", "h5", "h6"}:
        return "\n\n" + "#" * int(tag[1]) + " " + compact(content) + "\n\n"
    if tag in {"p", "section", "table", "ul", "dl", "figure", "details"}:
        return "\n\n" + content.strip() + "\n\n"
    if tag in {"div", "dd", "figcaption", "br"}:
        return "\n" + content.strip() + "\n"
    if tag in {"summary", "dt"}:
        return "\n\n**" + compact(content) + "**\n\n"
    if tag == "li":
        return "- " + content.strip() + "\n"
    if tag == "code":
        return "`" + content.strip() + "`"
    return content


def rewrite_prose(text):
    text = SYMBOL_PATTERN.sub(lambda m: SYMBOL_RENAMES[m.group(1).lower()], text)
    for pattern, repl in TABLE_REPLACEMENTS:
        text = re.sub(pattern, repl, text)
    text = text.replace(
        "Not exposed. Edit the ROM directly and fix the checksum.",
        "Exposed in Attacks and Effects (`attacks` / `attack.set`), Items and Shops (`set` `statusOnHit`), "
        "and Rules and Balance (`rules` / `rules.set`). For custom code/data changes, use CLI `patch.check` "
        "and `patch.put` so export preserves descriptors and updates the CIC-6102 checksum automatically.",
    )
    text = re.sub(
        r"(\*\*In the Editor\*\*\n\n)Not exposed\.",
        r"\1Check `rules`, `attacks`, `promotions`, and `domains` in the native editor or CLI first; "
        r"for unexposed code constants, use `patch.check` and `patch.put` rather than raw hex edits.",
        text,
    )
    return text


def chapter(node):
    blocks = render(node).strip()
    chunks = blocks.split("```")
    for i in range(0, len(chunks), 2):
        chunks[i] = "\n".join(s.strip() for s in chunks[i].split("\n"))
        chunks[i] = re.sub(r"\n{3,}", "\n\n", chunks[i])
        chunks[i] = rewrite_prose(chunks[i])
    for i in range(1, len(chunks), 2):
        chunks[i] = SYMBOL_PATTERN.sub(lambda m: SYMBOL_RENAMES[m.group(1).lower()], chunks[i])
    return ("<!-- Generated by native/tools/companion-chapters.py from "
            "Editor-Old/docs/player-wiki.html. -->\n\n[Game systems index](game-systems.md)\n\n"
            + "```".join(chunks).strip() + "\n")


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--check", action="store_true", help="check the committed chapters without writing")
    options = args.parse_args()
    parser = Articles()
    parser.feed(SOURCE.read_text(encoding="utf-8"))
    parser.close()
    if parser.stack or not parser.roots:
        raise ValueError("Incomplete Companion article markup")
    expected = set()
    for article in parser.roots:
        slug = article.attrs["data-wiki-page"]
        if not re.fullmatch(r"[a-z0-9-]+", slug) or slug in expected:
            raise ValueError(f"Invalid or duplicate article ID {slug!r}")
        expected.add(slug)
        output = OUT / f"mechanics-{slug}.md"
        body = chapter(article)
        if "\n# " + article.attrs["data-title"] + "\n" not in body:
            raise ValueError(f"Missing player heading in {slug}")
        if "## Modder reference" not in body:
            raise ValueError(f"Missing modder reference in {slug}")
        if options.check:
            if not output.exists() or output.read_text(encoding="utf-8") != body:
                raise SystemExit(f"Regenerate {output.name}")
        else:
            output.write_bytes(body.encode("utf-8"))
    actual = {p.stem.removeprefix("mechanics-") for p in OUT.glob("mechanics-*.md")}
    if unexpected := actual - expected:
        raise SystemExit(f"Obsolete generated chapters: {sorted(unexpected)}")
    print(f"{len(expected)} Companion chapters {'verified' if options.check else 'generated'} "
          f"({len(SYMBOL_RENAMES)} canonical C symbol mappings).")


if __name__ == "__main__":
    main()
