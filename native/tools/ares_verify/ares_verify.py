"""CLI entrypoint for headless Ares v148 live-ROM verification of Ogre Battle 64."""

from __future__ import annotations

import argparse
import json
import os
import pathlib
import sys
import tempfile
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
    suite_suspend_save_resume,
    suite_world_army_shop,
)
from sram_seeder import export_project_to_rom, find_cli_executable, find_n64_toolchain, seed_lab_sram

ALL_SUITES = ("boot", "world", "stages", "suspend", "battles", "cutscenes", "chronicle")
SMOKE_DEFAULT_SUITES = ("boot", "world", "stages", "battles", "cutscenes", "chronicle")


def verify_rom(
    rom_path: pathlib.Path,
    ares_exe: Optional[pathlib.Path] = None,
    cli_exe: Optional[pathlib.Path] = None,
    expansion_pak: Optional[bool] = None,
    force_interpreter: bool = False,
    port: int = 9123,
    tier: str = "full",
    quick: bool = False,
    suites: Optional[list[str]] = None,
    scenarios: Optional[list[int]] = None,
    cutscenes: Optional[list[int]] = None,
    fail_ppm_dir: Optional[pathlib.Path] = None,
    capture_dir: Optional[pathlib.Path] = None,
    export_report: Optional[dict] = None,
    fixture: str = "",
) -> dict:
    """Run requested verification suites on a single ROM inside one persistent Ares session."""
    t_all = time.monotonic()
    rom_path = rom_path.resolve()
    ares_path = find_ares_executable(str(ares_exe) if ares_exe else None)
    cli_path = find_cli_executable(str(cli_exe) if cli_exe else None)
    meta = inspect_rom_metadata(rom_path)
    meta.fixture = fixture
    use_exp_pak = meta.is_8mb_target if expansion_pak is None else expansion_pak
    if suites:
        selected = list(suites)
    elif tier == "smoke" or quick:
        selected = list(SMOKE_DEFAULT_SUITES)
    else:
        selected = list(ALL_SUITES)
    if "boot" not in selected:
        selected.insert(0, "boot")

    if not __debug__:
        raise RuntimeError("ares_verify requires Python assertions enabled (do not run with -O)")
    if fail_ppm_dir is not None:
        fail_ppm_dir.mkdir(parents=True, exist_ok=True)

    sram_bytes, sram_meta = seed_lab_sram(rom_path, cli_exe=cli_path)

    report: dict = {
        "rom": str(rom_path),
        "romName": rom_path.name,
        "fixture": fixture,
        "expansionPak": use_exp_pak,
        "forceInterpreter": force_interpreter,
        "tier": tier,
        "quick": quick,
        "metadata": {
            "hasLc05Clas": meta.has_lc05clas,
            "zeroSmcHighAttack": meta.zero_smc_high_attack,
            "overflowRamBase": hex(meta.overflow_ram_base) if meta.overflow_ram_base else None,
            "overflowIs4mb": meta.overflow_is_4mb,
            "bugfixCount": meta.bugfix_count,
            "capacityBase": hex(meta.capacity_base) if meta.capacity_base else None,
            "customScenarioKeys": meta.custom_scenario_keys,
        },
        "sram": sram_meta,
        "suites": {},
        "ok": True,
    }
    if export_report is not None:
        report["projectExport"] = {
            "buildTelemetry": export_report.get("buildTelemetry"),
            "notes": export_report.get("notes", []),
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
                    res = suite_boot_and_load(ares, gdb, meta, sram_meta, quick=quick)
                elif name == "world":
                    res = suite_world_army_shop(
                        ares, gdb, meta, sram_meta=sram_meta, quick=quick, capture_dir=capture_dir
                    )
                elif name == "stages":
                    if scenarios:
                        keys = list(scenarios)
                    elif tier == "full" and not quick:
                        keys = [1, 2, 11]
                        if meta.custom_scenario_keys:
                            keys.append(meta.custom_scenario_keys[0])
                    else:
                        keys = [1]
                    if fixture == "gwc" and 2 not in keys:
                        keys.append(2)
                    res = suite_stage_maps(ares, gdb, meta, scenario_keys=keys, capture_dir=capture_dir)
                elif name == "suspend":
                    suspend_key = scenarios[0] if scenarios else 1
                    res = suite_suspend_save_resume(ares, gdb, meta, scenario_key=suspend_key)
                elif name == "battles":
                    res = suite_battles(
                        ares,
                        gdb,
                        meta,
                        full_tier=(tier == "full"),
                        quick=quick,
                        sram_meta=sram_meta,
                        fail_ppm_dir=fail_ppm_dir,
                        capture_dir=capture_dir,
                    )
                elif name == "cutscenes":
                    if cutscenes:
                        sels = list(cutscenes)
                    elif tier == "full" and not quick:
                        sels = [542, 10, 2, 31, 1, 1078, 300]
                    else:
                        sels = [542, 10, 31]
                    res = suite_cutscenes(
                        ares,
                        gdb,
                        meta,
                        selectors=sels,
                        full_tier=(tier == "full" and not quick),
                        capture_dir=capture_dir,
                    )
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
    parser.add_argument("--project", type=pathlib.Path, default=None, help="Build and test a .lcproject / project.json against --base-rom")
    parser.add_argument("--base-rom", type=pathlib.Path, default=None, help="Clean retail ROM for --project export (defaults to --rom / $LORDLY_TEST_ROM)")
    parser.add_argument("--toolchain", type=pathlib.Path, default=None, help="N64 MIPS compiler directory for --project export")
    parser.add_argument("--ares", type=pathlib.Path, default=None, help="Path to ares.exe")
    parser.add_argument("--cli", type=pathlib.Path, default=None, help="Path to LordlyCaliber-cli.exe")
    parser.add_argument("--fixture", choices=("gwc",), default="")
    parser.add_argument("--exp-pak", action="store_true", default=None, help="Force 8 MiB Expansion Pak")
    parser.add_argument("--stock-4mb", action="store_true", help="Force 4 MiB Stock N64")
    parser.add_argument("--interpreter", action="store_true", help="Force Ares CPU interpreter mode")
    parser.add_argument("--port", type=int, default=9123, help="GDB TCP port")
    parser.add_argument("--tier", choices=("smoke", "full"), default="full", help="Suite breadth")
    parser.add_argument("--quick", action="store_true", help="Fast single-ROM inner loop (skip Quest 3D wait; early-exit Battle 4A)")
    parser.add_argument("--suites", nargs="+", choices=ALL_SUITES, default=None, help="Specific suites")
    parser.add_argument("--scenarios", nargs="+", type=int, default=None, help="Override Stage Map scenario keys")
    parser.add_argument("--cutscenes", nargs="+", type=int, default=None, help="Override Director cutscene selectors")
    parser.add_argument("--json-out", type=pathlib.Path, default=None, help="Write JSON report")
    parser.add_argument("--fail-ppm-dir", type=pathlib.Path, default=None, help="Save PPM on visual failure")
    parser.add_argument("--capture-dir", type=pathlib.Path, default=None, help="Save key scene PPM screenshots")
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
    base_rom = args.base_rom or args.rom

    if args.skip_if_unconfigured:
        if not base_rom or not base_rom.is_file():
            print("SKIP: LORDLY_TEST_ROM not configured or missing.", flush=True)
            return 77
        try:
            find_ares_executable(str(args.ares) if args.ares else None)
            find_cli_executable(str(args.cli) if args.cli else None)
        except FileNotFoundError as exc:
            print(f"SKIP: {exc}", flush=True)
            return 77
    elif args.project is not None:
        if not args.project.exists():
            parser.error(f"--project path does not exist: {args.project}")
        if not base_rom or not base_rom.is_file():
            parser.error("--project requires --base-rom (or --rom / $LORDLY_TEST_ROM)")
    elif not args.rom:
        parser.error("the following arguments are required: --rom (or set LORDLY_TEST_ROM)")

    exp_pak: Optional[bool] = None
    if args.stock_4mb:
        exp_pak = False
    elif args.exp_pak:
        exp_pak = True

    with tempfile.TemporaryDirectory(prefix="lc_ares_proj_") as tmpdir:
        target_rom = args.rom
        export_report: Optional[dict] = None
        if args.project is not None:
            cli_path = find_cli_executable(str(args.cli) if args.cli else None)
            tc_path = find_n64_toolchain(str(args.toolchain) if args.toolchain else None)
            target_rom = pathlib.Path(tmpdir) / f"{args.project.stem}_built.z64"
            t_exp = time.monotonic()
            print(f"=== Exporting project {args.project.name} onto {base_rom.name} ===", flush=True)
            export_report = export_project_to_rom(
                cli_exe=cli_path,
                base_rom=base_rom,
                project_path=args.project,
                out_rom=target_rom,
                toolchain=tc_path,
            )
            print(f"  [EXPORT OK] {target_rom.name} ({time.monotonic() - t_exp:.1f}s)", flush=True)

        mode_tag = "quick" if args.quick else f"tier={args.tier}"
        print(f"=== Ares v148 Verify: {target_rom.name} ({mode_tag}, port={args.port}) ===", flush=True)
        report = verify_rom(
            rom_path=target_rom,
            ares_exe=args.ares,
            cli_exe=args.cli,
            expansion_pak=exp_pak,
            force_interpreter=args.interpreter,
            port=args.port,
            tier=args.tier,
            quick=args.quick,
            suites=args.suites,
            scenarios=args.scenarios,
            cutscenes=args.cutscenes,
            fail_ppm_dir=args.fail_ppm_dir,
            capture_dir=args.capture_dir,
            export_report=export_report,
            fixture=args.fixture,
        )
        if args.project is not None:
            report["project"] = str(args.project.resolve())
        if args.json_out is not None:
            args.json_out.parent.mkdir(parents=True, exist_ok=True)
            args.json_out.write_text(json.dumps(report, indent=2), encoding="utf-8")

        status = "PASS" if report["ok"] else "FAIL"
        print(f"=== RESULT: {status} ({report['totalElapsed_s']:.1f}s) ===", flush=True)
        return 0 if report["ok"] else 1


if __name__ == "__main__":
    sys.exit(main())
