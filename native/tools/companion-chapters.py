"""Validate the agent-focused CLI game-systems index and mechanics-* reference chapters."""

import argparse
import json
from pathlib import Path
import re


NATIVE = Path(__file__).resolve().parents[1]
DOCS = NATIVE / "docs"
INDEX = DOCS / "game-systems.md"
ROM_OWNERS = NATIVE / "game/accepted/rom-owners.json"
LIBRARY_IMPORTS = NATIVE / "game/accepted/library-imports.json"

REQUIRED_SLUGS = {
    "accuracy",
    "alignment",
    "automatic-classes",
    "battle",
    "chaos-frame",
    "class-change",
    "damage",
    "elements",
    "equipment",
    "experience",
    "growth",
    "item-drops",
    "items",
    "scenario-rewards",
    "shops",
    "squads",
    "status-effects",
    "unity",
    "wild-monsters",
}

REQUIRED_DOMAIN_AND_WORKFLOW_DOCS = {
    "agent-workflows.md",
    "audio-and-sound.md",
    "campaign-world-map.md",
    "combat-animations-and-art.md",
    "names-and-text.md",
    "rom-and-overlays.md",
    "saves-and-playtesting.md",
}

FORBIDDEN_SCRAPER_PATTERNS = [
    "Show original code, bytes, and field layout",
    "Editor-Old/docs/player-wiki.html",
    "Not exposed.",
]

MD_LINK_RE = re.compile(r"\]\(([A-Za-z0-9_-]+\.md)(?:#[A-Za-z0-9_-]+)?\)")
GAME_PATH_RE = re.compile(r"`(game/[A-Za-z0-9_./-]+\.(?:c|h|s|json))`")


def strip_fenced_code(markdown: str) -> str:
    out = []
    in_fence = False
    for line in markdown.splitlines():
        if line.strip().startswith("```"):
            in_fence = not in_fence
            continue
        if not in_fence:
            out.append(line)
    return "\n".join(out)


def load_known_owners(native: Path = NATIVE) -> set[str]:
    known = set()
    rom_owners = native / ROM_OWNERS.relative_to(NATIVE)
    library_imports = native / LIBRARY_IMPORTS.relative_to(NATIVE)
    if rom_owners.exists():
        doc = json.loads(rom_owners.read_text(encoding="utf-8"))
        for src in doc.get("sources", []):
            if name := src.get("name"):
                known.add(name)
            known.update(src.get("targetRanges", {}))
            for tgt in src.get("targets", []):
                known.add(tgt)
    if library_imports.exists():
        doc = json.loads(library_imports.read_text(encoding="utf-8"))
        for imp in doc.get("imports", []):
            for owner in imp.get("owners", []):
                if alias := owner.get("ownerSymbol"):
                    known.add(alias)
                if sym := owner.get("symbol"):
                    known.add(sym)
    return known


def validate_links_and_paths(path: Path, text: str, errors: list[str]) -> None:
    prose = strip_fenced_code(text)
    for match in MD_LINK_RE.finditer(prose):
        target = match.group(1)
        if not (DOCS / target).exists():
            errors.append(f"{path.name}: broken markdown link to {target!r}")
    for match in GAME_PATH_RE.finditer(prose):
        rel = match.group(1)
        if "*" in rel or ".." in rel:
            continue
        if not (NATIVE / rel).exists():
            errors.append(f"{path.name}: missing referenced game file {rel!r}")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check",
        action="store_true",
        help="validate game-systems.md and mechanics-*.md chapters (read-only)",
    )
    parser.add_argument("--native", type=Path, default=NATIVE, help="accepted catalog root")
    args = parser.parse_args()

    errors: list[str] = []

    if not INDEX.exists():
        raise SystemExit(f"Missing {INDEX}")
    index_text = INDEX.read_text(encoding="utf-8")
    validate_links_and_paths(INDEX, index_text, errors)

    if "mechanics-status-effects.md" not in index_text:
        errors.append("game-systems.md must reference mechanics-status-effects.md explicitly")

    chapter_paths = sorted(DOCS.glob("mechanics-*.md"))
    found_slugs: set[str] = set()
    index_links = set(MD_LINK_RE.findall(strip_fenced_code(index_text)))
    known_owners = load_known_owners(args.native)

    for path in chapter_paths:
        slug = path.stem.removeprefix("mechanics-")
        if not re.fullmatch(r"[a-z0-9-]+", slug):
            errors.append(f"{path.name}: invalid mechanics slug {slug!r}")
        found_slugs.add(slug)

        if path.name not in index_links:
            errors.append(f"{path.name}: not linked in game-systems.md")

        text = path.read_text(encoding="utf-8")
        prose = strip_fenced_code(text)
        lines = prose.splitlines()

        if "[Game systems index](game-systems.md)" not in prose:
            errors.append(f"{path.name}: missing '[Game systems index](game-systems.md)' backlink")

        h1s = [ln for ln in lines if ln.startswith("# ")]
        if len(h1s) != 1:
            errors.append(f"{path.name}: expected exactly 1 H1 heading, found {len(h1s)}")

        if not any(re.match(r"^## Modder reference\b", ln) for ln in lines):
            errors.append(f"{path.name}: missing '## Modder reference' section")

        for forbidden in FORBIDDEN_SCRAPER_PATTERNS:
            if forbidden in text:
                errors.append(f"{path.name}: contains legacy scraper string {forbidden!r}")

        validate_links_and_paths(path, text, errors)

        if known_owners:
            for sym in re.findall(r"`((?:battle|character)_[a-z0-9_]+)`", prose):
                if sym not in known_owners:
                    errors.append(f"{path.name}: unknown canonical C symbol {sym!r}")

    missing = sorted(REQUIRED_SLUGS - found_slugs)
    if missing:
        errors.append(f"Missing required mechanics chapters: {missing}")

    validated_domain_docs = 0
    for doc_name in sorted(REQUIRED_DOMAIN_AND_WORKFLOW_DOCS):
        path = DOCS / doc_name
        if not path.exists():
            errors.append(f"Missing required domain/workflow guide: {doc_name}")
            continue
        validated_domain_docs += 1
        if doc_name not in index_links:
            errors.append(f"{doc_name}: not linked in game-systems.md")
        text = path.read_text(encoding="utf-8")
        prose = strip_fenced_code(text)
        lines = prose.splitlines()
        if "[Game systems index](game-systems.md)" not in prose:
            errors.append(f"{doc_name}: missing '[Game systems index](game-systems.md)' backlink")
        h1s = [ln for ln in lines if ln.startswith("# ")]
        if len(h1s) != 1:
            errors.append(f"{doc_name}: expected exactly 1 H1 heading, found {len(h1s)}")
        if not any(re.match(r"^## Modder reference\b", ln) for ln in lines):
            errors.append(f"{doc_name}: missing '## Modder reference' section")
        for forbidden in FORBIDDEN_SCRAPER_PATTERNS:
            if forbidden in text:
                errors.append(f"{doc_name}: contains legacy scraper string {forbidden!r}")
        validate_links_and_paths(path, text, errors)
        if known_owners:
            for sym in re.findall(r"`((?:battle|character)_[a-z0-9_]+)`", prose):
                if sym not in known_owners:
                    errors.append(f"{doc_name}: unknown canonical C symbol {sym!r}")

    status_doc = DOCS / "mechanics-status-effects.md"
    if status_doc.exists():
        status_lines = strip_fenced_code(status_doc.read_text(encoding="utf-8")).splitlines()
        if "## Petrification" not in status_lines:
            errors.append("mechanics-status-effects.md: missing exact '## Petrification' heading")

    damage_doc = DOCS / "mechanics-damage.md"
    if damage_doc.exists():
        damage_lines = strip_fenced_code(damage_doc.read_text(encoding="utf-8")).splitlines()
        if "# Damage" not in damage_lines:
            errors.append("mechanics-damage.md: missing exact '# Damage' heading")

    if errors:
        raise SystemExit("CLI mechanics reference check failed:\n- " + "\n- ".join(errors))

    print(
        f"{len(found_slugs)} CLI mechanics chapters, {validated_domain_docs} domain/workflow guides, "
        f"and game-systems.md verified ({len(known_owners)} indexed ROM/C owner symbols)."
    )


if __name__ == "__main__":
    main()
