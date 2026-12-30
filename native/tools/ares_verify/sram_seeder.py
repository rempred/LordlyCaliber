"""Programmatic big-endian OB64 SRAM (.ram) seeder backed by LordlyCaliber-cli."""

from __future__ import annotations

import json
import os
import pathlib
import struct
import subprocess
import tempfile
from typing import Optional

from gdb_client import BE_SRAM_MAGICS, normalize_sram_to_big_endian


def find_cli_executable(explicit: Optional[str] = None) -> pathlib.Path:
    """Locate LordlyCaliber-cli.exe from explicit path, env var, or local build/live outputs."""
    candidates: list[pathlib.Path] = []
    if explicit:
        candidates.append(pathlib.Path(explicit))
    env_val = os.environ.get("LORDLY_CLI_EXE")
    if env_val:
        candidates.append(pathlib.Path(env_val))
    here = pathlib.Path(__file__).resolve()
    native_root = here.parents[2]
    candidates.extend([
        native_root / "build" / "Release" / "LordlyCaliber-cli.exe",
        native_root / "live" / "LordlyCaliber-cli.exe",
        native_root / "build" / "LordlyCaliber-cli.exe",
    ])
    for p in candidates:
        if p.is_file():
            return p
    raise FileNotFoundError(
        "Could not locate LordlyCaliber-cli.exe. Pass --cli <path> or build the native editor."
    )


def find_n64_toolchain(explicit: Optional[str] = None) -> Optional[pathlib.Path]:
    """Locate the N64 MIPS compiler directory for LordlyCaliber-cli --tools."""
    candidates: list[pathlib.Path] = []
    if explicit:
        candidates.append(pathlib.Path(explicit))
    env_val = os.environ.get("LORDLY_N64_TOOLCHAIN")
    if env_val:
        candidates.append(pathlib.Path(env_val))
    here = pathlib.Path(__file__).resolve()
    native_root = here.parents[2]
    candidates.extend([
        native_root / ".local" / "n64-toolchain",
        native_root / "live" / "tools" / "n64-toolchain",
        native_root / "build" / "Release" / "tools" / "n64-toolchain",
    ])
    for p in candidates:
        if p.is_dir():
            return p
    return None


def export_project_to_rom(
    cli_exe: pathlib.Path,
    base_rom: pathlib.Path,
    project_path: pathlib.Path,
    out_rom: pathlib.Path,
    toolchain: Optional[pathlib.Path] = None,
    timeout_s: float = 240.0,
) -> dict:
    """Export an .lcproject / project.json onto base_rom via LordlyCaliber-cli."""
    tc = toolchain or find_n64_toolchain()
    args = [
        str(cli_exe),
        "--rom",
        str(base_rom.resolve()),
        "--project",
        str(project_path.resolve()),
        "--output",
        str(out_rom.resolve()),
    ]
    if tc is not None:
        args.extend(["--tools", str(tc.resolve())])
    proc = subprocess.run(
        args,
        capture_output=True,
        env=_cli_env(),
        timeout=timeout_s,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"LordlyCaliber-cli project export failed (rc={proc.returncode}):\n"
            f"STDOUT: {proc.stdout.decode('utf-8', errors='replace')[:1500]}\n"
            f"STDERR: {proc.stderr.decode('utf-8', errors='replace')[:1500]}"
        )
    if not out_rom.is_file():
        raise RuntimeError(f"LordlyCaliber-cli succeeded but did not create {out_rom}")
    stdout_text = proc.stdout.decode("utf-8", errors="replace").strip()
    return json.loads(stdout_text) if stdout_text else {}


def _cli_env() -> dict[str, str]:
    env = dict(os.environ)
    qt_bin = pathlib.Path(r"C:\Users\Joe\.codex\lordly-native-toolchain\Qt\6.12.0\msvc2022_64\bin")
    if qt_bin.is_dir():
        env["PATH"] = str(qt_bin) + os.pathsep + env.get("PATH", "")
    return env


def run_cli_commands(
    cli_exe: pathlib.Path,
    rom_path: pathlib.Path,
    commands: list[dict],
    project_path: Optional[pathlib.Path] = None,
    timeout_s: float = 60.0,
) -> dict:
    """Run an ordered JSON command array through LordlyCaliber-cli and return parsed JSON."""
    args = [str(cli_exe), "--rom", str(rom_path.resolve())]
    if project_path is not None:
        args.extend(["--project", str(project_path.resolve())])
    args.extend(["--commands", "-"])
    proc = subprocess.run(
        args,
        input=json.dumps(commands).encode("utf-8"),
        capture_output=True,
        env=_cli_env(),
        timeout=timeout_s,
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"LordlyCaliber-cli failed (rc={proc.returncode}):\n"
            f"STDOUT: {proc.stdout.decode('utf-8', errors='replace')[:1000]}\n"
            f"STDERR: {proc.stderr.decode('utf-8', errors='replace')[:1000]}"
        )
    return json.loads(proc.stdout.decode("utf-8"))


def _read_z64_span(rom_path: pathlib.Path, z64_offset: int, length: int) -> bytes:
    """Read a big-endian (.z64) byte slice from either a .z64 or byte-swapped .v64 ROM."""
    with rom_path.open("rb") as f:
        magic = f.read(4)
        is_v64 = magic == b"\x37\x80\x40\x12"
        # Align read to 2-byte boundary for .v64 pair swapping.
        start = z64_offset & ~1
        end = (z64_offset + length + 1) & ~1
        f.seek(start)
        raw = f.read(end - start)
    if is_v64:
        arr = bytearray(raw)
        for i in range(0, len(arr) - 1, 2):
            arr[i], arr[i + 1] = arr[i + 1], arr[i]
        raw = bytes(arr)
    trim = z64_offset - start
    return raw[trim : trim + length]


def _scan_rom_attacks(rom_path: pathlib.Path) -> list[dict]:
    """Read attack metadata directly from LCATK001/LCATDATA (or retail table) without caption decoding."""
    desc = _read_z64_span(rom_path, 0x27C5300, 96)
    attacks: list[dict] = []
    if len(desc) == 96 and desc[:8] == b"LCATK001":
        rom_off, _addr, blob_size = struct.unpack_from(">III", desc, 12)
        count = struct.unpack_from(">I", desc, 36)[0]
        if rom_off > 0 and blob_size >= 4160 and 0 < count <= 255:
            blob = _read_z64_span(rom_path, rom_off, blob_size)
            if len(blob) >= 4160 + count * 32 and blob[:8] == b"LCATDATA":
                version = struct.unpack_from(">I", blob, 8)[0]
                for aid in range(1, count):
                    # Attack record layout (16B): +0..3 namePtr, +4 family, +5 element, +6 calc, +7 effect.
                    eff = blob[64 + aid * 16 + 7]
                    st = 4160 + aid * 32
                    pat = blob[st + 2]
                    pb = blob[st + 13] if version >= 5 else 0
                    attacks.append({"id": aid, "effect": eff, "targetPattern": pat, "playback": pb})
                return attacks
    retail_tbl = _read_z64_span(rom_path, 0x6097C, 159 * 16)
    if len(retail_tbl) >= 159 * 16:
        for aid in range(1, 159):
            eff = retail_tbl[aid * 16 + 7]
            attacks.append({"id": aid, "effect": eff, "targetPattern": 0, "playback": 0})
    return attacks


def seed_lab_sram(
    rom_path: pathlib.Path,
    cli_exe: Optional[pathlib.Path] = None,
    goth: int = 500000,
    chaos_frame: int = 59,
) -> tuple[bytes, dict]:
    """Generate a deterministic, checksummed big-endian .ram fixture matching the target ROM.

    Populates Slot 0 with:
      - Goth = 500000, Chaos Frame = 59, Army Name = "AresTest"
      - Squad 0 (Lab Attackers):
          * Magnus (id=1, cell 5 mid-center, lv 10, HP 150/150)
          * Wounded Fighter (cell 2 front-center, lv 10, HP 55/140 -> triggers Cleric Heal!)
          * Knight (cell 1 front-left, lv 10, HP 150/150)
          * Cleric (cell 7 back-left, lv 10, HP 120/120 -> casts Heal!)
          * Wizard (cell 9 back-right, lv 10, HP 110/110 -> casts offensive magic)
      - Squad 1 (Tanky Lab Defenders):
          * 3 Phalanxes (front cells 1, 2, 3, lv 12, HP 240/240, VIT 120)
          * 1 Paladin (mid cell 5, lv 12, HP 220/220)
          * 1 Cleric (back cell 8, lv 12, HP 200/200)
      - Reserve Fighter (lv 15, STR 90, VIT 90, ALI 70 -> promotion-eligible for Class Change)
      - Equipment and Consumable inventory (including extra LC10 bag slots & custom IDs when supported)
    """
    cli = cli_exe or find_cli_executable()
    # First inspect target ROM's fresh army metadata, default promotion gear, and any custom combat content.
    inspect_resp = run_cli_commands(
        cli,
        rom_path,
        [
            {"op": "save.inspect", "newArmy": True},
            {"op": "records", "table": "classes", "ids": [2, 5, 6, 7, 8, 9, 12, 13, 42]},
        ],
    )
    info = inspect_resp["results"][0]
    promo_class_recs = inspect_resp["results"][1]
    attack_list = _scan_rom_attacks(rom_path)
    promo_equip_ids: list[int] = [1, 2]
    for rec in promo_class_recs:
        vals = rec.get("values", {})
        for slot_key in ("equipment0", "equipment1", "equipment2", "equipment3"):
            eid = int(vals.get(slot_key, 0))
            if eid > 0 and eid not in promo_equip_ids:
                promo_equip_ids.append(eid)
    class_count = int(inspect_resp.get("classes", 165))
    item_count = int(inspect_resp.get("items", 278))
    bag_capacity = int(info.get("bagCapacity", 40))
    max_consumable_id = int(info.get("maxConsumableId", 44))
    consumable_count = int(inspect_resp.get("consumables", 45))

    # Discover classes carrying simultaneous multi-target physical attacks, status-primary spells,
    # or custom attack IDs >= 159 so custom_combat_5v5 automatically exercises them on any mod!
    sim_multi_atks: set[int] = set()
    status_primary_atks: set[int] = set()
    custom_atk_ids: set[int] = set()
    for atk in attack_list:
        aid = int(atk.get("id", 0))
        if aid <= 0:
            continue
        if aid >= 159:
            custom_atk_ids.add(aid)
        pb = atk.get("playback")
        pat = atk.get("targetPattern")
        eff = atk.get("effect")
        if pb in (1, "simultaneous") and pat not in (None, 0, 1, 9, "single", "user"):
            sim_multi_atks.add(aid)
        if eff in (5, 6, 11, 16, "power_up", "power_down", "cleanse", "instant_death"):
            status_primary_atks.add(aid)

    special_combat_classes: list[int] = []
    if class_count > 165 or sim_multi_atks or status_primary_atks or custom_atk_ids:
        probe_ids = list(range(1, min(class_count, 255)))
        cls_scan = run_cli_commands(
            cli,
            rom_path,
            [{"op": "records", "table": "classes", "ids": probe_ids}],
        )["results"][0]
        picked_sim = 0
        picked_status_classes: list[int] = []
        seen_status_effs: set[int] = set()
        atk_eff_by_id = {int(a["id"]): int(a.get("effect", 0)) for a in attack_list}
        picked_custom_cls = 0
        picked_custom_atk = 0
        for rec in cls_scan:
            cid = int(rec.get("id", 0))
            vals = rec.get("values", {})
            unit_size = int(vals.get("unitSize", 1))
            if unit_size != 1 or cid <= 1:
                continue
            row_atks = [
                int(vals.get("attack0", 0)),
                int(vals.get("attack1", 0)),
                int(vals.get("attack2", 0)),
            ]
            if cid >= 166 and not picked_custom_cls and any(a > 0 for a in row_atks):
                picked_custom_cls = cid
            if not picked_sim and any(a in sim_multi_atks for a in row_atks):
                picked_sim = cid
            if len(picked_status_classes) < 2:
                for a in row_atks:
                    if a in status_primary_atks and atk_eff_by_id.get(a, 0) not in seen_status_effs:
                        seen_status_effs.add(atk_eff_by_id.get(a, 0))
                        picked_status_classes.append(cid)
                        break
            if not picked_custom_atk and any(a in custom_atk_ids for a in row_atks):
                picked_custom_atk = cid
        for cid in (picked_custom_cls, picked_sim, *picked_status_classes, picked_custom_atk):
            if cid > 0 and cid not in special_combat_classes:
                special_combat_classes.append(cid)

    with tempfile.TemporaryDirectory(prefix="lc_sram_seed_") as tmpdir:
        out_ram = pathlib.Path(tmpdir) / "seeded.ram"
        def set_char(cid: int, vals: dict) -> list[dict]:
            # QJsonObject iterates keys alphabetically ("hpCur" before "hpMax"), so split hpCur
            # into a follow-up setCharacter whenever both hpMax and hpCur are modified.
            if "hpMax" in vals and "hpCur" in vals:
                first = {k: v for k, v in vals.items() if k != "hpCur"}
                return [
                    {"action": "setCharacter", "id": cid, "values": first},
                    {"action": "setCharacter", "id": cid, "values": {"hpCur": vals["hpCur"]}},
                ]
            return [{"action": "setCharacter", "id": cid, "values": vals}]

        edits: list[dict] = [
            # Game globals.
            {
                "action": "setTableValue",
                "table": "game",
                "values": {
                    "goth": goth,
                    "chaosFrame": chaos_frame,
                    "armyName": "AresTest",
                    "locationId": 1,
                    "scenarioId": 1,
                    "sceneCounter": 1,
                },
            },
            # Upgrade Magnus (id=1, already in Squad 0 cell 5).
            *set_char(1, {
                "level": 10,
                "hpMax": 150,
                "hpCur": 150,
                "strength": 85,
                "vitality": 80,
                "agility": 75,
                "dexterity": 75,
                "alignment": 60,
            }),
            # OB64 3x3 formation grid (cells 0..8): 0,1,2 = Back row (attack2), 3,4,5 = Mid row
            # (attack1), 6,7,8 = Front row (attack0). Magnus starts at cell 5 (mid-right).
            # Squad 0 additions: id=2 Wounded Fighter (mid-left cell 3, protected behind Knight so
            # Cleric heals cleanly on Turn 1), id=3 Knight (front-left cell 6), id=4 Cleric (back-left
            # cell 0, high AGI to heal first), id=5 Wizard (back-right cell 2).
            {"action": "createCharacter", "classId": 2, "level": 10, "name": "Wounded", "seed": 101},
            {"action": "fromReserve", "member": 2, "squad": 0, "cell": 3},
            *set_char(2, {
                "hpMax": 150,
                "hpCur": 75,
                "strength": 90,
                "vitality": 90,
                "dexterity": 85,
                "agility": 85,
                "intelligence": 85,
                "mentality": 85,
                "alignment": 65,
            }),
            {"action": "createCharacter", "classId": 5, "level": 10, "name": "Vanguard", "seed": 102},
            {"action": "fromReserve", "member": 3, "squad": 0, "cell": 6},
            *set_char(3, {"hpMax": 150, "hpCur": 150, "strength": 80, "vitality": 85, "alignment": 65}),
            {"action": "createCharacter", "classId": 18, "level": 10, "name": "Healer", "seed": 103},
            {"action": "fromReserve", "member": 4, "squad": 0, "cell": 0},
            *set_char(4, {
                "hpMax": 120,
                "hpCur": 120,
                "intelligence": 80,
                "mentality": 90,
                "agility": 115,
                "alignment": 70,
            }),
            {"action": "createCharacter", "classId": 12, "level": 10, "name": "Caster", "seed": 104},
            {"action": "fromReserve", "member": 5, "squad": 0, "cell": 2},
            *set_char(5, {"hpMax": 115, "hpCur": 115, "intelligence": 80, "mentality": 75, "alignment": 45}),
            # Squad 1 (Tanky Defenders): id=6..8 Phalanxes (front row cells 7, 6, 8),
            # id=9 Paladin (mid-center cell 4), id=10 Cleric (back-center cell 1).
            {"action": "createSquad", "recruitClassId": 8, "level": 12, "name": "WallOne", "cell": 7},
            *set_char(6, {"hpMax": 240, "hpCur": 240, "vitality": 120, "strength": 65, "alignment": 60}),
            {"action": "createCharacter", "classId": 8, "level": 12, "name": "WallTwo", "seed": 201},
            {"action": "fromReserve", "member": 7, "squad": 1, "cell": 6},
            *set_char(7, {"hpMax": 240, "hpCur": 240, "vitality": 120, "strength": 65, "alignment": 60}),
            {"action": "createCharacter", "classId": 8, "level": 12, "name": "WallThr", "seed": 202},
            {"action": "fromReserve", "member": 8, "squad": 1, "cell": 8},
            *set_char(8, {"hpMax": 240, "hpCur": 240, "vitality": 120, "strength": 65, "alignment": 60}),
            {"action": "createCharacter", "classId": 19, "level": 12, "name": "Bulwark", "seed": 203},
            {"action": "fromReserve", "member": 9, "squad": 1, "cell": 4},
            *set_char(9, {"hpMax": 220, "hpCur": 220, "vitality": 115, "strength": 70, "alignment": 70}),
            {"action": "createCharacter", "classId": 18, "level": 12, "name": "GuardCl", "seed": 204},
            {"action": "fromReserve", "member": 10, "squad": 1, "cell": 1},
            *set_char(10, {"hpMax": 200, "hpCur": 200, "vitality": 100, "mentality": 80, "alignment": 70}),
            # Promotion-eligible reserve Fighter (id=11).
            {"action": "createCharacter", "classId": 2, "level": 15, "name": "Promo", "seed": 301},
            *set_char(11, {
                "hpMax": 180,
                "hpCur": 180,
                "strength": 95,
                "vitality": 95,
                "dexterity": 90,
                "agility": 90,
                "intelligence": 85,
                "mentality": 85,
                "alignment": 75,
            }),
            # Squad 2 (Combined Magic + Werewolf Day/Night Squad):
            # id=12 Knight leader (front-left cell 6), id=13 Werewolf (front-center cell 7),
            # id=14..16 3x Wizards (back row cells 0, 1, 2).
            {"action": "createSquad", "recruitClassId": 5, "level": 12, "name": "MageGrd", "cell": 6},
            *set_char(12, {"hpMax": 190, "hpCur": 190, "vitality": 95, "strength": 80, "alignment": 60}),
            {"action": "createCharacter", "classId": 42, "level": 12, "name": "Lycan", "seed": 401},
            {"action": "fromReserve", "member": 13, "squad": 2, "cell": 7},
            *set_char(13, {"hpMax": 190, "hpCur": 190, "strength": 85, "vitality": 85, "agility": 85, "alignment": 45}),
            {"action": "createCharacter", "classId": 12, "level": 12, "name": "ArcOne", "seed": 402},
            {"action": "fromReserve", "member": 14, "squad": 2, "cell": 0},
            *set_char(14, {"hpMax": 140, "hpCur": 140, "intelligence": 95, "mentality": 85, "agility": 112, "alignment": 45}),
            {"action": "createCharacter", "classId": 12, "level": 12, "name": "ArcTwo", "seed": 403},
            {"action": "fromReserve", "member": 15, "squad": 2, "cell": 1},
            *set_char(15, {"hpMax": 140, "hpCur": 140, "intelligence": 95, "mentality": 85, "agility": 110, "alignment": 45}),
            {"action": "createCharacter", "classId": 12, "level": 12, "name": "ArcThr", "seed": 404},
            {"action": "fromReserve", "member": 16, "squad": 2, "cell": 2},
            *set_char(16, {"hpMax": 140, "hpCur": 140, "intelligence": 95, "mentality": 85, "agility": 108, "alignment": 45}),
            # Stock default promotion gear for Fighter branches + custom equipment (when present) + base consumables.
            *[
                {"action": "setTableValue", "table": "equipment", "row": idx, "values": {"id": eid, "owned": 5}}
                for idx, eid in enumerate(promo_equip_ids)
            ],
            *(
                [{"action": "setTableValue", "table": "equipment", "row": len(promo_equip_ids), "values": {"id": 278, "owned": 3}}]
                if item_count > 278 and 278 not in promo_equip_ids
                else []
            ),
            {"action": "setTableValue", "table": "consumables", "row": 0, "values": {"id": 15, "count": 5}},
            {"action": "setTableValue", "table": "consumables", "row": 1, "values": {"id": 1, "count": 5}},
            {"action": "setTableValue", "table": "consumables", "row": 2, "values": {"id": 2, "count": 5}},
            {"action": "setTableValue", "table": "consumables", "row": 3, "values": {"id": 3, "count": 3}},
        ]

        # On expanded-bag / custom-consumable ROMs (LC10), stock slots >= 40 with Army-Org-usable
        # consumables (category != 3/4) plus any custom consumable ID >= 45 when present.
        if bag_capacity > 40:
            edits.append(
                {"action": "setTableValue", "table": "consumables", "row": 40, "values": {"id": 4, "count": 4}}
            )
            if consumable_count > 45 and bag_capacity > 41:
                extra_id = min(max_consumable_id, consumable_count - 1)
                edits.append(
                    {"action": "setTableValue", "table": "consumables", "row": 41, "values": {"id": extra_id, "count": 3}}
                )
            if bag_capacity > 45:
                edits.append(
                    {"action": "setTableValue", "table": "consumables", "row": 45, "values": {"id": 5, "count": 2}}
                )

        edit_resp = run_cli_commands(
            cli,
            rom_path,
            [
                {
                    "op": "save.edit",
                    "newArmy": True,
                    "outputFile": str(out_ram),
                    "edits": edits,
                }
            ],
        )
        raw = out_ram.read_bytes()

    ram_bytes = normalize_sram_to_big_endian(raw)
    magic = ram_bytes[0x14 : 0x1C]
    if magic not in BE_SRAM_MAGICS:
        raise RuntimeError(
            f"Seeded .ram has unexpected big-endian magic at +0x14: {magic!r}"
        )
    # boot_resource_probe_dispatch_result_build(0) requires record->field0C (+0x1C) != 0!
    if ram_bytes[0x1C : 0x20] == b"\x00\x00\x00\x00":
        raise RuntimeError("Seeded .ram has zero preview presence marker at +0x1C")

    res = edit_resp["results"][0]
    meta = {
        "magic": magic.decode("ascii"),
        "format": res.get("format", ""),
        "classCount": class_count,
        "itemCount": item_count,
        "consumableCount": consumable_count,
        "bagCapacity": bag_capacity,
        "maxConsumableId": max_consumable_id,
        "goth": goth,
        "chaosFrame": chaos_frame,
        "woundedCharId": 2,
        "clericCharId": 4,
        "werewolfCharId": 12,
        "specialCombatClasses": special_combat_classes,
        "hasCustomCombat": bool(special_combat_classes or custom_atk_ids or sim_multi_atks),
        "squadCount": len(res.get("squads", [])),
    }
    return ram_bytes, meta
