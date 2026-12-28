"""Parallel multi-ROM matrix runner for headless Ares v148 OB64 verification."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import pathlib
import sys
import time
from typing import Optional

from ares_verify import ALL_SUITES, verify_rom


def _run_entry(
    entry: dict,
    idx: int,
    base_port: int,
    ares_exe: Optional[pathlib.Path],
    cli_exe: Optional[pathlib.Path],
    tier: str,
    quick: bool,
    suites: Optional[list[str]],
    scenarios: Optional[list[int]],
    cutscenes: Optional[list[int]],
) -> dict:
    return verify_rom(
        rom_path=pathlib.Path(entry["rom"]),
        ares_exe=ares_exe,
        cli_exe=cli_exe,
        expansion_pak=entry.get("expansionPak"),
        force_interpreter=bool(entry.get("interpreter", False)),
        port=base_port + idx,
        tier=tier,
        quick=quick,
        suites=suites,
        scenarios=scenarios,
        cutscenes=cutscenes,
    )


def main(argv: Optional[list[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="Run parallel Ares v148 verification matrix")
    parser.add_argument("--roms", nargs="+", required=True, help="ROM specs: path[:4mb|:8mb]")
    parser.add_argument("--ares", type=pathlib.Path, default=None)
    parser.add_argument("--cli", type=pathlib.Path, default=None)
    parser.add_argument("--base-port", type=int, default=9123)
    parser.add_argument("--workers", type=int, default=4)
    parser.add_argument("--tier", choices=("smoke", "full"), default="full")
    parser.add_argument("--quick", action="store_true", help="Fast mode (skip Quest 3D wait; early-exit Battle 4A)")
    parser.add_argument("--suites", nargs="+", choices=ALL_SUITES, default=None)
    parser.add_argument("--scenarios", nargs="+", type=int, default=None)
    parser.add_argument("--cutscenes", nargs="+", type=int, default=None)
    parser.add_argument("--json-out", type=pathlib.Path, default=None)
    args = parser.parse_args(argv)

    entries: list[dict] = []
    for spec in args.roms:
        exp_pak: Optional[bool] = None
        rom_str = spec
        if spec.lower().endswith(":4mb"):
            rom_str = spec[:-4]
            exp_pak = False
        elif spec.lower().endswith(":8mb"):
            rom_str = spec[:-4]
            exp_pak = True
        entries.append({"rom": rom_str, "expansionPak": exp_pak})

    t0 = time.monotonic()
    results: list[dict] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(args.workers, len(entries))) as pool:
        futs = [
            pool.submit(
                _run_entry,
                entry,
                i,
                args.base_port,
                args.ares,
                args.cli,
                args.tier,
                args.quick,
                args.suites,
                args.scenarios,
                args.cutscenes,
            )
            for i, entry in enumerate(entries)
        ]
        for fut in futs:
            results.append(fut.result())

    all_ok = all(r.get("ok", False) for r in results)
    summary = {
        "ok": all_ok,
        "wallElapsed_s": round(time.monotonic() - t0, 2),
        "results": results,
    }
    if args.json_out is not None:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(summary, indent=2), encoding="utf-8")

    print(f"\n=== MATRIX RESULT: {'PASS' if all_ok else 'FAIL'} ({summary['wallElapsed_s']:.1f}s wall) ===")
    for r in results:
        print(f"  {'PASS' if r['ok'] else 'FAIL'}  {r['romName']} ({r['totalElapsed_s']:.1f}s)")
    return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
