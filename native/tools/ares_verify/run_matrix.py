"""Parallel multi-ROM matrix runner for headless Ares v148 OB64 verification."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import pathlib
import subprocess
import sys
import tempfile
import time
from typing import Optional

from ares_verify import ALL_SUITES, verify_rom
from sram_seeder import _cli_env, find_cli_executable, find_n64_toolchain, run_cli_commands


def _build_cli_rom(
    cli_exe: pathlib.Path,
    base_rom: pathlib.Path,
    out_rom: pathlib.Path,
    commands: list[dict],
    toolchain: Optional[pathlib.Path],
) -> dict:
    """Apply CLI mutations and export a candidate ROM in one invocation."""
    tc = toolchain or find_n64_toolchain()
    args = [
        str(cli_exe),
        "--rom",
        str(base_rom.resolve()),
        "--commands",
        "-",
        "--output",
        str(out_rom.resolve()),
    ]
    if tc is not None:
        args.extend(["--tools", str(tc.resolve())])
    proc = subprocess.run(
        args,
        input=json.dumps(commands).encode("utf-8"),
        capture_output=True,
        env=_cli_env(),
        timeout=300.0,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"CLI matrix export failed for {out_rom.name} (rc={proc.returncode}):\n"
            f"STDOUT: {proc.stdout.decode('utf-8', errors='replace')[:1500]}\n"
            f"STDERR: {proc.stderr.decode('utf-8', errors='replace')[:1500]}"
        )
    if not out_rom.is_file():
        raise RuntimeError(f"CLI did not produce {out_rom}")
    out_txt = proc.stdout.decode("utf-8", errors="replace").strip()
    return json.loads(out_txt) if out_txt else {}


def _build_regression_preset(
    base_rom: pathlib.Path,
    work_dir: pathlib.Path,
    cli_exe: pathlib.Path,
    toolchain: Optional[pathlib.Path],
) -> list[dict]:
    """Generate and export the 4 complementary regression archetypes into work_dir."""
    rules_info = run_cli_commands(cli_exe, base_rom, [{"op": "rules"}])["results"][0]
    all_bugfixes = [bf["id"] for bf in rules_info.get("bugfixDefinitions", []) if isinstance(bf, dict) and bf.get("id")]

    entries: list[dict] = [
        {"name": "vanilla_4mb", "rom": str(base_rom.resolve()), "expansionPak": False},
    ]

    # Archetype 2: Minimal full-relink 8 MiB (Class 2 rename + fatigueTierHud + highAttackStreamSplit).
    rom_min_8 = work_dir / "minimal_full_relink_8mb.z64"
    print("  [BUILD] minimal_full_relink_8mb...", flush=True)
    _build_cli_rom(
        cli_exe,
        base_rom,
        rom_min_8,
        [
            {"op": "rename", "kind": "classes", "id": 2, "name": "Warrior"},
            {
                "op": "rules.set",
                "hardwareTarget": "8mb",
                "fatigueTierHud": True,
                "highAttackStreamSplit": True,
                "chaosFrameCounter": True,
                "characterCardLuck": True,
                "squadMenuAlignment": True,
            },
        ],
        toolchain,
    )
    entries.append({"name": "minimal_full_relink_8mb", "rom": str(rom_min_8), "expansionPak": True})

    # Archetype 3: Minimal full-relink Stock 4 MiB (forces ovl_10 full-relink on 4 MiB!).
    rom_min_4 = work_dir / "minimal_full_relink_4mb.z64"
    print("  [BUILD] minimal_full_relink_4mb...", flush=True)
    _build_cli_rom(
        cli_exe,
        base_rom,
        rom_min_4,
        [
            {"op": "rename", "kind": "classes", "id": 2, "name": "Warrior"},
            {
                "op": "rules.set",
                "hardwareTarget": "4mb",
                "highAttackStreamSplit": True,
                "chaosFrameCounter": True,
                "characterCardLuck": True,
                "squadMenuAlignment": True,
            },
        ],
        toolchain,
    )
    entries.append({"name": "minimal_full_relink_4mb", "rom": str(rom_min_4), "expansionPak": False})

    # Archetype 4: Full Stock 4 MiB Combat & Feature Stress Mod:
    # 200+ classes, 280+ items, custom consumable + bag 120, simultaneous 5-target physical attack,
    # status-primary spells (header[1] in {5, 6, 11}), custom attack >= 159, expanded Graduation oath,
    # all display HUDs, highAttackStreamSplit, and all 88 bugfixes on Stock 4 MiB.
    rom_stress = work_dir / "combat_and_features_stress_4mb.z64"
    print(f"  [BUILD] combat_and_features_stress_4mb ({len(all_bugfixes)} bugfixes)...", flush=True)
    stress_cmds: list[dict] = []
    # 36 new classes -> 201 total classes (IDs 166..201).
    for i in range(36):
        donor = 2 if i % 3 == 0 else (5 if i % 3 == 1 else 12)
        stress_cmds.append(
            {"op": "create", "table": "classes", "template": donor, "name": f"Strs{i + 1:02d}"}
        )
    # 4 new equipment items -> 282 total items (IDs 278..281).
    for i in range(4):
        stress_cmds.append(
            {"op": "create", "table": "items", "template": 1, "name": f"StSwd{i + 1}"}
        )
    # 1 new custom consumable (ID 45).
    stress_cmds.append(
        {"op": "create", "table": "consumables", "template": 15, "name": "Stress Orb"}
    )
    # 3 new custom attacks (IDs 159..161):
    #   159: simultaneous multi-target physical attack (playback=1, pattern=2 all enemies) -> stresses lc_effect_ring[16]
    #   160: status-primary ally Power Up (effect=5, pattern=2 all allies) -> stresses 0x1F emission on miss/cap
    #   161: status-primary enemy Power Down (effect=6, pattern=2 all enemies) -> stresses 0x1F emission on miss/immune
    stress_cmds.extend([
        {"op": "create", "table": "attacks", "template": 1, "name": "Overrun5"},
        {
            "op": "attack.set",
            "id": 159,
            "playback": 1,
            "targetPattern": 2,
            "targetSide": 1,
            "powerPercent": 90,
        },
        {"op": "create", "table": "attacks", "template": 100, "name": "WarCry5"},
        {
            "op": "attack.set",
            "id": 160,
            "effect": 5,
            "targetPattern": 2,
            "targetSide": 2,
        },
        {"op": "create", "table": "attacks", "template": 100, "name": "Banshee5"},
        {
            "op": "attack.set",
            "id": 161,
            "effect": 6,
            "targetPattern": 2,
            "targetSide": 1,
        },
        # Assign custom attacks to custom classes 166, 167, 168 (unitSize=1) so custom_combat_5v5 fires all three!
        {"op": "set", "table": "classes", "ids": [166], "values": {"attack0": 159, "attackCount0": 2, "attack1": 159, "attackCount1": 2}},
        {"op": "set", "table": "classes", "ids": [167], "values": {"attack0": 160, "attackCount0": 2, "attack1": 160, "attackCount1": 2, "attack2": 160, "attackCount2": 2}},
        {"op": "set", "table": "classes", "ids": [168], "values": {"attack0": 161, "attackCount0": 2, "attack1": 161, "attackCount1": 2, "attack2": 161, "attackCount2": 2}},
        # Expand Graduation Oath with an extra question (7 questions total).
        {
            "op": "graduation.oath.set",
            "addQuestion": {
                "prompt": "What strength guides thy blade?",
                "reply": "I fight with @%0.",
            },
        },
        # Add 4 custom movement types (IDs 8..11) so Stage Map exercises custom movement >= 10
        # (where unpatched D_801EB2F0[10+] reads 0xFFFFFFFF NaN and triggers VR4300 Exc=15 FPE!).
        {"op": "create", "table": "movementTypes", "template": 2, "name": "StressPlainCav"},
        {"op": "create", "table": "movementTypes", "template": 6, "name": "StressMarshCav"},
        {"op": "create", "table": "movementTypes", "template": 3, "name": "StressForestCav"},
        {"op": "create", "table": "movementTypes", "template": 5, "name": "StressSnowCav"},
        {
            "op": "rules.set",
            "hardwareTarget": "4mb",
            "fatigueTierHud": True,
            "highAttackStreamSplit": True,
            "chaosFrameCounter": True,
            "characterCardLuck": True,
            "squadMenuAlignment": True,
            "gameRules": {"consumableBagCapacity": 120},
            "bugfixes": all_bugfixes,
        },
    ])
    _build_cli_rom(cli_exe, base_rom, rom_stress, stress_cmds, toolchain)
    entries.append({"name": "combat_and_features_stress_4mb", "rom": str(rom_stress), "expansionPak": False})
    return entries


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
    res = verify_rom(
        rom_path=pathlib.Path(entry["rom"]),
        ares_exe=ares_exe,
        cli_exe=cli_exe,
        expansion_pak=entry.get("expansionPak"),
        fixture=entry.get("fixture", entry.get("name", "")),
        capture_dir=entry.get("captureDir"),
        force_interpreter=bool(entry.get("interpreter", False)),
        port=base_port + idx,
        tier=tier,
        quick=quick,
        suites=suites,
        scenarios=scenarios,
        cutscenes=cutscenes,
    )
    if entry.get("name"):
        res["archetype"] = entry["name"]
    return res


def main(argv: Optional[list[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="Run parallel Ares v148 verification matrix")
    parser.add_argument("--gwc", type=pathlib.Path, help="Run the same Stock GWC export on 4 and 8 MiB installed RAM")
    parser.add_argument("--capture-dir", type=pathlib.Path)
    parser.add_argument("--roms", nargs="+", default=None, help="ROM specs: path[:4mb|:8mb]")
    parser.add_argument(
        "--preset",
        choices=("regression",),
        default=None,
        help="Build and test built-in 4-archetype regression matrix",
    )
    parser.add_argument("--base-rom", type=pathlib.Path, default=None, help="Clean retail ROM for --preset")
    parser.add_argument("--toolchain", type=pathlib.Path, default=None, help="N64 MIPS toolchain dir for --preset")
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

    if not args.roms and not args.preset and not args.gwc:
        parser.error("Provide --roms, --gwc or --preset regression")

    t0 = time.monotonic()
    with tempfile.TemporaryDirectory(prefix="lc_ares_matrix_") as tmpdir:
        entries: list[dict] = []
        if args.preset == "regression":
            base_rom = args.base_rom
            if base_rom is None:
                env_rom = os.environ.get("LORDLY_TEST_ROM", "").strip()
                if env_rom:
                    base_rom = pathlib.Path(env_rom)
            if not base_rom or not base_rom.is_file():
                parser.error("--preset regression requires --base-rom or $LORDLY_TEST_ROM")
            cli_path = find_cli_executable(str(args.cli) if args.cli else None)
            tc_path = find_n64_toolchain(str(args.toolchain) if args.toolchain else None)
            print(f"=== Building 4-archetype regression matrix onto {base_rom.name} ===", flush=True)
            entries.extend(_build_regression_preset(base_rom, pathlib.Path(tmpdir), cli_path, tc_path))

        if args.gwc:
            for expansion in (False, True):
                entries.append({"name": "gwc_stock_8mb" if expansion else "gwc_stock_4mb",
                                "fixture": "gwc", "rom": str(args.gwc), "expansionPak": expansion})
        for spec in (args.roms or []):
            exp_pak: Optional[bool] = None
            rom_str = spec
            if spec.lower().endswith(":4mb"):
                rom_str = spec[:-4]
                exp_pak = False
            elif spec.lower().endswith(":8mb"):
                rom_str = spec[:-4]
                exp_pak = True
            entries.append({"rom": rom_str, "expansionPak": exp_pak})

        if args.capture_dir:
            for idx, entry in enumerate(entries):
                entry["captureDir"] = args.capture_dir / entry.get("name", str(idx))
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
            "preset": args.preset,
            "wallElapsed_s": round(time.monotonic() - t0, 2),
            "results": results,
        }
        if args.json_out is not None:
            args.json_out.parent.mkdir(parents=True, exist_ok=True)
            args.json_out.write_text(json.dumps(summary, indent=2), encoding="utf-8")

        print(f"\n=== MATRIX RESULT: {'PASS' if all_ok else 'FAIL'} ({summary['wallElapsed_s']:.1f}s wall) ===")
        for r in results:
            label = r.get("archetype") or r["romName"]
            print(f"  {'PASS' if r['ok'] else 'FAIL'}  {label} ({r['totalElapsed_s']:.1f}s)")
        return 0 if all_ok else 1


if __name__ == "__main__":
    sys.exit(main())
