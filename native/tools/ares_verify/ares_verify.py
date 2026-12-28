"""CLI entrypoint for headless Ares v148 live-ROM verification of Ogre Battle 64."""

from __future__ import annotations

import argparse
import json
import os
import pathlib
import sys
import time
import traceback
from typing import Optional

from gdb_client import AresInstance, find_ares_executable
from ob64_probes import (
    inspect_rom_metadata,
    suite_battles,
    suite_boot_and_load,
    suite_chronicle,
    suite_cutscenes,
    suite_stage_maps,
    suite_world_army_shop,
)
from sram_seeder import find_cli_executable, seed_lab_sram

ALL_SUITES = ("boot", "world", "stages", "battles", "cutscenes", "chronicle")


def verify_rom(
    rom_path: pathlib.Path,
    ares_exe: Optional[pathlib.Path] = None,
    cli_exe: Optional[pathlib.Path] = None,
    expansion_pak: Optional[bool] = None,
    force_interpreter: bool = False,
    port: int = 9123,
    tier: str = "full",
    suites: Optional[list[str]] = None,
    fail_ppm_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Run requested verification suites on a single ROM inside one persistent Ares session."""
    t_all = time.monotonic()
    rom_path = rom_path.resolve()
    ares_path = find_ares_executable(str(ares_exe) if ares_exe else None)
    cli_path = find_cli_executable(str(cli_exe) if cli_exe else None)
    meta = inspect_rom_metadata(rom_path)
    use_exp_pak = meta.is_8mb_target if expansion_pak is None else expansion_pak
    selected = list(suites) if suites else list(ALL_SUITES)
    if "boot" not in selected:
        selected.insert(0, "boot")

    if fail_ppm_dir is not None:
        fail_ppm_dir.mkdir(parents=True, exist_ok=True)

    sram_bytes, sram_meta = seed_lab_sram(rom_path, cli_exe=cli_path)

    report: dict = {
        "rom": str(rom_path),
        "romName": rom_path.name,
        "expansionPak": use_exp_pak,
        "forceInterpreter": force_interpreter,
        "tier": tier,
        "metadata": {
            "hasLc05Clas": meta.has_lc05clas,
            "zeroSmcHighAttack": meta.zero_smc_high_attack,
            "overflowRamBase": hex(meta.overflow_ram_base) if meta.overflow_ram_base else None,
            "overflowIs4mb": meta.overflow_is_4mb,
            "bugfixCount": meta.bugfix_count,
        },
        "sram": sram_meta,
        "suites": {},
        "ok": True,
    }

    with AresInstance(
        rom_path=rom_path,
        ares_exe=ares_path,
        port=port,
        expansion_pak=use_exp_pak,
        force_interpreter=force_interpreter,
        sram_bytes=sram_bytes,
    ) as (ares, gdb):
        for name in selected:
            try:
                if name == "boot":
                    res = suite_boot_and_load(ares, gdb, meta, sram_meta)
                elif name == "world":
                    res = suite_world_army_shop(ares, gdb, meta)
                elif name == "stages":
                    keys = [1, 2, 11] if tier == "full" else [1]
                    res = suite_stage_maps(ares, gdb, meta, scenario_keys=keys)
                elif name == "battles":
                    res = suite_battles(
                        ares, gdb, meta, full_tier=(tier == "full"), fail_ppm_dir=fail_ppm_dir
                    )
                elif name == "cutscenes":
                    sels = [542, 2, 31, 1, 1078, 300] if tier == "full" else [542, 31]
                    res = suite_cutscenes(ares, gdb, meta, selectors=sels)
                elif name == "chronicle":
                    res = suite_chronicle(ares, gdb, meta)
                else:
                    raise ValueError(f"Unknown suite: {name}")
                report["suites"][name] = res
                print(f"  [PASS] {rom_path.name} :: {name} ({res.get('elapsed_s', 0):.1f}s)", flush=True)
            except Exception as exc:
                report["ok"] = False
                if fail_ppm_dir is not None:
                    try:
                        from gdb_client import write_ppm_rgba5551
                        fb = gdb.capture_vi_framebuffer()
                        if fb:
                            write_ppm_rgba5551(fail_ppm_dir / f"{rom_path.stem}_{name}_fail.ppm", fb)
                    except Exception:
                        pass
                report["suites"][name] = {
                    "ok": False,
                    "error": str(exc),
                    "traceback": traceback.format_exc(),
                }
                print(f"  [FAIL] {rom_path.name} :: {name}: {exc}", flush=True)
                # Abort remaining suites in this Ares process on fatal failure/crash.
                break

    report["totalElapsed_s"] = round(time.monotonic() - t_all, 2)
    return report


def main(argv: Optional[list[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="Headless Ares v148 OB64 live-ROM verification suite")
    parser.add_argument("--rom", type=pathlib.Path, default=None, help="Path to OB64 ROM (.z64/.v64), defaults to $LORDLY_TEST_ROM")
    parser.add_argument("--ares", type=pathlib.Path, default=None, help="Path to ares.exe")
    parser.add_argument("--cli", type=pathlib.Path, default=None, help="Path to LordlyCaliber-cli.exe")
    parser.add_argument("--exp-pak", action="store_true", default=None, help="Force 8 MiB Expansion Pak")
    parser.add_argument("--stock-4mb", action="store_true", help="Force 4 MiB Stock N64")
    parser.add_argument("--interpreter", action="store_true", help="Force Ares CPU interpreter mode")
    parser.add_argument("--port", type=int, default=9123, help="GDB TCP port")
    parser.add_argument("--tier", choices=("smoke", "full"), default="full", help="Suite breadth")
    parser.add_argument("--suites", nargs="+", choices=ALL_SUITES, default=None, help="Specific suites")
    parser.add_argument("--json-out", type=pathlib.Path, default=None, help="Write JSON report")
    parser.add_argument("--fail-ppm-dir", type=pathlib.Path, default=None, help="Save PPM on visual failure")
    parser.add_argument(
        "--skip-if-unconfigured",
        action="store_true",
        help="Exit 77 (CTest SKIP) when ROM, Ares, or CLI executable is unavailable",
    )
    args = parser.parse_args(argv)
    if args.rom is None:
        env_rom = os.environ.get("LORDLY_TEST_ROM", "").strip()
        if env_rom:
            args.rom = pathlib.Path(env_rom)

    if args.skip_if_unconfigured:
        if not args.rom or not args.rom.is_file():
            print("SKIP: LORDLY_TEST_ROM not configured or missing.", flush=True)
            return 77
        try:
            find_ares_executable(str(args.ares) if args.ares else None)
            find_cli_executable(str(args.cli) if args.cli else None)
        except FileNotFoundError as exc:
            print(f"SKIP: {exc}", flush=True)
            return 77
    elif not args.rom:
        parser.error("the following arguments are required: --rom (or set LORDLY_TEST_ROM)")

    exp_pak: Optional[bool] = None
    if args.stock_4mb:
        exp_pak = False
    elif args.exp_pak:
        exp_pak = True

    print(f"=== Ares v148 Verify: {args.rom.name} (tier={args.tier}, port={args.port}) ===", flush=True)
    report = verify_rom(
        rom_path=args.rom,
        ares_exe=args.ares,
        cli_exe=args.cli,
        expansion_pak=exp_pak,
        force_interpreter=args.interpreter,
        port=args.port,
        tier=args.tier,
        suites=args.suites,
        fail_ppm_dir=args.fail_ppm_dir,
    )
    if args.json_out is not None:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(json.dumps(report, indent=2), encoding="utf-8")

    status = "PASS" if report["ok"] else "FAIL"
    print(f"=== RESULT: {status} ({report['totalElapsed_s']:.1f}s) ===", flush=True)
    return 0 if report["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
