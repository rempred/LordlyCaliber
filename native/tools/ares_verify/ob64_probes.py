"""Ogre Battle 64 state-machine probes and automated assertions for Ares v148."""

from __future__ import annotations

import hashlib
import json
import math
import pathlib
import statistics
import struct
import time
import zlib
from dataclasses import dataclass, field
from typing import Callable, Optional

from gdb_client import (
    ADDR_BOOT_SLOT_DEPTH,
    ADDR_BOOT_SLOT_STACK,
    ADDR_BOOT_SLOT_TOP,
    ADDR_CURRENT_STATE,
    ADDR_FRAME_COUNTER,
    ADDR_FRAME_STRUCTS,
    ADDR_OS_MEM_SIZE,
    ADDR_STATE_SLOT_STATUS,
    ADDR_VANILLA_ARENA0_END,
    AresInstance,
    BTN_A,
    BTN_B,
    BTN_DOWN,
    BTN_LEFT,
    BTN_R,
    BTN_RIGHT,
    BTN_START,
    BTN_UP,
    GdbClient,
    HangError,
    framebuffer_stats,
    write_ppm_rgba5551,
)

# Verified US Rev 0 OB64 runtime RAM addresses.
ADDR_QUEST_PHASE = 0x801BA6EC  # State 10 Quest logo phase & State 18 Load menu phase
ADDR_QUEST_ZBUF = 0x801B8094  # Aux/Z-buffer in State 10
ADDR_QUEST_CAM_PTR = 0x801B848C  # +0x1108 = eye2 float (~500.0 during 3D cube)
ADDR_WORLD_MODE = 0x801977C8  # 1 = World Map, 2 = Army Org
ADDR_WORLD_CTX = 0x80197AF8  # World Map scene context ptr
ADDR_ARMY_ORG_WS = 0x80196AF8  # g_army_org_workspace
ADDR_PLAYER_GOTH = 0x80196A6C  # g_player_goth (u32)
ADDR_CHAOS_FRAME = 0x801936A9  # Chaos Frame (u8)
ADDR_PLAYER_ROSTER = 0x80193BC0  # g_player_character_records (100 * 56 B = 5600 B)
SIZE_PLAYER_ROSTER = 5600
ADDR_SOLDIER_POOL = 0x80190F80  # g_player_soldier_pool (364 B)
SIZE_SOLDIER_POOL = 364
ADDR_EQUIPMENT_INVENTORY = 0x80196B00  # g_equipment_inventory (278 * 4 B = 1112 B)
SIZE_EQUIPMENT_INVENTORY = 278 * 4
ADDR_ITEM_INVENTORY = 0x80193AC0  # g_item_inventory (40 * 4 B in retail)
ADDR_SQUAD_RECORDS = 0x801971F0  # g_squad_records (stride 25 B)
SQUAD_RECORD_STRIDE = 25

# World Map Loader79730State offsets (relative to D_80197AF8 ptr; shift-proof).
WM_OFF_PHASE = 0x1C4
WM_OFF_RADIUS_SCALE = 0x1C6
WM_OFF_COUNT = 0x1CC
WM_OFF_SELECTION = 0x1CE
WM_OFF_CHOICES = 0x1D0
WM_OFF_SAVE_ROW_INDEX = 0x308

# Cutscene pose directory pointer (cutscene_pose_resource_cache.c BSS).
ADDR_CUTSCENE_POSE_DIR = 0x802395B0

# Army Org workspace struct offsets (relative to g_army_org_workspace ptr; shift-proof).
ORG_OFF_MODE = 0x120
ORG_OFF_PHASE = 0x122
ORG_OFF_STEP = 0x124
ORG_OFF_MEMBER = 0x18A
ORG_OFF_SEL_CLASS = 0x5E8
ORG_OFF_CLASS_POS = 0x5EA
ORG_OFF_CUR_CLASS = 0x5EC
ORG_OFF_CLASS_ERR = 0x5ED
ORG_OFF_INDICATOR_FLAG = 0x10A8
ORG_OFF_PAGES = 0x1AB8
ORG_PAGE_STRIDE = 92
ORG_OFF_PAGE_INDEX = 0x1BD0
ORG_OFF_ACTION = 0x1BD4
ORG_OFF_ITEM_POS = 0x1BDA
ORG_OFF_ROW_INDICES = 0x1BEE
ORG_OFF_CLASS_COUNT = 0x1BFC
ORG_OFF_ROW_COUNT = 0x1DED
ORG_OFF_ACTIVE_TAB = 0x9D
ORG_OFF_CATEGORY_COUNT = 0x1DFF
ORG_OFF_CATEGORIES = 0x1E00
ORG_OFF_SORT_PTR = 0x1E24
ADDR_SORT_MENU_LISTS = 0x801939E9  # D_801939E9[8] (8 * 13 B MenuList)

# Extended mission table ROM descriptor constants (MissionTables).
MISSION_TABLE_DESCRIPTOR_OFF = 0x27C5600
MISSION_TABLE_FIRST_KEY = 69
MISSION_TABLE_KEY_COUNT = 133
MISSION_TABLE_ROW_SIZE = 37

# Stage map symbols.
ADDR_ACTIVE_SCENARIO_KEY = 0x800E8350  # D_800E8350 (u8 committed scenario key)
ADDR_REQ_SCENARIO_A = 0x8018F481  # D_8018F481
ADDR_REQ_SCENARIO_B = 0x801936A7  # D_801936A7
ADDR_STAGE_RESUME_FLAG = 0x80186FF0  # D_80186FF0 (0 = fresh init)
ADDR_MENU_MODE_FLAG = 0x801936E0  # D_801936E0
ADDR_MAP_UNIT_POOL = 0x801910F0  # suspend_records_801910F0 (50 * 0xC0)
ADDR_STAGE_CLOCK_HOUR = 0x80196A2C  # stageHour (u16, 0..23)
ADDR_STAGE_CLOCK_MINUTE = 0x80196A2E  # g_stage_clock_minute (u8, 0..59)
ADDR_STAGE_CLOCK_SUBTICK = 0x80196A2F  # D_80196A2F (u8 sub-minute counter)

# Battle & cutscene launch symbols.
ADDR_BATTLE_CLASH_DESC = 0x801976D8  # g_battle_clash_descriptor (28 B)
ADDR_BATTLE_TEMPLATE_ID = 0x80197B60  # D_80197B60 (u16; bit 15 = 1v1 duel!)
ADDR_BATTLE_ANIM_OPT = 0x800E9C12  # D_800E9C12 (1 = Animations ON, 0 = OFF)
ADDR_SCENE_REQUEST = 0x8018F1A0  # D_8018F1A0 (0x8000 = battle; 1..1497 = cutscene)
ADDR_SCENE_PARAM = 0x8018F1A4  # D_8018F1A4
ADDR_BATTLE_CTX_PTR = 0x801CE8BC  # g_battle_scene_context
ADDR_BATTLE_STREAM_PTR = 0x801CE8C0  # g_battle_command_stream
ADDR_BATTLE_ENV_DIM = 0x801CEAA8  # D_801CEAA8..B (spell dim bytes)
ADDR_CUTSCENE_SCRIPT_CURSOR = 0x8022A950  # ovl_14 script cursor (u32)
ADDR_CUTSCENE_ACTIVE_SEL = 0x8022A994  # D_8022A994 (u16 active selector)

# State 8 Chronicle symbols.
ADDR_CHRONICLE_FB0 = 0x8018FC00  # D_8018FC00
ADDR_CHRONICLE_FB1 = 0x8018FC04  # D_8018FC04
ADDR_FB_ALLOC_PENDING = 0x800AEE72  # D_800AEE72 (u8, must drop to 0)
ADDR_CMD_RESOURCE_ROOT = 0x800A8740  # g_command_resource_root (fixed early-boot BST root in Arena 0)

# BattleRosterRecord layout (verified sizeof == 0xF8).
ROSTER_OFFSET_IN_CTX = 0x01C4
ROSTER_STRIDE = 0xF8
ROSTER_COUNT = 10
OFF_PRIMARY_CHILD0 = 0x00
OFF_HP = 0x20
OFF_MAX_HP = 0x22
OFF_BATTLE_FLAGS = 0x40
OFF_PRIMARY_CLASS = 0x48
OFF_ACTIONS_USED = 0x6C
OFF_ACTION_LIMIT = 0x70
OFF_MEMBER_INDEX = 0xF6

# CharacterRecord56 layout (sizeof == 0x38).
CHAR56_STRIDE = 0x38
CHAR56_OFF_PRIMARY_CLASS = 0x11
CHAR56_OFF_SECONDARY_CLASS = 0x12
CHAR56_OFF_MAX_HP = 0x16
CHAR56_OFF_HP = 0x18
CHAR56_OFF_FATIGUE = 0x32
ADDR_MISSION_SEQ_COUNTER = 0x801936AB  # D_801936AB (incremented by sel=1078)

# Status flag bits in BattleRosterRecord.battle_flags.
FLAG_PETRIFY = 0x02
FLAG_SLEEP = 0x04
FLAG_PARALYZE = 0x08
FLAG_POISON = 0x10
BAD_HEAL_STATUS_MASK = FLAG_PETRIFY | FLAG_SLEEP | FLAG_PARALYZE | FLAG_POISON

# BattleSceneContext offsets.
CTX_OFF_CHARGES = 0x01B0
CTX_OFF_RESULT_PHASE = 0x6044
CTX_OFF_SIDE0_SCORE = 0x6060
CTX_OFF_SIDE1_SCORE = 0x6064
CTX_OFF_MENU_STACK = 0x606E
CTX_OFF_MENU_DEPTH = 0x6072
CTX_OFF_MENU_CURSOR = 0x6073
CTX_OFF_FORCED_RESULT = 0x6087


@dataclass
class RomMetadata:
    rom_path: pathlib.Path
    has_lc05clas: bool = False
    arena_directory: int = ADDR_VANILLA_ARENA0_END - 4
    arena_capacity: int = 4
    class_base: int = 0
    fixture: str = ""
    stage_symbols: dict[str, int] = field(default_factory=dict)
    zero_smc_high_attack: bool = False
    is_8mb_target: bool = False
    overflow_ram_base: int = 0
    overflow_is_4mb: bool = False
    bugfix_count: int = 0
    capacity_base: int = 0
    battle_ctx_ptr_addr: int = ADDR_BATTLE_CTX_PTR
    battle_stream_ptr_addr: int = ADDR_BATTLE_STREAM_PTR
    battle_env_dim_addr: int = ADDR_BATTLE_ENV_DIM
    cutscene_pose_dir_addr: int = ADDR_CUTSCENE_POSE_DIR
    cutscene_script_cursor_addr: int = ADDR_CUTSCENE_SCRIPT_CURSOR
    equipment_inventory_addr: int = ADDR_EQUIPMENT_INVENTORY
    equipment_inventory_capacity: int = 278
    max_movement_type_id: int = 7
    map_unit_ptrs_addr: int = 0x801F0CB0
    selected_unit_slot_addr: int = 0x801F3658
    custom_scenario_keys: list[int] = field(default_factory=list)
    manifest_json: dict = field(default_factory=dict)

    @property
    def arena0_end_addr(self) -> int:
        return self.arena_directory + 4

    @property
    def map_unit_pool_addr(self) -> int:
        return self.capacity_base + 0x6F00 if self.capacity_base else ADDR_MAP_UNIT_POOL

    @property
    def stream_offsets(self) -> dict[str, int]:
        if self.zero_smc_high_attack:
            return {
                "cursor": 0x010,
                "length": 0x014,
                "wait": 0x018,
                "wait_limit": 0x019,
                "mode": 0x020,
                "field_822": 0x022,
                "remaining": 0x024,
                "minimum_time": 0x028,
                "commands": 0x064,
            }
        return {
            "cursor": 0x810,
            "length": 0x814,
            "wait": 0x818,
            "wait_limit": 0x819,
            "mode": 0x820,
            "field_822": 0x822,
            "remaining": 0x824,
            "minimum_time": 0x828,
            "commands": 0x010,
        }


def inspect_rom_metadata(rom_path: pathlib.Path) -> RomMetadata:
    """Inspect ROM descriptors (LC05CLAS, LCBF0001) and optional .layout.json sidecar."""
    raw = rom_path.read_bytes()
    if raw[:4] == b"\x37\x80\x40\x12":
        z64 = bytearray(len(raw))
        z64[0::2] = raw[1::2]
        z64[1::2] = raw[0::2]
        raw = bytes(z64)
    elif raw[:4] == b"\x40\x12\x37\x80":
        z64 = bytearray(len(raw))
        for i in range(0, len(raw), 4):
            z64[i : i + 4] = raw[i : i + 4][::-1]
        raw = bytes(z64)

    meta = RomMetadata(rom_path=rom_path)
    if len(raw) >= 0x5DC88 and raw[0x5DC80:0x5DC88] == b"LC05CLAS":
        meta.has_lc05clas = True
        if len(raw) >= 0x5DD00:
            header = raw[0x5DC80:0x5DD00]
            if zlib.crc32(header[:124]) != struct.unpack_from(">I", header, 124)[0]:
                raise ValueError("Invalid LC05CLAS checksum")
            meta.class_base = struct.unpack_from(">I", header, 24)[0]
            meta.arena_directory, meta.arena_capacity = struct.unpack_from(">II", header, 72)
            if not (0x80000000 <= meta.arena_directory <= 0x80400000 - 12 * meta.arena_capacity
                    and meta.arena_directory % 4 == 0 and 1 <= meta.arena_capacity <= 10):
                raise ValueError("Invalid LC05CLAS arena directory")
            data_rom, data_len = struct.unpack_from(">II", raw, 0x5DC80 + 12)
            if data_rom >= 0x2800000 and data_len >= 64 and data_rom + data_len <= len(raw):
                tail = raw[data_rom + data_len - 128 : data_rom + data_len]
                eq_pos = tail.find(b"LCEQINV1")
                if eq_pos >= 0 and eq_pos + 16 <= len(tail):
                    eq_addr, eq_cap = struct.unpack_from(">II", tail, eq_pos + 8)
                    if 0x80200000 <= eq_addr < 0x80800000 and 279 <= eq_cap <= 510:
                        meta.equipment_inventory_addr = eq_addr
                        meta.equipment_inventory_capacity = eq_cap

    if len(raw) >= 0x27C5C60 and raw[0x27C5C00:0x27C5C08] == b"LCBF0001":
        hdr = raw[0x27C5C00:0x27C5C60]
        payload_off, payload_size, flags = struct.unpack_from(">III", hdr, 12)
        if payload_off + payload_size <= len(raw) and payload_size > 0:
            blob = raw[payload_off : payload_off + payload_size]
            try:
                json_bytes = zlib.decompress(blob[4:]) if (flags & 1) else blob
                mjson = json.loads(json_bytes.decode("utf-8"))
                meta.manifest_json = mjson
                meta.zero_smc_high_attack = bool(mjson.get("highAttack", False))
                meta.is_8mb_target = mjson.get("hardwareTarget") == "8mb"
                meta.overflow_ram_base = int(mjson.get("overflowRamBase", 0))
                meta.overflow_is_4mb = 0x80243DB0 < meta.overflow_ram_base < 0x80400000
                meta.bugfix_count = len(mjson.get("bugfixes", []))
                mv_types = (mjson.get("movementTypes") or {}).get("types") or {}
                if isinstance(mv_types, dict) and mv_types:
                    mv_ids = [int(k) for k in mv_types.keys() if str(k).isdigit()]
                    if mv_ids:
                        meta.max_movement_type_id = max(mv_ids)
            except Exception as exc:
                raise ValueError(f"Failed to parse LCBF0001 manifest in {rom_path}: {exc}") from exc

    # Detect authored custom scenarios (keys 69..132) from LCMSTBL1 descriptor.
    if len(raw) >= MISSION_TABLE_DESCRIPTOR_OFF + 64 and raw[MISSION_TABLE_DESCRIPTOR_OFF : MISSION_TABLE_DESCRIPTOR_OFF + 8] == b"LCMSTBL1":
        mhdr = raw[MISSION_TABLE_DESCRIPTOR_OFF : MISSION_TABLE_DESCRIPTOR_OFF + 64]
        mver, moff, _mrun, mcrc = struct.unpack_from(">IIII", mhdr, 8)
        mhdr_crc = struct.unpack_from(">I", mhdr, 60)[0]
        rows = MISSION_TABLE_KEY_COUNT - MISSION_TABLE_FIRST_KEY
        alloc_size = rows * MISSION_TABLE_ROW_SIZE
        if (
            mver in (1, 2)
            and (zlib.crc32(mhdr[:60]) & 0xFFFFFFFF) == mhdr_crc
            and moff >= 0x2800000
            and moff + alloc_size <= len(raw)
            and (zlib.crc32(raw[moff : moff + alloc_size]) & 0xFFFFFFFF) == mcrc
        ):
            for key in range(MISSION_TABLE_FIRST_KEY, MISSION_TABLE_KEY_COUNT):
                row_off = moff + (key - MISSION_TABLE_FIRST_KEY) * MISSION_TABLE_ROW_SIZE
                if raw[row_off + 3] != 0:
                    meta.custom_scenario_keys.append(key)

    # Detect LC07CAPA expanded-army base address so Stage Map & Suspend probes inspect the live MapUnit pool.
    search = 0x2800000
    while search < len(raw):
        idx = raw.find(b"LC07CAPA", search)
        if idx < 0:
            break
        search = idx + 8
        if (idx & 15) != 0 or idx + 64 > len(raw):
            continue
        chdr = raw[idx : idx + 64]
        cver, coff, _csize, _corig, cbase = struct.unpack_from(">IIIII", chdr, 8)
        chdr_crc = struct.unpack_from(">I", chdr, 60)[0]
        if cver in (1, 2) and coff == idx and (zlib.crc32(chdr[:60]) & 0xFFFFFFFF) == chdr_crc:
            meta.capacity_base = cbase
            meta.map_unit_ptrs_addr = cbase + 0x6C00
            break

    sidecar = pathlib.Path(str(rom_path) + ".layout.json")
    if sidecar.is_file():
        try:
            ljson = json.loads(sidecar.read_text(encoding="utf-8"))
            ov = ljson.get("overflow", {})
            if ov.get("romStart", 0):
                meta.overflow_ram_base = int(ov.get("ramBase", 0))
                meta.overflow_is_4mb = bool(ov.get("arenaInitHookRom", 0))
                if not meta.overflow_is_4mb and meta.overflow_ram_base >= 0x80400000:
                    meta.is_8mb_target = True
            for sym in ljson.get("symbols", []):
                if not isinstance(sym, list) or len(sym) < 8:
                    continue
                nm = sym[2]
                vram = int(sym[7])
                if sym[0] == "ovl_07":
                    meta.stage_symbols[nm] = vram
                if nm == "g_battle_scene_context":
                    meta.battle_ctx_ptr_addr = vram
                elif nm == "g_battle_command_stream":
                    meta.battle_stream_ptr_addr = vram
                elif nm == "D_801CEAA8":
                    meta.battle_env_dim_addr = vram
                elif nm == "g_cutscene_pose_dir":
                    meta.cutscene_pose_dir_addr = vram
                elif nm == "zero_fill_00286920":
                    meta.cutscene_script_cursor_addr = vram
                elif nm == "g_map_unit_ptrs":
                    meta.map_unit_ptrs_addr = vram
                elif nm == "D_801F3658":
                    meta.selected_unit_slot_addr = vram
        except Exception as exc:
            raise ValueError(f"Failed to parse layout sidecar {sidecar}: {exc}") from exc
    return meta


def inspect_arenas(gdb: GdbClient, meta: RomMetadata) -> dict:
    count, mode = struct.unpack(">HH", gdb.read_mem(0x800AEDE0, 4))
    assert 1 <= count <= meta.arena_capacity, f"Invalid active arena count {count}"
    records = gdb.read_mem(meta.arena_directory, count * 12)
    arenas = []
    for base, end, _ in struct.iter_unpack(">III", records):
        assert 0x80000000 <= base < end <= 0x80800000 and not (base | end) & 15
        node = base
        total = largest = 0
        while node < end:
            header = gdb.read_mem(node, 32)
            nxt, used, available = struct.unpack_from(">4xI12xII", header)
            assert node + 32 + used + available == nxt <= end and not nxt & 15, (
                f"Invalid arena node {node:#x} -> {nxt:#x}, used={used}, free={available}"
            )
            total += available
            largest = max(largest, available)
            node = nxt
        arenas.append({"base": hex(base), "end": hex(end), "totalRawFreeBytes": total,
                       "largestRawBlock": largest, "largestPayload": max(0, largest - 32) & ~15})
    return {"arenaMode": mode, "activeCount": count, "arenas": arenas}


def hotload_state(
    gdb: GdbClient,
    proc,
    target_state: int,
    pre_setup: Optional[Callable[[GdbClient], None]] = None,
) -> None:
    """Cleanly transition OB64 to target_state while halted at 0x800729C4.

    States 5 (World Map) and 6 (Army Org) have no-op BootSceneRecord.leave hooks and
    free their Arena 0 resources inside their update loops (phase 0x6E / mode 999)
    immediately before returning 1 (0xFFFE pop). When leaving State 5 or 6, stage
    D_800AEFE0[0].state = target_state as parent and trigger native cleanup so zero
    Arena 0 bytes leak across sequential hotloads.
    """
    gdb.halt_at_frame_sync(proc=proc)
    cur_state = gdb.read_u16(ADDR_CURRENT_STATE)
    if pre_setup is not None:
        pre_setup(gdb)

    if cur_state == 5:
        world_ctx = gdb.read_u32(ADDR_WORLD_CTX)
        if 0x80000000 <= world_ctx < 0x80800000:
            # Stage parent slot 0 = target_state, active slot 1 = State 5 -> parent 0.
            slots = struct.pack(">IHH IHH", 0, target_state & 0x7FFF, 0, ADDR_BOOT_SLOT_STACK, 5, 0)
            gdb.write_mem(ADDR_BOOT_SLOT_STACK, slots)
            gdb.write_u32(ADDR_BOOT_SLOT_TOP, ADDR_BOOT_SLOT_STACK + 8)
            gdb.write_u8(ADDR_BOOT_SLOT_DEPTH, 2)
            # Trigger native func_00079d18() cleanup + return 1 (0xFFFE pop to slot 0).
            gdb.write_u16(world_ctx + 0x46C, 1)
            gdb.write_u16(world_ctx + 0x1C4, 0x6E)
            return

    if cur_state == 6:
        org_ws = gdb.read_u32(ADDR_ARMY_ORG_WS)
        if 0x80000000 <= org_ws < 0x80800000:
            slots = struct.pack(">IHH IHH", 0, target_state & 0x7FFF, 0, ADDR_BOOT_SLOT_STACK, 6, 0)
            gdb.write_mem(ADDR_BOOT_SLOT_STACK, slots)
            gdb.write_u32(ADDR_BOOT_SLOT_TOP, ADDR_BOOT_SLOT_STACK + 8)
            gdb.write_u8(ADDR_BOOT_SLOT_DEPTH, 2)
            # Trigger native func_000ae908() cleanup + return 1 (0xFFFE pop to slot 0).
            gdb.write_u16(org_ws + 0x120, 999)
            return

    if cur_state == 3:
        # Trigger Stage Map's native recursive teardown on D_800E7A30 (fixed early-boot RAM):
        # D_800E810E = 0 makes func_000ec6d4's select_command() return 0xFFFE (pop to slot 0),
        # while D_800E7A32 |= 2 runs boot_state_slot_record_release_recursive(&D_800E7A30) +
        # boot_command_stream_resource_node_dispatch(-17), freeing ~196 KiB of Stage Map Arena 0
        # allocations cleanly (no heap leak across multi-stage Stock 4 MiB runs!).
        for slot in range(6):
            rec_addr = 0x800E82C8 + slot * 0xA8
            if gdb.read_u16(rec_addr) & 0x8000:
                gdb.write_u8(rec_addr + 2, gdb.read_u8(rec_addr + 2) | 0x02)
                gdb.write_u8(rec_addr + 3, gdb.read_u8(rec_addr + 3) | 0x04)
        for ptr_addr in (0x8018FC68, 0x80197B18, 0x80197B1C):
            ptr_val = gdb.read_u32(ptr_addr)
            if 0x80000000 <= ptr_val < 0x80243DB0:
                gdb.write_u32(ptr_addr, 0)
        # Detach any Stage Map Panel callbacks (e.g. stage_map_draw_dialog_text in ovl_07)
        # from g_panel_list (0x8018FDC0) so State 5 never invokes unloaded ovl_07/ovl_09 code.
        plist = gdb.read_u32(0x8018FDC0)
        if 0x80000000 <= plist < 0x80800000:
            gdb.write_u16(plist, 0)
            gdb.write_u32(plist + 4, 0)
        slots = struct.pack(">IHH IHH", 0, target_state & 0x7FFF, 0, ADDR_BOOT_SLOT_STACK, 3, 0)
        gdb.write_mem(ADDR_BOOT_SLOT_STACK, slots)
        gdb.write_u32(ADDR_BOOT_SLOT_TOP, ADDR_BOOT_SLOT_STACK + 8)
        gdb.write_u8(ADDR_BOOT_SLOT_DEPTH, 2)
        gdb.write_u16(0x800E810E, 0)
        gdb.write_u8(0x800E7A32, gdb.read_u8(0x800E7A32) | 0x02)
        return

    # States with real leave() callbacks (2, 4, 8, 13, 18, 20, etc.): stage slot 0 = target_state
    # as parent of slot 1 so BOTH 0x8000|target replacement AND any leave() that overwrites
    # g_state_slot_status with 0xFFFE land cleanly on target_state.
    if cur_state in (2, 13):
        any_active = False
        for slot in range(6):
            rec_addr = 0x800E82C8 + slot * 0xA8
            if gdb.read_u16(rec_addr) & 0x8000:
                any_active = True
                gdb.write_u8(rec_addr + 2, gdb.read_u8(rec_addr + 2) | 0x02)
                gdb.write_u8(rec_addr + 3, gdb.read_u8(rec_addr + 3) | 0x04)
        if any_active:
            gdb.advance_frames(3, proc=proc)
        for slot in range(6):
            rec_addr = 0x800E82C8 + slot * 0xA8
            if gdb.read_u16(rec_addr) & 0x8000:
                gdb.write_u16(rec_addr, 0)
    slots = struct.pack(">IHH IHH", 0, target_state & 0x7FFF, 0, ADDR_BOOT_SLOT_STACK, cur_state & 0x7FFF, 0)
    gdb.write_mem(ADDR_BOOT_SLOT_STACK, slots)
    gdb.write_u32(ADDR_BOOT_SLOT_TOP, ADDR_BOOT_SLOT_STACK + 8)
    gdb.write_u8(ADDR_BOOT_SLOT_DEPTH, 2)
    gdb.write_u16(ADDR_STATE_SLOT_STATUS, 0x8000 | (target_state & 0x7FFF))


def _scan_sprite_prim_colors(dl_cmds: list[tuple[int, int]]) -> list[tuple[int, int, int, int]]:
    """Extract opaque (R, G, B, A) G_SETPRIMCOLOR commands emitted by battle actor sprite renderers.

    In func_001F3C00 / func_001F5228 every billboarded character body part emits:
      G_SETPRIMCOLOR (0xFA000000) -> [optional G_DL stateA/B (0xDE000000)] -> G_MTX scale (0xDA380000).
    """
    prims: list[tuple[int, int, int, int]] = []
    n = len(dl_cmds)
    for idx, (w0, w1) in enumerate(dl_cmds):
        if w0 != 0xFA000000:
            continue
        is_actor_sprite = False
        if idx + 1 < n and dl_cmds[idx + 1][0] == 0xDA380000:
            is_actor_sprite = True
        elif (
            idx + 2 < n
            and dl_cmds[idx + 1][0] == 0xDE000000
            and dl_cmds[idx + 2][0] == 0xDA380000
        ):
            is_actor_sprite = True
        if not is_actor_sprite:
            continue
        r = (w1 >> 24) & 0xFF
        g = (w1 >> 16) & 0xFF
        b = (w1 >> 8) & 0xFF
        a = w1 & 0xFF
        if a >= 0xF0:
            prims.append((r, g, b, a))
    return prims


def suite_boot_and_load(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    sram_meta: dict,
    quick: bool = False,
) -> dict:
    """Suite 1: Cold boot (natural Quest 3D->Title, or --quick fast boot) -> State 18 Load -> State 5 World Map."""
    t0 = time.monotonic()
    saw_st9 = False
    saw_st10_still = False
    saw_st10_3d = False
    saw_aux_z = False
    saw_eye_500 = False

    if quick:
        def observe_quick_boot(g: GdbClient) -> bool:
            nonlocal saw_st9
            st = g.read_u16(ADDR_CURRENT_STATE)
            if st == 9:
                saw_st9 = True
            return st in (9, 10, 4) and g.read_u32(ADDR_FRAME_COUNTER) >= 20

        gdb.wait_until(
            observe_quick_boot,
            timeout_s=30.0,
            poll_s=0.15,
            desc="Quick early boot (State 9/10/4)",
            proc=ares.proc,
        )
    else:
        def observe_intro(g: GdbClient) -> bool:
            nonlocal saw_st9, saw_st10_still, saw_st10_3d, saw_aux_z, saw_eye_500
            st = g.read_u16(ADDR_CURRENT_STATE)
            if st == 9:
                saw_st9 = True
            elif st == 10:
                qph = g.read_u32(ADDR_QUEST_PHASE)
                if 1 <= qph <= 9:
                    saw_st10_still = True
                if 11 <= qph <= 14:
                    saw_st10_3d = True
                    zbuf = g.read_u32(ADDR_QUEST_ZBUF)
                    if zbuf >= 0x801BA710:
                        saw_aux_z = True
                    cam = g.read_u32(ADDR_QUEST_CAM_PTR)
                    if 0x80000000 <= cam < 0x80800000:
                        eye2 = g.read_f32(cam + 0x1108)
                        if abs(eye2 - 500.0) < 0.05:
                            saw_eye_500 = True
            return st == 4 and saw_st10_3d

        gdb.wait_until(observe_intro, timeout_s=140.0, poll_s=0.35, desc="Title Screen (State 4)", proc=ares.proc)

    os_mem = gdb.read_u32(ADDR_OS_MEM_SIZE)
    expected_mem = 0x00800000 if ares.expansion_pak else 0x00400000
    assert os_mem == expected_mem, f"osMemSize={os_mem:#010x}, expected {expected_mem:#010x}"

    arena0_end = gdb.read_u32(meta.arena0_end_addr)
    if meta.fixture == "gwc":
        assert not meta.is_8mb_target and meta.has_lc05clas, "GWC matrix requires a Stock 4 MiB build"
    if not meta.is_8mb_target:
        ceiling = meta.overflow_ram_base if meta.overflow_is_4mb else meta.class_base
        if ceiling <= 0x80243DB0:
            ceiling = 0x80400000
        assert arena0_end == ceiling, f"Stock Arena 0 ends at {arena0_end:#010x}, expected {ceiling:#010x}"

    # Transition from Title (State 4) to Load Menu (State 18) and load Slot 0 via virtual A press.
    hotload_state(gdb, ares.proc, 18)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 18 and g.read_u32(ADDR_QUEST_PHASE) == 4,
        timeout_s=15.0,
        poll_s=0.2,
        desc="Load Menu ready (State 18, phase 4)",
        proc=ares.proc,
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=10, proc=ares.proc)
    # Confirm Slot 0 load prompt if needed.
    try:
        gdb.wait_until(
            lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
            timeout_s=5.0,
            poll_s=0.2,
            desc="World Map after first A",
            proc=ares.proc,
        )
    except HangError:
        dbg_phase = gdb.read_u32(ADDR_QUEST_PHASE)
        dbg_cnt = gdb.read_u32(0x800C6D60)
        dbg_e8100 = gdb.read_u16(0x800E8100)
        dbg_e79b0 = gdb.read_u16(0x800E79B0)
        dbg_pad = gdb.read_mem(0x800AEE78, 6).hex()
        print(
            f"    [diag] State 18 after 1st A: state={gdb.read_u16(ADDR_CURRENT_STATE)} "
            f"phase={dbg_phase} cont_cnt={dbg_cnt} E8100={dbg_e8100:#06x} E79B0={dbg_e79b0:#06x} pad={dbg_pad}",
            flush=True,
        )
        gdb.press_buttons(BTN_A, hold_frames=4, release_frames=10, proc=ares.proc)
        gdb.wait_until(
            lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
            timeout_s=12.0,
            poll_s=0.2,
            desc="World Map (State 5) after SRAM load",
            proc=ares.proc,
        )

    # Wait a few frames for World Map init and verify SRAM RAM parity.
    gdb.advance_frames(15, proc=ares.proc)
    loaded_goth = gdb.read_u32(ADDR_PLAYER_GOTH)
    loaded_cf = gdb.read_u8(ADDR_CHAOS_FRAME)
    assert loaded_goth == sram_meta["goth"], (
        f"Loaded Goth={loaded_goth} != seeded {sram_meta['goth']}"
    )
    assert loaded_cf == sram_meta["chaosFrame"], (
        f"Loaded ChaosFrame={loaded_cf} != seeded {sram_meta['chaosFrame']}"
    )

    return {
        "ok": True,
        "quick": quick,
        "elapsed_s": round(time.monotonic() - t0, 2),
        "osMemSize": hex(os_mem),
        "arena0End": hex(arena0_end),
        "allocator": inspect_arenas(gdb, meta),
        "st9": saw_st9,
        "st10_still": saw_st10_still,
        "st10_3d": saw_st10_3d,
        "auxZ": saw_aux_z,
        "eye500": saw_eye_500,
        "loadedGoth": loaded_goth,
        "loadedCF": loaded_cf,
    }


def _read_org_page(gdb: GdbClient, org_ws: int, page_idx: int) -> tuple[list[tuple[int, int]], int, int]:
    """Read ArmyMenu ListPage at org_ws + 0x1AB8 + page_idx * 92."""
    raw = gdb.read_mem(org_ws + ORG_OFF_PAGES + page_idx * ORG_PAGE_STRIDE, ORG_PAGE_STRIDE)
    selected, count = struct.unpack_from(">ii", raw, 80)
    entries: list[tuple[int, int]] = []
    for i in range(min(max(count, 0), 8)):
        action, submenu = struct.unpack_from(">hh", raw, i * 10 + 4)
        entries.append((action, submenu))
    return entries, selected, count


def _navigate_org_page_to(
    gdb: GdbClient,
    proc,
    org_ws: int,
    page_idx: int,
    predicate: Callable[[int, int], bool],
    desc: str,
) -> int:
    """Press BTN_RIGHT in Army Org action menu until the target (action, submenu) is selected."""
    entries, selected, count = _read_org_page(gdb, org_ws, page_idx)
    target_idx = -1
    for i, (act, sub) in enumerate(entries):
        if predicate(act, sub):
            target_idx = i
            break
    assert target_idx >= 0, f"Army Org page {page_idx} missing {desc}; entries={entries}"
    for _ in range(max(count, 1) * 2 + 4):
        _, cur_sel, _ = _read_org_page(gdb, org_ws, page_idx)
        if cur_sel == target_idx:
            return target_idx
        gdb.press_buttons(BTN_RIGHT, hold_frames=4, release_frames=6, proc=proc)
    raise AssertionError(f"Army Org page {page_idx} failed to reach {desc} (target={target_idx})")


def _wait_org_mode(
    gdb: GdbClient,
    proc,
    org_ws: int,
    pred: Callable[[int, int, int], bool],
    desc: str,
    timeout_s: float = 12.0,
) -> tuple[int, int, int]:
    """Wait until Army Org (mode, phase, step) satisfies pred."""
    def check(g: GdbClient) -> bool:
        m = g.read_s16(org_ws + ORG_OFF_MODE)
        p = g.read_s16(org_ws + ORG_OFF_PHASE)
        s = g.read_s16(org_ws + ORG_OFF_STEP)
        return pred(m, p, s)

    gdb.wait_until(check, timeout_s=timeout_s, poll_s=0.15, desc=desc, proc=proc)
    return (
        gdb.read_s16(org_ws + ORG_OFF_MODE),
        gdb.read_s16(org_ws + ORG_OFF_PHASE),
        gdb.read_s16(org_ws + ORG_OFF_STEP),
    )


def _return_to_org_root_menu(ares: AresInstance, gdb: GdbClient, org_ws: int, desc: str) -> None:
    """Reliably navigate back to Army Org root action menu (mode 4, phase 3, page_index 0)."""
    t0 = time.monotonic()
    while time.monotonic() - t0 < 25.0:
        m = gdb.read_s16(org_ws + ORG_OFF_MODE)
        p = gdb.read_s16(org_ws + ORG_OFF_PHASE)
        pidx = gdb.read_s32(org_ws + ORG_OFF_PAGE_INDEX)
        if m == 4 and p == 3 and pidx == 0:
            return
        if m == 10:
            # Window transition animation in progress; wait without injecting B.
            gdb.advance_frames(8, proc=ares.proc)
        elif m == 11:
            gdb.advance_frames(12, proc=ares.proc)
            gdb.press_buttons(BTN_B, hold_frames=3, release_frames=18, proc=ares.proc)
        elif (m == 2 and p == 4) or m == 3:
            # Backed all the way out to squad overview; press R to reopen root action menu.
            gdb.press_buttons(BTN_R, hold_frames=4, release_frames=16, proc=ares.proc)
        elif m == 2:
            gdb.advance_frames(8, proc=ares.proc)
        else:
            gdb.press_buttons(BTN_B, hold_frames=3, release_frames=18, proc=ares.proc)
    raise AssertionError(
        f"Failed to return to Army Org root menu ({desc}): "
        f"mode={gdb.read_s16(org_ws + ORG_OFF_MODE)} "
        f"phase={gdb.read_s16(org_ws + ORG_OFF_PHASE)} "
        f"pidx={gdb.read_s32(org_ws + ORG_OFF_PAGE_INDEX)}"
    )


def _army_org_class_change_probe(ares: AresInstance, gdb: GdbClient, org_ws: int) -> dict:
    """Drive real controller input in Army Org (State 6) to perform a genuine Class Change."""
    # Root action menu (mode == 4, phase == 3, page_index == 0) -> Characters (submenu == 4).
    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 0, lambda _a, sub: sub == 4, "Characters submenu (4)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=10, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_s16(org_ws + ORG_OFF_MODE) == 4
        and g.read_s16(org_ws + ORG_OFF_PHASE) == 3
        and g.read_s32(org_ws + ORG_OFF_PAGE_INDEX) == 1,
        timeout_s=10.0,
        poll_s=0.15,
        desc="Army Org Characters submenu",
        proc=ares.proc,
    )

    # Submenu 4 -> Class Change (action == 20).
    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 1, lambda act, _s: act == 20, "Class Change action (20)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=14, proc=ares.proc)
    # Dismiss optional Guide Message (mode 11) shown when entering Class Change before phase 2,
    # and re-press A if still on submenu page 1 (mode 4, phase 3).
    t_enter = time.monotonic()
    for _ in range(45):
        if time.monotonic() - t_enter >= 90.0:
            break
        cur_m = gdb.read_s16(org_ws + ORG_OFF_MODE)
        cur_p = gdb.read_s16(org_ws + ORG_OFF_PHASE)
        cur_act = gdb.read_s32(org_ws + ORG_OFF_ACTION)
        if cur_m == 6 and cur_p == 2 and cur_act == 20:
            break
        if cur_m == 11:
            gdb.advance_frames(12, proc=ares.proc)
            gdb.press_buttons(BTN_A, hold_frames=4, release_frames=10, proc=ares.proc)
        elif cur_m == 4 and cur_p == 3 and gdb.read_s32(org_ws + ORG_OFF_PAGE_INDEX) == 1:
            gdb.press_buttons(BTN_A, hold_frames=4, release_frames=14, proc=ares.proc)
        else:
            gdb.advance_frames(8, proc=ares.proc)
    _wait_org_mode(
        gdb,
        ares.proc,
        org_ws,
        lambda m, p, _s: m == 6 and p == 2 and gdb.read_s32(org_ws + ORG_OFF_ACTION) == 20,
        f"Class Change member select (mode 6, phase 2; cur m={gdb.read_s16(org_ws + ORG_OFF_MODE)} "
        f"p={gdb.read_s16(org_ws + ORG_OFF_PHASE)} act={gdb.read_s32(org_ws + ORG_OFF_ACTION)})",
        timeout_s=15.0,
    )

    # Find an eligible Fighter (class 2, e.g. seeded Wounded Lv10 or Promo Lv15) via cursor movement.
    chosen_member = -1
    for step_idx in range(20):
        mem = gdb.read_u16(org_ws + ORG_OFF_MEMBER)
        if 0 < mem < 100:
            cls_id = gdb.read_u8(ADDR_PLAYER_ROSTER + mem * CHAR56_STRIDE + CHAR56_OFF_PRIMARY_CLASS)
            if cls_id == 2:
                chosen_member = mem
                break
        btn = BTN_RIGHT if (step_idx % 4) != 3 else BTN_DOWN
        gdb.press_buttons(btn, hold_frames=4, release_frames=6, proc=ares.proc)
    assert chosen_member > 0, "Class Change probe could not highlight a seeded Fighter (class 2)"

    # Open the class grid for the chosen Fighter.
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
    _wait_org_mode(
        gdb,
        ares.proc,
        org_ws,
        lambda m, p, s: m == 6 and p == 7 and s == 0,
        "Class Change grid ready (mode 6, phase 7, step 0)",
        timeout_s=15.0,
    )

    old_class = gdb.read_u8(org_ws + ORG_OFF_CUR_CLASS)
    class_count = gdb.read_u16(org_ws + ORG_OFF_CLASS_COUNT)
    target_class = 0
    # Class grid is 4-row column-major (DOWN moves row 0..3, RIGHT moves +4, UP moves row -1).
    # Reset to top-left cell first, then sweep column-by-column checking indicator_flag == 0.
    for _ in range(4):
        if (gdb.read_u16(org_ws + ORG_OFF_CLASS_POS) & 3) == 0:
            break
        gdb.press_buttons(BTN_UP, hold_frames=4, release_frames=6, proc=ares.proc)
    for _ in range(max((class_count + 3) // 4, 1)):
        if gdb.read_u16(org_ws + ORG_OFF_CLASS_POS) < 4:
            break
        gdb.press_buttons(BTN_LEFT, hold_frames=4, release_frames=6, proc=ares.proc)

    num_cols = max((class_count + 3) // 4, 1)
    for col in range(num_cols):
        for row in range(4):
            sel_cls = gdb.read_u16(org_ws + ORG_OFF_SEL_CLASS)
            ind_flag = gdb.read_u8(org_ws + ORG_OFF_INDICATOR_FLAG)
            if sel_cls != old_class and sel_cls > 0 and ind_flag == 0:
                target_class = sel_cls
                break
            if row < 3:
                gdb.press_buttons(BTN_DOWN, hold_frames=4, release_frames=6, proc=ares.proc)
        if target_class > 0:
            break
        if col + 1 < num_cols:
            gdb.press_buttons(BTN_RIGHT, hold_frames=4, release_frames=6, proc=ares.proc)
            for _ in range(3):
                if (gdb.read_u16(org_ws + ORG_OFF_CLASS_POS) & 3) == 0:
                    break
                gdb.press_buttons(BTN_UP, hold_frames=4, release_frames=6, proc=ares.proc)
    assert target_class > 0 and target_class != old_class, (
        f"Class Change probe found no eligible promotion for member {chosen_member} "
        f"(old_class={old_class}, class_count={class_count}, "
        f"last_sel={gdb.read_u16(org_ws + ORG_OFF_SEL_CLASS)}, err={gdb.read_u8(org_ws + ORG_OFF_CLASS_ERR)})"
    )

    # Confirm class change and accept confirmation dialogs (mode 11) until primary_class_id updates.
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
    t_cc = time.monotonic()
    new_class = old_class
    mode11_retries = 0
    while time.monotonic() - t_cc < 60.0 and mode11_retries < 35:
        cur_mode = gdb.read_s16(org_ws + ORG_OFF_MODE)
        if cur_mode == 11:
            mode11_retries += 1
            gdb.advance_frames(24 if mode11_retries > 2 else 18, proc=ares.proc)
            gdb.press_buttons(BTN_A, hold_frames=5, release_frames=16, proc=ares.proc)
        else:
            gdb.advance_frames(8, proc=ares.proc)
        new_class = gdb.read_u8(
            ADDR_PLAYER_ROSTER + chosen_member * CHAR56_STRIDE + CHAR56_OFF_PRIMARY_CLASS
        )
        if new_class == target_class:
            break
    assert new_class == target_class and new_class != old_class, (
        f"Class Change did not commit for member {chosen_member}: expected {target_class}, "
        f"got {new_class} (mode={gdb.read_s16(org_ws + ORG_OFF_MODE)}, "
        f"phase={gdb.read_s16(org_ws + ORG_OFF_PHASE)}, step={gdb.read_s16(org_ws + ORG_OFF_STEP)})"
    )

    # Wait for animation to settle back to phase 7 step 0, then back out cleanly to root action menu.
    _wait_org_mode(
        gdb,
        ares.proc,
        org_ws,
        lambda m, p, s: m == 6 and p == 7 and s == 0,
        "Class Change animation settle",
        timeout_s=15.0,
    )
    for _ in range(8):
        m = gdb.read_s16(org_ws + ORG_OFF_MODE)
        p = gdb.read_s16(org_ws + ORG_OFF_PHASE)
        pidx = gdb.read_s32(org_ws + ORG_OFF_PAGE_INDEX)
        if m == 4 and p == 3 and pidx == 0:
            break
        gdb.press_buttons(BTN_B, hold_frames=4, release_frames=14, proc=ares.proc)
    _wait_org_mode(
        gdb,
        ares.proc,
        org_ws,
        lambda m, p, _s: m == 4 and p == 3 and gdb.read_s32(org_ws + ORG_OFF_PAGE_INDEX) == 0,
        "Return to Army Org root menu after Class Change",
        timeout_s=10.0,
    )
    return {
        "member": chosen_member,
        "oldClass": old_class,
        "newClass": new_class,
    }


def _army_org_consumable_bag_probe(
    ares: AresInstance,
    gdb: GdbClient,
    org_ws: int,
    bag_capacity: int,
) -> dict:
    """Open Army Org Consumable Use menu (submenu 5 -> action 24) and scroll through every row."""
    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 0, lambda _a, sub: sub == 5, "Items submenu (5)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_s16(org_ws + ORG_OFF_MODE) == 4
        and g.read_s16(org_ws + ORG_OFF_PHASE) == 3
        and g.read_s32(org_ws + ORG_OFF_PAGE_INDEX) == 1,
        timeout_s=10.0,
        poll_s=0.15,
        desc="Army Org Items submenu",
        proc=ares.proc,
    )

    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 1, lambda act, _s: act == 24, "Use Consumable action (24)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
    _wait_org_mode(
        gdb,
        ares.proc,
        org_ws,
        lambda m, p, _s: m == 6 and p == 1 and gdb.read_s32(org_ws + ORG_OFF_ACTION) == 24,
        "Consumable Use list open (mode 6, phase 1)",
        timeout_s=12.0,
    )

    row_count = gdb.read_u8(org_ws + ORG_OFF_ROW_COUNT)
    min_expected_rows = 5 if bag_capacity > 40 else 3
    assert row_count >= min_expected_rows, (
        f"Consumable Bag row_count={row_count} < expected {min_expected_rows} (bagCapacity={bag_capacity})"
    )

    seen_slots: list[int] = []
    max_pos_seen = -1
    for _ in range(row_count * 2 + 4):
        pos = gdb.read_s16(org_ws + ORG_OFF_ITEM_POS)
        if 0 <= pos < row_count:
            slot_idx = gdb.read_u16(org_ws + ORG_OFF_ROW_INDICES + pos * 2)
            if slot_idx not in seen_slots:
                seen_slots.append(slot_idx)
            max_pos_seen = max(max_pos_seen, pos)
        if max_pos_seen >= row_count - 1:
            break
        gdb.press_buttons(BTN_DOWN, hold_frames=4, release_frames=6, proc=ares.proc)

    assert max_pos_seen == row_count - 1, (
        f"Consumable Bag scroll stopped at pos {max_pos_seen}, expected {row_count - 1} (seen_slots={seen_slots})"
    )
    max_slot_seen = max(seen_slots) if seen_slots else -1
    if bag_capacity > 40:
        assert max_slot_seen >= 40, (
            f"Expanded LC10 bag (cap={bag_capacity}) scroll never reached slot >= 40 (seen_slots={seen_slots})"
        )

    bag_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    assert bag_fb["non_black_ratio"] >= 0.10, f"Consumable Bag FB appears blank: {bag_fb}"

    # Actually USE the top usable stat consumable (Stone of Quickness, ID 15, row 0) on a character
    # to verify Army Org consumable execution works end-to-end.
    consumed_ok = False
    consumed_target = 0
    consumed_delta = 0
    seen_states: list[tuple[int, int, int]] = []
    for _ in range(row_count + 2):
        if gdb.read_s16(org_ws + ORG_OFF_ITEM_POS) == 0:
            break
        gdb.press_buttons(BTN_UP, hold_frames=4, release_frames=6, proc=ares.proc)
    if gdb.read_s16(org_ws + ORG_OFF_ITEM_POS) == 0:
        slot0 = gdb.read_u16(org_ws + ORG_OFF_ROW_INDICES)
        # Retail g_item_inventory is at 0x80193AC0; on expanded bag it lives in permanent RAM,
        # so track roster Agility (+0x24) across characters 1..20 as a shift-proof check.
        agi_before = {
            cid: gdb.read_u16(ADDR_PLAYER_ROSTER + cid * CHAR56_STRIDE + 0x24)
            for cid in range(1, 21)
        }
        gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
        # Select member (phase 2) -> confirm preview (phase 3) -> sparkle/apply (phases 4..5).
        t_use = time.monotonic()
        while time.monotonic() - t_use < 25.0:
            for cid, before_val in agi_before.items():
                now_val = gdb.read_u16(ADDR_PLAYER_ROSTER + cid * CHAR56_STRIDE + 0x24)
                if now_val > before_val:
                    consumed_ok = True
                    consumed_target = cid
                    consumed_delta = now_val - before_val
                    break
            if consumed_ok:
                break
            cur_m = gdb.read_s16(org_ws + ORG_OFF_MODE)
            cur_p = gdb.read_s16(org_ws + ORG_OFF_PHASE)
            sel_mem = gdb.read_u8(org_ws + 0x18B)
            st_key = (cur_m, cur_p, sel_mem)
            if not seen_states or seen_states[-1] != st_key:
                seen_states.append(st_key)
            if cur_m == 6 and cur_p == 2 and sel_mem == 255:
                gdb.press_buttons(BTN_RIGHT, hold_frames=4, release_frames=8, proc=ares.proc)
            elif cur_m == 11 or (cur_m == 6 and cur_p in (1, 2, 3)):
                gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
            else:
                gdb.advance_frames(8, proc=ares.proc)
        _ = slot0
    assert consumed_ok, (
        f"Army Org consumable execution failed: Stone of Quickness (ID 15) did not increment any character's Agility (+0x24) "
        f"(states={seen_states[-12:]})"
    )

    # Exit Use Item menu cleanly back to root menu.
    _return_to_org_root_menu(ares, gdb, org_ws, "after Consumable Bag")

    return {
        "rowCount": row_count,
        "seenSlots": seen_slots,
        "maxSlotSeen": max_slot_seen,
        "consumedItemOk": consumed_ok,
        "nonBlack": round(bag_fb["non_black_ratio"], 3),
    }


def _maybe_save_ppm(capture_dir: Optional[pathlib.Path], filename: str, fb) -> None:
    if capture_dir is not None and fb is not None:
        capture_dir.mkdir(parents=True, exist_ok=True)
        write_ppm_rgba5551(capture_dir / filename, fb)


def _army_org_inventory_sort_probe(
    ares: AresInstance,
    gdb: GdbClient,
    org_ws: int,
    capture_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Open Army Org Sort Inventory (submenu 5 -> action 28) and sort both Equipment & Consumables by Name.

    Exercises relocated 0x01DC7AAC (equipment sort names / lc_compare_equip_names for IDs >= 278)
    and 0x01DC80AE (consumable sort names for IDs >= 45) without crashing or corrupting stock.
    """
    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 0, lambda _a, sub: sub == 5, "Items submenu (5)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_s16(org_ws + ORG_OFF_MODE) == 4
        and g.read_s16(org_ws + ORG_OFF_PHASE) == 3
        and g.read_s32(org_ws + ORG_OFF_PAGE_INDEX) == 1,
        timeout_s=10.0,
        poll_s=0.15,
        desc="Army Org Items submenu for Sort",
        proc=ares.proc,
    )

    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 1, lambda act, _s: act == 28, "Sort Inventory action (28)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=14, proc=ares.proc)
    _wait_org_mode(
        gdb,
        ares.proc,
        org_ws,
        lambda m, p, _s: m == 6 and p == 1 and gdb.read_s32(org_ws + ORG_OFF_ACTION) == 28,
        "Sort Inventory open (mode 6, phase 1)",
        timeout_s=12.0,
    )

    # Verify SortMenu struct and decompressed sort-name tables (0x1DC7AAC & 0x1DC80AE).
    sort_ptr = gdb.read_u32(org_ws + ORG_OFF_SORT_PTR)
    assert 0x80000000 <= sort_ptr < 0x80800000, f"Invalid SortMenu pointer {sort_ptr:#010x}"
    eq_names_ptr = gdb.read_u32(sort_ptr + 0)
    cons_names_ptr = gdb.read_u32(sort_ptr + 4)
    assert 0x80000000 <= eq_names_ptr < 0x80800000, f"Invalid equipment sort-names ptr {eq_names_ptr:#010x}"
    assert 0x80000000 <= cons_names_ptr < 0x80800000, f"Invalid consumable sort-names ptr {cons_names_ptr:#010x}"

    # Temporarily force primary sort key = 5 (Name) across all 8 categories so pressing A
    # exercises lc_compare_equip_names (equipment >= 278) and consumable sort names (>= 45).
    saved_lists = gdb.read_mem(ADDR_SORT_MENU_LISTS, 8 * 13)
    patched_lists = bytearray(saved_lists)
    for cat in range(8):
        patched_lists[cat * 13 + 0] = 5
    gdb.write_mem(ADDR_SORT_MENU_LISTS, bytes(patched_lists))

    sorted_equip = False
    sorted_consumable = False
    try:
        cat_count = max(1, min(8, gdb.read_u8(org_ws + ORG_OFF_CATEGORY_COUNT)))
        for step in range(cat_count):
            tab = gdb.read_u8(org_ws + ORG_OFF_ACTIVE_TAB)
            cat_id = gdb.read_u8(org_ws + ORG_OFF_CATEGORIES + (tab & 7))
            if cat_id < 7 and not sorted_equip:
                gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
                sorted_equip = True
            elif cat_id >= 7 and not sorted_consumable:
                gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
                sorted_consumable = True
            if sorted_equip and sorted_consumable:
                break
            if step + 1 < cat_count:
                gdb.press_buttons(BTN_RIGHT, hold_frames=4, release_frames=10, proc=ares.proc)
        raw_sort_fb = gdb.capture_vi_framebuffer()
        _maybe_save_ppm(capture_dir, "army_org_inventory_sort.ppm", raw_sort_fb)
        sort_fb = framebuffer_stats(raw_sort_fb)
        assert sort_fb["non_black_ratio"] >= 0.10, f"Inventory Sort FB blank: {sort_fb}"
    finally:
        gdb.write_mem(ADDR_SORT_MENU_LISTS, saved_lists)

    # Back out cleanly to Army Org root action menu.
    _return_to_org_root_menu(ares, gdb, org_ws, "after Inventory Sort")
    return {
        "sortedEquip": sorted_equip,
        "sortedConsumable": sorted_consumable,
        "nonBlack": round(sort_fb["non_black_ratio"], 3),
    }


def _army_org_class_catalog_probe(
    ares: AresInstance,
    gdb: GdbClient,
    org_ws: int,
    capture_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Open Army Org Browse Class Counts (submenu 7/9 -> action 31) and cycle categories & rows.

    Exercises func_000cc828, lc_category_tabs on draw_class_panel, and radar requirement chart
    rendering (army_org_build_class_requirement_chart) across retail and expanded classes >= 172.
    """
    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 0, lambda _a, sub: sub in (7, 9), "Classes submenu (7/9)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_s16(org_ws + ORG_OFF_MODE) == 4
        and g.read_s16(org_ws + ORG_OFF_PHASE) == 3
        and g.read_s32(org_ws + ORG_OFF_PAGE_INDEX) == 1,
        timeout_s=10.0,
        poll_s=0.15,
        desc="Army Org Classes submenu",
        proc=ares.proc,
    )

    _navigate_org_page_to(
        gdb, ares.proc, org_ws, 1, lambda act, _s: act == 31, "Class Catalog action (31)"
    )
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=14, proc=ares.proc)
    # Dismiss any first-time guide prompt (mode 11) cleanly once it opens, waiting for mode 11
    # to close before polling again so we never double-tap A into phase 5 (member select).
    t_enter = time.monotonic()
    while time.monotonic() - t_enter < 25.0:
        cur_m = gdb.read_s16(org_ws + ORG_OFF_MODE)
        cur_p = gdb.read_s16(org_ws + ORG_OFF_PHASE)
        cur_act = gdb.read_s32(org_ws + ORG_OFF_ACTION)
        if cur_m == 6 and cur_p == 3 and cur_act == 31:
            break
        if cur_m == 11:
            gdb.advance_frames(18, proc=ares.proc)
            gdb.press_buttons(BTN_A, hold_frames=2, release_frames=22, proc=ares.proc)
        else:
            gdb.advance_frames(6, proc=ares.proc)
    _wait_org_mode(
        gdb,
        ares.proc,
        org_ws,
        lambda m, p, _s: m == 6 and p == 3 and gdb.read_s32(org_ws + ORG_OFF_ACTION) == 31,
        f"Class Catalog ready (mode 6, phase 3; got m={gdb.read_s16(org_ws + ORG_OFF_MODE)} "
        f"p={gdb.read_s16(org_ws + ORG_OFF_PHASE)} act={gdb.read_s32(org_ws + ORG_OFF_ACTION)})",
        timeout_s=12.0,
    )

    seen_classes: list[int] = []
    cat_count = max(1, min(8, gdb.read_u8(org_ws + ORG_OFF_CATEGORY_COUNT)))
    for cat_step in range(min(cat_count, 4)):
        sel_cls = gdb.read_u16(org_ws + ORG_OFF_SEL_CLASS)
        if sel_cls > 0 and sel_cls not in seen_classes:
            seen_classes.append(sel_cls)
        for _ in range(3):
            gdb.press_buttons(BTN_DOWN, hold_frames=3, release_frames=8, proc=ares.proc)
            sel_cls = gdb.read_u16(org_ws + ORG_OFF_SEL_CLASS)
            if sel_cls > 0 and sel_cls not in seen_classes:
                seen_classes.append(sel_cls)
        if cat_step + 1 < min(cat_count, 4):
            gdb.press_buttons(BTN_RIGHT, hold_frames=4, release_frames=10, proc=ares.proc)

    raw_cat_fb = gdb.capture_vi_framebuffer()
    _maybe_save_ppm(capture_dir, "army_org_class_catalog.ppm", raw_cat_fb)
    cat_fb = framebuffer_stats(raw_cat_fb)
    assert cat_fb["non_black_ratio"] >= 0.10, f"Class Catalog FB blank: {cat_fb}"

    # Back out cleanly to Army Org root action menu.
    _return_to_org_root_menu(ares, gdb, org_ws, "after Class Catalog")
    return {
        "seenClasses": seen_classes[:12],
        "categories": cat_count,
        "nonBlack": round(cat_fb["non_black_ratio"], 3),
    }


def _army_org_status_and_equip_probe(ares: AresInstance, gdb: GdbClient, org_ws: int) -> dict:
    """Open a unit's Status / Equipment screen in Army Org (verifying displayLuck & chaosCounter HUD)."""
    # Back out from root action menu (mode 4) to squad overview (mode 2/3), open Squad 0 (A),
    # then inspect Magnus's character card (A), verifying rendered pixels and zero crash.
    for _ in range(4):
        if gdb.read_s16(org_ws + ORG_OFF_MODE) != 4:
            break
        gdb.press_buttons(BTN_B, hold_frames=4, release_frames=10, proc=ares.proc)
    gdb.advance_frames(10, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=16, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=16, proc=ares.proc)
    card_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    assert card_fb["non_black_ratio"] >= 0.10, f"Army Org Status/Luck card FB blank: {card_fb}"
    # Exercise tab toggle (BTN_R / BTN_L) across Status & Equipment views.
    gdb.press_buttons(BTN_R, hold_frames=3, release_frames=12, proc=ares.proc)
    equip_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    assert equip_fb["non_black_ratio"] >= 0.10, f"Army Org Equipment tab FB blank: {equip_fb}"
    for _ in range(4):
        gdb.press_buttons(BTN_B, hold_frames=4, release_frames=10, proc=ares.proc)
    return {
        "cardNonBlack": round(card_fb["non_black_ratio"], 3),
        "equipTabNonBlack": round(equip_fb["non_black_ratio"], 3),
    }


def _world_map_sram_save_reload_probe(ares: AresInstance, gdb: GdbClient) -> dict:
    """Save Slot 0 via World Map's own MIPS Save menu, clobber RAM, reload via State 18, assert parity."""
    marker_goth = 432100
    marker_cf = 63
    orig_goth = gdb.read_u32(ADDR_PLAYER_GOTH)
    orig_cf = gdb.read_u8(ADDR_CHAOS_FRAME)
    orig_route_node = gdb.read_u8(0x80196A9A)

    world_ctx = gdb.read_u32(ADDR_WORLD_CTX)
    assert 0x80000000 <= world_ctx < 0x80800000, f"Invalid world_ctx {world_ctx:#010x}"

    try:
        # World Map's save handler writes D_80197AF8->nodes[D_80196A9A] as the 1-based preview
        # location ID; ensure a valid 1-based node (1 = Castro Canyon) on fresh newArmy saves.
        if orig_route_node == 0:
            gdb.write_u8(0x80196A9A, 1)
        gdb.write_u32(ADDR_PLAYER_GOTH, marker_goth)
        gdb.write_u8(ADDR_CHAOS_FRAME, marker_cf)
        # Press R to open World Map command strip (phase 4).
        for _ in range(4):
            if gdb.read_s16(world_ctx + WM_OFF_PHASE) == 4:
                break
            gdb.press_buttons(BTN_R, hold_frames=4, release_frames=14, proc=ares.proc)
        gdb.wait_until(
            lambda g: g.read_s16(world_ctx + WM_OFF_PHASE) == 4,
            timeout_s=10.0,
            poll_s=0.15,
            desc="World Map command strip (phase 4)",
            proc=ares.proc,
        )
        # Step right until choices[selection] == 4 (Save).
        count = max(1, min(7, gdb.read_u8(world_ctx + WM_OFF_COUNT)))
        found_save = False
        for _ in range(count + 2):
            sel = gdb.read_u16(world_ctx + WM_OFF_SELECTION)
            choice = gdb.read_u8(world_ctx + WM_OFF_CHOICES + (sel % 7))
            if choice == 4:
                found_save = True
                break
            gdb.press_buttons(BTN_RIGHT, hold_frames=3, release_frames=8, proc=ares.proc)
        assert found_save, "World Map command strip missing Save choice (4)"

        # Open Save Slot menu (phase 5).
        gdb.press_buttons(BTN_A, hold_frames=4, release_frames=14, proc=ares.proc)
        gdb.wait_until(
            lambda g: g.read_s16(world_ctx + WM_OFF_PHASE) == 5,
            timeout_s=10.0,
            poll_s=0.15,
            desc="World Map Save Slot selection (phase 5)",
            proc=ares.proc,
        )
        # Select Slot 0 (ensure saveRowIndex == 0).
        if gdb.read_s16(world_ctx + WM_OFF_SAVE_ROW_INDEX) != 0:
            gdb.press_buttons(BTN_UP, hold_frames=3, release_frames=8, proc=ares.proc)
        assert gdb.read_s16(world_ctx + WM_OFF_SAVE_ROW_INDEX) == 0, "Could not select Save Slot 0"

        # Open confirmation prompt (phase 6) and confirm Yes -> native SRAM write!
        gdb.press_buttons(BTN_A, hold_frames=4, release_frames=14, proc=ares.proc)
        gdb.wait_until(
            lambda g: g.read_s16(world_ctx + WM_OFF_PHASE) == 6,
            timeout_s=10.0,
            poll_s=0.15,
            desc="World Map Save confirmation (phase 6)",
            proc=ares.proc,
        )
        gdb.advance_frames(10, proc=ares.proc)
        gdb.press_buttons(BTN_A, hold_frames=4, release_frames=16, proc=ares.proc)
        # Wait for SRAM write & preview refresh to return cleanly to phase 5 (or 3).
        gdb.wait_until(
            lambda g: g.read_s16(world_ctx + WM_OFF_PHASE) in (3, 5),
            timeout_s=15.0,
            poll_s=0.2,
            desc="World Map Save completion",
            proc=ares.proc,
        )
        # Back out to idle World Map (phase 3).
        for _ in range(4):
            if gdb.read_s16(world_ctx + WM_OFF_PHASE) == 3:
                break
            gdb.press_buttons(BTN_B, hold_frames=4, release_frames=12, proc=ares.proc)

        # Clobber RAM values and reload Slot 0 through State 18 Load Menu to verify SRAM parity!
        gdb.write_u32(ADDR_PLAYER_GOTH, 11111)
        gdb.write_u8(ADDR_CHAOS_FRAME, 11)
        hotload_state(gdb, ares.proc, 18)
        gdb.wait_until(
            lambda g: g.read_u16(ADDR_CURRENT_STATE) == 18 and g.read_u32(ADDR_QUEST_PHASE) == 4,
            timeout_s=15.0,
            poll_s=0.2,
            desc="Load Menu ready for SRAM round-trip",
            proc=ares.proc,
        )
        gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
        try:
            gdb.wait_until(
                lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
                timeout_s=4.0,
                poll_s=0.2,
                desc="World Map after Slot 0 reload (1st A)",
                proc=ares.proc,
            )
        except HangError:
            gdb.press_buttons(BTN_A, hold_frames=4, release_frames=12, proc=ares.proc)
            gdb.wait_until(
                lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
                timeout_s=12.0,
                poll_s=0.2,
                desc="World Map after Slot 0 reload",
                proc=ares.proc,
            )
        gdb.advance_frames(15, proc=ares.proc)
        reloaded_goth = gdb.read_u32(ADDR_PLAYER_GOTH)
        reloaded_cf = gdb.read_u8(ADDR_CHAOS_FRAME)
        assert reloaded_goth == marker_goth, (
            f"Normal SRAM round-trip Goth mismatch: got {reloaded_goth}, expected {marker_goth}"
        )
        assert reloaded_cf == marker_cf, (
            f"Normal SRAM round-trip ChaosFrame mismatch: got {reloaded_cf}, expected {marker_cf}"
        )
        return {"ok": True, "reloadedGoth": reloaded_goth, "reloadedCF": reloaded_cf}
    finally:
        if gdb.read_u16(ADDR_CURRENT_STATE) == 5:
            gdb.write_u32(ADDR_PLAYER_GOTH, orig_goth)
            gdb.write_u8(ADDR_CHAOS_FRAME, orig_cf)


def _music_menu_probe(ares: AresInstance, gdb: GdbClient) -> dict:
    """Enter State 16 (Music Menu), start & stop playback, verify VI/audio thread stays responsive.

    State 16 is OB64's one-way debug Music Menu (empty leave hook, custom descriptor_15 double
    framebuffers), so run it as the final terminal probe before Ares exits.
    """
    hotload_state(gdb, ares.proc, 16)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 16,
        timeout_s=12.0,
        poll_s=0.2,
        desc="State 16 Music Menu",
        proc=ares.proc,
    )
    gdb.advance_frames(20, proc=ares.proc)
    fc0 = gdb.read_u32(ADDR_FRAME_COUNTER)
    gdb.press_buttons(BTN_DOWN, hold_frames=3, release_frames=8, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=12, proc=ares.proc)
    gdb.advance_frames(30, proc=ares.proc)
    fc1 = gdb.read_u32(ADDR_FRAME_COUNTER)
    assert fc1 - fc0 >= 30, f"Music Menu frame stall: fc {fc0} -> {fc1}"
    fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    assert fb["non_black_ratio"] >= 0.05, f"Music Menu FB blank: {fb}"
    gdb.press_buttons(BTN_B, hold_frames=3, release_frames=10, proc=ares.proc)
    return {"ok": True, "framesAdvanced": fc1 - fc0, "nonBlack": round(fb["non_black_ratio"], 3)}


def suite_world_army_shop(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    sram_meta: Optional[dict] = None,
    quick: bool = False,
    capture_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Suite 2: World Map (State 5), Army Org (State 6 + Class Change + Bag), and Recovery Shop (State 21->20)."""
    t0 = time.monotonic()
    bag_capacity = int((sram_meta or {}).get("bagCapacity", 40))

    # Ensure we are on World Map (State 5).
    if gdb.read_u16(ADDR_CURRENT_STATE) != 5:
        hotload_state(gdb, ares.proc, 5)
        gdb.wait_until(lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5, timeout_s=12.0, desc="State 5", proc=ares.proc)
        gdb.advance_frames(15, proc=ares.proc)

    world_mode = gdb.read_u32(ADDR_WORLD_MODE)
    world_ctx = gdb.read_u32(ADDR_WORLD_CTX)
    assert world_mode == 1, f"Expected D_801977C8 == 1 on World Map, got {world_mode}"
    assert 0x80000000 <= world_ctx < 0x80800000, f"Invalid World Map ctx {world_ctx:#010x}"
    gdb.press_buttons(BTN_RIGHT, hold_frames=3, release_frames=6, proc=ares.proc)
    raw_wm_fb = gdb.capture_vi_framebuffer()
    _maybe_save_ppm(capture_dir, "world_map.ppm", raw_wm_fb)
    wm_fb = framebuffer_stats(raw_wm_fb)
    assert wm_fb["non_black_ratio"] >= 0.10, f"World Map FB appears blank: {wm_fb}"

    # Snapshot roster, Goth, and live equipment inventory (retail or relocated LC13) before Army Org transactions.
    gdb.halt_at_frame_sync(proc=ares.proc)
    saved_roster = gdb.read_mem(ADDR_PLAYER_ROSTER, SIZE_PLAYER_ROSTER)
    saved_goth = gdb.read_u32(ADDR_PLAYER_GOTH)
    equip_addr = meta.equipment_inventory_addr
    equip_size = meta.equipment_inventory_capacity * 4
    saved_equip = gdb.read_mem(equip_addr, equip_size)

    # Transition cleanly from World Map (State 5 -> native cleanup) into Army Org (State 6).
    hotload_state(gdb, ares.proc, 6, pre_setup=lambda g: g.write_u8(ADDR_MENU_MODE_FLAG, 0))
    gdb.wait_until(lambda g: g.read_u16(ADDR_CURRENT_STATE) == 6, timeout_s=12.0, desc="State 6 Army Org", proc=ares.proc)
    gdb.advance_frames(20, proc=ares.proc)
    org_mode = gdb.read_u32(ADDR_WORLD_MODE)
    org_ws = gdb.read_u32(ADDR_ARMY_ORG_WS)
    assert org_mode == 2, f"Expected D_801977C8 == 2 in Army Org, got {org_mode}"
    assert 0x80000000 <= org_ws < 0x80800000, f"Invalid Army Org workspace {org_ws:#010x}"

    class_change_res: Optional[dict] = None
    bag_res: Optional[dict] = None
    inv_sort_res: Optional[dict] = None
    class_catalog_res: Optional[dict] = None
    status_card_res: Optional[dict] = None
    if quick:
        gdb.press_buttons(BTN_DOWN, hold_frames=2, release_frames=5, proc=ares.proc)
        gdb.press_buttons(BTN_A, hold_frames=2, release_frames=10, proc=ares.proc)
        org_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
        assert org_fb["non_black_ratio"] >= 0.10, f"Army Org FB appears blank: {org_fb}"
        gdb.press_buttons(BTN_B, hold_frames=2, release_frames=6, proc=ares.proc)
    else:
        # Wait for Army Org intro fade to reach mode 2 phase 4 (or mode 3), then press R to open Action Menu.
        _wait_org_mode(
            gdb,
            ares.proc,
            org_ws,
            lambda m, p, _s: (m == 2 and p == 4) or m == 3,
            "Army Org ready for R action menu",
            timeout_s=12.0,
        )
        gdb.press_buttons(BTN_R, hold_frames=4, release_frames=12, proc=ares.proc)
        _wait_org_mode(
            gdb,
            ares.proc,
            org_ws,
            lambda m, p, _s: m == 4 and p == 3 and gdb.read_s32(org_ws + ORG_OFF_PAGE_INDEX) == 0,
            "Army Org root action menu (mode 4, phase 3)",
            timeout_s=10.0,
        )
        org_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
        assert org_fb["non_black_ratio"] >= 0.10, f"Army Org FB appears blank: {org_fb}"

        class_change_res = _army_org_class_change_probe(ares, gdb, org_ws)
        bag_res = _army_org_consumable_bag_probe(ares, gdb, org_ws, bag_capacity=bag_capacity)
        inv_sort_res = _army_org_inventory_sort_probe(ares, gdb, org_ws, capture_dir=capture_dir)
        class_catalog_res = _army_org_class_catalog_probe(ares, gdb, org_ws, capture_dir=capture_dir)
        status_card_res = _army_org_status_and_equip_probe(ares, gdb, org_ws)

    # Transition cleanly from Army Org (native cleanup) into Melphy's Recovery Shop (State 21 -> 20).
    hotload_state(gdb, ares.proc, 21)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 20,
        timeout_s=15.0,
        desc="State 20 Recovery Shop",
        proc=ares.proc,
    )
    gdb.advance_frames(45, proc=ares.proc)
    shop_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    if shop_fb["non_black_ratio"] < 0.10:
        gdb.advance_frames(30, proc=ares.proc)
        shop_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    assert shop_fb["non_black_ratio"] >= 0.10, f"Recovery Shop FB appears blank: {shop_fb}"

    # Return cleanly to World Map (State 5) and restore pre-transaction roster/Goth/equipment.
    hotload_state(gdb, ares.proc, 5)
    gdb.wait_until(lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5, timeout_s=12.0, desc="Return to State 5", proc=ares.proc)
    gdb.halt_at_frame_sync(proc=ares.proc)
    gdb.write_mem(ADDR_PLAYER_ROSTER, saved_roster)
    gdb.write_u32(ADDR_PLAYER_GOTH, saved_goth)
    gdb.write_mem(equip_addr, saved_equip)
    gdb.advance_frames(10, proc=ares.proc)

    sram_roundtrip_res: Optional[dict] = None
    if not quick:
        sram_roundtrip_res = _world_map_sram_save_reload_probe(ares, gdb)
        # Re-restore clean seeded roster/Goth after reload round-trip.
        gdb.halt_at_frame_sync(proc=ares.proc)
        gdb.write_mem(ADDR_PLAYER_ROSTER, saved_roster)
        gdb.write_u32(ADDR_PLAYER_GOTH, saved_goth)
        gdb.write_mem(equip_addr, saved_equip)

    return {
        "ok": True,
        "elapsed_s": round(time.monotonic() - t0, 2),
        "worldNonBlack": round(wm_fb["non_black_ratio"], 3),
        "armyOrgNonBlack": round(org_fb["non_black_ratio"], 3),
        "shopNonBlack": round(shop_fb["non_black_ratio"], 3),
        "classChange": class_change_res,
        "consumableBag": bag_res,
        "inventorySort": inv_sort_res,
        "classCatalog": class_catalog_res,
        "statusAndEquip": status_card_res,
        "sramRoundTrip": sram_roundtrip_res,
    }


def probe_mylesia(ares: AresInstance, gdb: GdbClient, meta: RomMetadata,
                  capture_dir: Optional[pathlib.Path]) -> dict:
    def addr(retail: int) -> int:
        return meta.stage_symbols.get(f"D_{retail:08X}", retail)

    def arena_call(entry: int, arg: int) -> int:
        # Call the game's allocator between frames. Restore the interrupted register file.
        saved = gdb.cmd("g")
        assert saved and len(saved) >= 38 * 16
        regs = [saved[i:i + 16] for i in range(0, len(saved), 16)]
        regs[4] = f"{arg | (0xFFFFFFFF00000000 if arg & 0x80000000 else 0):016x}"
        regs[31] = regs[37]
        regs[37] = f"{entry | 0xFFFFFFFF00000000:016x}"
        if gdb.cmd("G" + "".join(regs)) != "OK":
            raise RuntimeError("Ares refused allocator call")
        result = gdb._continue_until_bp(int(regs[31], 16) & 0xFFFFFFFF, proc=ares.proc)
        if gdb.cmd("G" + saved) != "OK":
            raise RuntimeError("Ares refused register restore")
        return result["v0"] & 0xFFFFFFFF

    def inventory(item: int) -> int:
        raw = gdb.read_mem(meta.equipment_inventory_addr, meta.equipment_inventory_capacity * 4)
        return sum(owned for code, _, owned in struct.iter_unpack(">HBB", raw) if code == item)

    state, flags = addr(0x801F0DE0), addr(0x801F365D)
    selector, icon = addr(0x801F36A2), addr(0x801EB28C)
    timer = addr(0x801E7D60)
    assert gdb.read_u8(ADDR_ACTIVE_SCENARIO_KEY) == 2
    # Stage 2 has a multi-page site overview before the first idle map frame.
    for _ in range(42):
        if gdb.read_u32(state) == 0:
            break
        gdb.press_buttons(BTN_A, hold_frames=3, release_frames=18, proc=ares.proc)
    rewards = struct.unpack(">16H", gdb.read_mem(addr(0x801F0FE4), 32))
    assert 0x8071 in rewards, f"Stage 2 treasure 0x8071 absent: {rewards}"
    index = rewards.index(0x8071)
    event = gdb.read_u8(addr(0x801F1024) + index)
    event_addr, mask = 0x80196A38 + event // 8, 1 << (event % 8)
    before = inventory(113)
    event_before = gdb.read_u8(event_addr)
    assert not event_before & mask and before < 99, "Treasure already collected or inventory full"
    assert gdb.read_u32(state) == 0 and not gdb.read_u32(icon), (
        f"Stage controls not idle: state={gdb.read_u32(state):#x}, flags={gdb.read_u8(flags):#x}, "
        f"icon={gdb.read_u32(icon):#x}, request={gdb.read_u32(state+28):#x}"
    )
    unit = gdb.read_u32(meta.map_unit_ptrs_addr)
    assert 0x80000000 <= unit < 0x80400000 and gdb.read_u8(unit + 4) == 0, f"Invalid squad 0 {unit:#x}"
    pending = gdb.read_u32(unit + 0x78)
    assert not pending and not gdb.read_u32(state + 0x1C), "Pending map request"
    report = {"treasureIndex": index, "event": event, "before": before, "allocatorBefore": inspect_arenas(gdb, meta)}
    # The native pending-request dispatcher consumes bit 22 and starts camera action 0x2D.
    gdb.write_u8(0x800E9C16, 2)
    gdb.write_u32(unit + 0x7C, index)
    gdb.write_u32(unit + 0x78, 0x400000)
    gdb.wait_until(lambda g: g.read_u32(state) == 0x1E and g.read_u8(flags) & 4,
                   timeout_s=10, poll_s=0.04, desc="Mylesia deferred reward", proc=ares.proc)
    assert gdb.read_u32(addr(0x801F0CA4)) == 0x2D and not gdb.read_u32(unit + 0x78) & 0x400000
    assert gdb.read_u16(selector) == 0x8071 and not gdb.read_u32(icon)
    assert gdb.read_u8(event_addr) == event_before | mask and inventory(113) == before + 1
    gdb.advance_frames(8, proc=ares.proc)
    assert gdb.read_u8(flags) & 12 == 12, "Deferred dialog did not open"
    # A fresh mission has fewer live resources than the suspended Mylesia game.
    # Hold the excess in native allocations until the panel closes.
    reservations = []
    pressure = inspect_arenas(gdb, meta)
    while pressure["arenas"][0]["largestRawBlock"] > 79248:
        largest = pressure["arenas"][0]["largestRawBlock"]
        keep = 79248 if not reservations else 0x4000
        ptr = arena_call(0x80071C04, largest - keep - 0x20)  # resource_alloc_tree_scan
        assert 0x80243DB0 <= ptr < gdb.read_u32(meta.arena0_end_addr)
        reservations.append(ptr)
        pressure = inspect_arenas(gdb, meta)
        assert len(reservations) <= 16
    assert pressure["arenaMode"] == 3 and pressure["arenas"][0]["largestRawBlock"] == 79248, pressure
    report["allocatorDeferred"] = pressure
    for _ in range(20):
        if gdb.read_u32(icon):
            break
        gdb.press_buttons(BTN_A, hold_frames=2, release_frames=5, proc=ares.proc)
    gdb.wait_until(lambda g: g.read_u8(timer) == 15, timeout_s=6, poll_s=0.05,
                   desc="Mylesia item input wait", proc=ares.proc)
    pointer = gdb.read_u32(icon)
    assert gdb.read_u32(state) == 0x1E and gdb.read_u16(addr(0x801F0B50)) == 0x8071
    assert 0x80000000 <= pointer <= 0x80400000 - 0x300 and not pointer & 15
    assert gdb.read_u32(pointer - 12) == 0x300 and gdb.read_u32(pointer - 28), "Invalid live icon block"
    digest = hashlib.sha256(gdb.read_mem(pointer, 0x300)).hexdigest()
    if meta.fixture == "gwc":
        assert digest == "d5854482dcad903f2c76d311e4025214be14e1d4bd6f68c782c76af434fa23f0", digest
    report.update(iconSha256=digest, allocatorOpen=inspect_arenas(gdb, meta))
    _maybe_save_ppm(capture_dir, "mylesia_reward.ppm", gdb.capture_vi_framebuffer())
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=4, proc=ares.proc)
    gdb.wait_until(lambda g: g.read_u32(state) == 0 and not g.read_u32(icon), timeout_s=6,
                   desc="Mylesia panel release", proc=ares.proc)
    assert not gdb.read_u32(addr(0x801EB288)) and not gdb.read_u8(timer)
    gdb.halt_at_frame_sync(proc=ares.proc)
    assert gdb.read_mem(pointer - 0x20, 8) == bytes(8), "Reward icon still linked in the arena"
    report["allocatorClosed"] = inspect_arenas(gdb, meta)
    for ptr in reversed(reservations):
        arena_call(0x800712C4, ptr)  # resource_free
    gdb.advance_frames(10, proc=ares.proc)
    gdb.press_buttons(BTN_R, hold_frames=3, release_frames=20, proc=ares.proc)
    assert gdb.read_u32(state) != 0, "Command menu did not open"
    gdb.press_buttons(BTN_B, hold_frames=3, release_frames=25, proc=ares.proc)
    assert gdb.read_u32(state) == 0 and gdb.read_u16(ADDR_CURRENT_STATE) == 3
    assert inventory(113) == before + 1 and gdb.read_u8(event_addr) & mask
    return dict(report, after=before + 1, iconFreed=True, secondInteraction=True)


def _validate_live_map_units(gdb: GdbClient, meta: RomMetadata, label: str) -> int:
    """Validate live MapUnit objects through g_map_unit_ptrs (not the suspend-save backup)."""
    ptrs_raw = gdb.read_mem(meta.map_unit_ptrs_addr, 50 * 4)
    seen: set[int] = set()
    finite_units = 0
    for slot_idx in range(50):
        uptr = struct.unpack_from(">I", ptrs_raw, slot_idx * 4)[0]
        if not (0x80180000 <= uptr < 0x80800000) or uptr in seen:
            continue
        seen.add(uptr)
        hdr = gdb.read_mem(uptr, 0x14)
        flags = struct.unpack_from(">I", hdr, 0x00)[0]
        if (flags & 1) == 0:
            continue
        x, y, z = struct.unpack_from(">fff", hdr, 0x08)
        assert math.isfinite(x) and math.isfinite(y) and math.isfinite(z), (
            f"{label} MapUnit slot {slot_idx} ({uptr:#010x}) has non-finite coords ({x},{y},{z})"
        )
        assert abs(x) < 1e6 and abs(y) < 1e6 and abs(z) < 1e6, (
            f"{label} MapUnit slot {slot_idx} ({uptr:#010x}) coords out of range ({x},{y},{z})"
        )
        finite_units += 1
    assert finite_units > 0, (
        f"{label}: expected > 0 live active MapUnits via g_map_unit_ptrs ({meta.map_unit_ptrs_addr:#010x}), saw 0"
    )
    return finite_units


def suite_stage_maps(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    scenario_keys: list[int],
    capture_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Suite 3: Multi-scenario Stage Map loading, unit pool sanity, and Day/Night lighting."""
    t0 = time.monotonic()
    results: list[dict] = []

    for key in scenario_keys:
        def setup_stage(g: GdbClient, k: int = key) -> None:
            # Hotloading directly between stages skips Stage Victory cleanup, so clear
            # retail scenario enemy tables between fresh stage loads (matching normal exit).
            if not meta.capacity_base:
                g.write_mem(0x801953F0, bytes(0x16C))
                g.write_mem(0x80195560, bytes(0x1450))
                g.write_mem(0x801974DE, bytes(0x1F4))
            g.write_u8(ADDR_REQ_SCENARIO_A, k)
            g.write_u8(ADDR_REQ_SCENARIO_B, k)
            g.write_u8(ADDR_STAGE_RESUME_FLAG, 0)
            g.write_u8(ADDR_MENU_MODE_FLAG, 0)

        hotload_state(gdb, ares.proc, 3, pre_setup=setup_stage)
        gdb.wait_until(
            lambda g, k=key: g.read_u16(ADDR_CURRENT_STATE) == 3 and g.read_u8(ADDR_ACTIVE_SCENARIO_KEY) == k,
            timeout_s=20.0,
            poll_s=0.25,
            desc=f"Stage Map key={key}",
            proc=ares.proc,
        )
        gdb.advance_frames(35, proc=ares.proc)
        # Dismiss the opening mission-objective dialog cleanly.
        gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)
        gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)

        # On the first scenario, clear the full 153-frame "START!" banner + controls help,
        # seed fatigue tiers (75/85/95), and open BTN_R -> Command Menu -> Unit List -> Squad Member Panel
        # to directly exercise ovl_07/ovl_09, loader_00188b60, fatigueTierHud, and squadMenuAlignment.
        menu_probe_res = None
        day_night_werewolf_ok = None
        mylesia = key == 2 and meta.fixture == "gwc"
        reward = None
        if key == scenario_keys[0] or mylesia:
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=65, proc=ares.proc)
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=25, proc=ares.proc)
            gdb.advance_frames(175, proc=ares.proc)
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)

            if mylesia:
                reward = probe_mylesia(ares, gdb, meta, capture_dir)

        if key == scenario_keys[0]:
            # Seed fatigue across all three penalty cliffs (75, 85, 95) on Squad 0 members.
            saved_fatigues = [
                gdb.read_u8(ADDR_PLAYER_ROSTER + cid * CHAR56_STRIDE + CHAR56_OFF_FATIGUE)
                for cid in (1, 2, 3)
            ]
            for cid, fat in ((1, 75), (2, 85), (3, 95)):
                gdb.write_u8(ADDR_PLAYER_ROSTER + cid * CHAR56_STRIDE + CHAR56_OFF_FATIGUE, fat)
            gdb.advance_frames(4, proc=ares.proc)
            # Open R Command Menu -> Unit List (A) -> Squad Member Panel (A) -> close (B x3).
            gdb.press_buttons(BTN_R, hold_frames=3, release_frames=20, proc=ares.proc)
            r_menu_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)
            unit_list_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)
            member_panel_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
            assert member_panel_fb["non_black_ratio"] >= 0.12, (
                f"Stage {key} Squad Member Panel FB blank: {member_panel_fb}"
            )
            for _ in range(4):
                gdb.press_buttons(BTN_B, hold_frames=3, release_frames=14, proc=ares.proc)
            for cid, fat in zip((1, 2, 3), saved_fatigues):
                gdb.write_u8(ADDR_PLAYER_ROSTER + cid * CHAR56_STRIDE + CHAR56_OFF_FATIGUE, fat)
            menu_probe_res = {
                "rMenuNonBlack": round(r_menu_fb["non_black_ratio"], 3),
                "unitListNonBlack": round(unit_list_fb["non_black_ratio"], 3),
                "memberPanelNonBlack": round(member_panel_fb["non_black_ratio"], 3),
            }

        # Sample terrain FB at daytime (hour=12), then cycle Night (0) -> Day (12) on first scenario
        # (exercising day_night_transforms with Werewolf cls 42 in Squad 2).
        gdb.write_u16(ADDR_STAGE_CLOCK_HOUR, 12)
        gdb.advance_frames(15, proc=ares.proc)
        raw_day_fb = gdb.capture_vi_framebuffer()
        if key == scenario_keys[0]:
            _maybe_save_ppm(capture_dir, f"stage_{key}_day.ppm", raw_day_fb)
        day_fb = framebuffer_stats(raw_day_fb)
        assert day_fb["non_black_ratio"] >= 0.15, f"Stage {key} terrain FB blank: {day_fb}"

        # Custom Movement Type (>= 8) live Stage Map probe:
        # Exercise func_001094BC / func_0010A128 (D_801EB2F0 detection radius), func_00113C8C
        # (selected-unit detection ring), and stage_map_draw_movement_type with the ROM's
        # highest custom movement type ID (>= 10 hits 0xFFFFFFFF NaN in retail D_801EB2F0!).
        custom_move_ok = None
        if key == scenario_keys[0] and meta.max_movement_type_id >= 8:
            test_kind = meta.max_movement_type_id
            live_slot = -1
            live_unit = 0
            fallback_slot = -1
            fallback_unit = 0
            for slot_idx in range(50):
                uptr = gdb.read_u32(meta.map_unit_ptrs_addr + slot_idx * 4)
                if 0x80180000 <= uptr < 0x80400000:
                    uflags = gdb.read_u32(uptr)
                    if (uflags & 0x19) == 0x19:  # active + visible + player
                        live_slot = slot_idx
                        live_unit = uptr
                        break
                    if fallback_unit == 0 and (uflags & 0x11) == 0x11:  # active + visible enemy
                        fallback_slot = slot_idx
                        fallback_unit = uptr
            if live_unit == 0:
                live_slot, live_unit = fallback_slot, fallback_unit
            assert live_unit != 0, f"Stage {key} found no active MapUnit for custom movement type {test_kind} probe"
            orig_kind = gdb.read_u32(live_unit + 0x70)
            orig_sel = gdb.read_u32(meta.selected_unit_slot_addr)
            gdb.write_u32(live_unit + 0x70, test_kind)
            gdb.write_u32(meta.selected_unit_slot_addr, live_slot)
            fc_before = gdb.read_u32(ADDR_FRAME_COUNTER)
            gdb.advance_frames(45, proc=ares.proc)
            fc_after = gdb.read_u32(ADDR_FRAME_COUNTER)
            main_t_state = gdb.read_u16(0x800BE1C0 + 0x10)
            main_t_cause = gdb.read_u32(0x800BE1C0 + 0x120)
            main_t_exc = (main_t_cause >> 2) & 0x1F
            assert (
                gdb.read_u16(ADDR_CURRENT_STATE) == 3
                and fc_after > fc_before + 10
                and main_t_state != 1
                and main_t_exc == 0
            ), (
                f"Stage {key} crashed/froze with custom movement type {test_kind} "
                f"(state={gdb.read_u16(ADDR_CURRENT_STATE)}, fc={fc_before}->{fc_after}, "
                f"mainThread st={main_t_state} exc={main_t_exc} pc={gdb.read_u32(0x800BE1C0 + 0x11C):#010x})"
            )
            gdb.write_u32(live_unit + 0x70, orig_kind)
            gdb.write_u32(meta.selected_unit_slot_addr, orig_sel)
            custom_move_ok = test_kind

        night_luma = None
        if key == scenario_keys[0]:
            gdb.write_u16(ADDR_STAGE_CLOCK_HOUR, 0)
            gdb.advance_frames(45, proc=ares.proc)
            night_fb = framebuffer_stats(gdb.capture_vi_framebuffer())
            night_luma = round(night_fb["mean_luma"], 1)
            gdb.write_u16(ADDR_STAGE_CLOCK_HOUR, 12)
            gdb.advance_frames(45, proc=ares.proc)
            wolf_cls = gdb.read_u8(ADDR_PLAYER_ROSTER + 13 * CHAR56_STRIDE + CHAR56_OFF_PRIMARY_CLASS)
            assert wolf_cls != 0, "Werewolf class corrupted after Day->Night->Day cycle"
            day_night_werewolf_ok = True

        # Validate live active MapUnit coordinates via g_map_unit_ptrs (not the suspend-save backup).
        finite_units = _validate_live_map_units(gdb, meta, f"Stage {key}")

        results.append({
            "key": key,
            "dayNonBlack": round(day_fb["non_black_ratio"], 3),
            "dayLuma": round(day_fb["mean_luma"], 1),
            "nightLuma": night_luma,
            "activeUnits": finite_units,
            "menuProbe": menu_probe_res,
            "mylesia": reward,
            "dayNightWerewolfOk": day_night_werewolf_ok,
            "customMovementTypeOk": custom_move_ok,
        })

        # Return cleanly to State 5 via State 2 (which runs boot_scene_get_state_2() ->
        # resource_arena_init(), matching real OB64 gameplay where exiting a stage always
        # passes through a cutscene arena reset before returning to the World Map).
        # Clear g_command_resource_root (0x800A8740, matching early_boot_resource_loader.c:167
        # func_00009780) right before State 2 wipes Arena 0 so bypassed Stage Map pinned archive
        # BST nodes never dangle into wiped Arena 0 across multi-stage runs.
        def setup_reset_scene(g: GdbClient) -> None:
            g.write_u32(ADDR_CMD_RESOURCE_ROOT, 0)
            g.write_u16(ADDR_SCENE_REQUEST, 1)
            g.write_u16(ADDR_SCENE_PARAM, 0)
        hotload_state(gdb, ares.proc, 2, pre_setup=setup_reset_scene)
        gdb.wait_until(lambda g: g.read_u16(ADDR_CURRENT_STATE) in (2, 13), timeout_s=12.0, desc="Reset arena via State 2", proc=ares.proc)
        gdb.write_u32(ADDR_CMD_RESOURCE_ROOT, 0)
        gdb.advance_frames(4, proc=ares.proc)
        hotload_state(gdb, ares.proc, 5)
        gdb.wait_until(lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5, timeout_s=12.0, desc="Return to State 5", proc=ares.proc)
        gdb.advance_frames(10, proc=ares.proc)

    return {"ok": True, "elapsed_s": round(time.monotonic() - t0, 2), "scenarios": results}


def suite_suspend_save_resume(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    scenario_key: int = 1,
) -> dict:
    """Suite 3B: Live Stage Map Slot 15 Suspend Save (R -> Suspend -> Title) & Load Menu Resume."""
    t0 = time.monotonic()
    marker_hour = 15

    def setup_stage(g: GdbClient) -> None:
        if not meta.capacity_base:
            g.write_mem(0x801953F0, bytes(0x16C))
            g.write_mem(0x80195560, bytes(0x1450))
            g.write_mem(0x801974DE, bytes(0x1F4))
        g.write_u8(ADDR_REQ_SCENARIO_A, scenario_key)
        g.write_u8(ADDR_REQ_SCENARIO_B, scenario_key)
        g.write_u8(ADDR_STAGE_RESUME_FLAG, 0)
        g.write_u8(ADDR_MENU_MODE_FLAG, 0)

    # 1. Enter Stage Map State 3 and clear the opening site-overview briefing:
    #    Enemy HQ (case 2) -> camera pan -> Player HQ (case 4) -> 153-frame "START" fade (cases 7..9)
    #    -> optional first-stage Controls Help panel (state 47).
    hotload_state(gdb, ares.proc, 3, pre_setup=setup_stage)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 3
        and g.read_u8(ADDR_ACTIVE_SCENARIO_KEY) == scenario_key,
        timeout_s=20.0,
        poll_s=0.2,
        desc=f"Suspend probe: Stage Map key={scenario_key}",
        proc=ares.proc,
    )
    gdb.advance_frames(45, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=25, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=65, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=25, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=25, proc=ares.proc)
    # Wait for the 153-frame opening "START!" fade (cases 7->8->9) to finish.
    gdb.advance_frames(175, proc=ares.proc)
    # Dismiss optional state-47 first-stage Controls Help panel (panel 0x100).
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)

    # 2. Set distinctive clock hour (15 = 3:00 PM) and trigger native Suspend Save via real UI inputs:
    #    R opens Stage Map main menu (D_801F0DE0=3) -> LEFT x1 wraps to entry 6 (Suspend Save, always
    #    the last menu entry before terminator 40 regardless of Pedra) -> A opens confirmation dialog -> A confirms Yes.
    #    Retry up to 3 times in case a scenario has an extra opening briefing card.
    reached_title = False
    for _attempt in range(3):
        gdb.write_u16(ADDR_STAGE_CLOCK_HOUR, marker_hour)
        gdb.write_u8(ADDR_STAGE_CLOCK_MINUTE, 0)
        gdb.write_u8(ADDR_STAGE_CLOCK_SUBTICK, 0)
        gdb.advance_frames(6, proc=ares.proc)
        gdb.press_buttons(BTN_R, hold_frames=3, release_frames=24, proc=ares.proc)
        gdb.press_buttons(BTN_LEFT, hold_frames=2, release_frames=10, proc=ares.proc)
        gdb.press_buttons(BTN_A, hold_frames=3, release_frames=30, proc=ares.proc)
        gdb.press_buttons(BTN_A, hold_frames=3, release_frames=20, proc=ares.proc)
        try:
            gdb.wait_until(
                lambda g: g.read_u16(ADDR_CURRENT_STATE) in (9, 10, 4),
                timeout_s=8.0,
                poll_s=0.2,
                desc="Boot/Title reboot (State 9/10/4) after Stage Map Suspend Save",
                proc=ares.proc,
            )
            reached_title = True
            break
        except HangError:
            gdb.advance_frames(60, proc=ares.proc)
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=25, proc=ares.proc)
            gdb.press_buttons(BTN_B, hold_frames=3, release_frames=25, proc=ares.proc)

    assert reached_title, (
        f"Stage Map Suspend Save did not exit to Boot/Title (State 9/10/4) "
        f"(state={gdb.read_u16(ADDR_CURRENT_STATE)}, fc={gdb.read_u32(ADDR_FRAME_COUNTER)})"
    )
    gdb.advance_frames(10, proc=ares.proc)

    # 3. Enter Load Menu (State 18) and confirm Slot 15 is auto-selected (A enters confirmation phase 7).
    hotload_state(gdb, ares.proc, 18)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 18 and g.read_u32(ADDR_QUEST_PHASE) == 4,
        timeout_s=15.0,
        poll_s=0.2,
        desc="Load Menu ready after Suspend Save (State 18, phase 4)",
        proc=ares.proc,
    )
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=12, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 18 and g.read_u32(ADDR_QUEST_PHASE) == 7,
        timeout_s=8.0,
        poll_s=0.15,
        desc="Slot 15 auto-selected confirmation prompt (State 18, phase 7)",
        proc=ares.proc,
    )
    # Confirm "Yes" to resume Slot 15 -> boot_resource_probe_dispatch_apply(15) + finalize(15) -> State 3.
    gdb.advance_frames(12, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=15, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 3,
        timeout_s=25.0,
        poll_s=0.25,
        desc="Stage Map (State 3) resumed from Slot 15",
        proc=ares.proc,
    )
    gdb.advance_frames(35, proc=ares.proc)

    # 4. Assert resumed stage key, restored marker hour, rendered FB, and finite MapUnit coordinates.
    resumed_key = gdb.read_u8(ADDR_ACTIVE_SCENARIO_KEY)
    resumed_hour = gdb.read_u16(ADDR_STAGE_CLOCK_HOUR)
    assert resumed_key == scenario_key, (
        f"Resumed scenario key={resumed_key} != expected {scenario_key}"
    )
    assert resumed_hour == marker_hour, (
        f"Resumed stage clock hour={resumed_hour} != suspended marker {marker_hour}"
    )
    fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    for _ in range(3):
        if fb["non_black_ratio"] >= 0.15:
            break
        gdb.advance_frames(35, proc=ares.proc)
        fb = framebuffer_stats(gdb.capture_vi_framebuffer())
    assert fb["non_black_ratio"] >= 0.15, f"Resumed Stage Map FB appears blank: {fb}"

    finite_units = _validate_live_map_units(gdb, meta, f"Resumed Stage {scenario_key}")

    # Cleanly exit resumed Stage Map back to State 5 via State 2 arena reset.
    gdb.write_u32(0x8018FDC0, 0)
    def setup_reset_scene(g: GdbClient) -> None:
        g.write_u32(ADDR_CMD_RESOURCE_ROOT, 0)
        g.write_u16(ADDR_SCENE_REQUEST, 1)
        g.write_u16(ADDR_SCENE_PARAM, 0)
    hotload_state(gdb, ares.proc, 2, pre_setup=setup_reset_scene)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) in (2, 13),
        timeout_s=12.0,
        desc="Reset arena via State 2 after Suspend resume",
        proc=ares.proc,
    )
    gdb.write_u32(ADDR_CMD_RESOURCE_ROOT, 0)
    gdb.advance_frames(4, proc=ares.proc)
    hotload_state(gdb, ares.proc, 5)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
        timeout_s=12.0,
        desc="Return to State 5 after Suspend resume",
        proc=ares.proc,
    )
    gdb.advance_frames(10, proc=ares.proc)

    return {
        "ok": True,
        "elapsed_s": round(time.monotonic() - t0, 2),
        "scenarioKey": resumed_key,
        "restoredHour": resumed_hour,
        "nonBlack": round(fb["non_black_ratio"], 3),
        "activeUnits": finite_units,
    }


def _read_battle_actors(gdb: GdbClient, ctx_addr: int) -> list[dict]:
    """Read all 20 BattleRosterRecord structs from BattleSceneContext."""
    raw = gdb.read_mem(ctx_addr + ROSTER_OFFSET_IN_CTX, ROSTER_COUNT * ROSTER_STRIDE)
    actors: list[dict] = []
    for i in range(ROSTER_COUNT):
        base = i * ROSTER_STRIDE
        if base + ROSTER_STRIDE > len(raw):
            break
        rec = raw[base : base + ROSTER_STRIDE]
        primary_class = struct.unpack_from(">i", rec, OFF_PRIMARY_CLASS)[0]
        if primary_class == 0:
            continue
        child0 = struct.unpack_from(">I", rec, OFF_PRIMARY_CHILD0)[0]
        hp, max_hp = struct.unpack_from(">HH", rec, OFF_HP)
        bflags = struct.unpack_from(">I", rec, OFF_BATTLE_FLAGS)[0]
        actions_used, action_limit = struct.unpack_from(">ii", rec, OFF_ACTIONS_USED)
        member_idx = rec[OFF_MEMBER_INDEX]
        actors.append({
            "slot": i,
            "side": (bflags >> 8) & 1,
            "class_id": primary_class & 0xFF,
            "member_index": member_idx,
            "child0": child0,
            "hp": hp,
            "max_hp": max_hp,
            "battle_flags": bflags,
            "actions_used": actions_used,
            "action_limit": action_limit,
        })
    return actors


def _run_one_battle(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    label: str,
    setup_fn: Callable[[GdbClient], None],
    anim_on: bool = True,
    check_brightness: bool = False,
    check_cleric_heal: bool = False,
    quick: bool = False,
    fail_ppm_dir: Optional[pathlib.Path] = None,
    capture_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Launch a single battle via State 2 (0x8002), monitor stream/actors/brightness, assert invariants."""
    t0 = time.monotonic()
    soff = meta.stream_offsets

    def full_setup(g: GdbClient) -> None:
        g.write_u8(ADDR_BATTLE_ANIM_OPT, 1 if anim_on else 0)
        setup_fn(g)
        g.write_u16(ADDR_SCENE_REQUEST, 0x8000)
        g.write_u16(ADDR_SCENE_PARAM, 0)

    hotload_state(gdb, ares.proc, 2, pre_setup=full_setup)

    # Wait until battle scene context & command stream are initialized and combat enters result_phase >= 1.
    ctx_ptr_addr = meta.battle_ctx_ptr_addr
    stm_ptr_addr = meta.battle_stream_ptr_addr

    def battle_ready(g: GdbClient) -> bool:
        st = g.read_u16(ADDR_CURRENT_STATE)
        if st not in (2, 13):
            return False
        ctx = g.read_u32(ctx_ptr_addr)
        stm = g.read_u32(stm_ptr_addr)
        if not (0x80000000 <= ctx < 0x80800000 and 0x80000000 <= stm < 0x80800000):
            return False
        length = g.read_s32(stm + soff["length"])
        return length > 0

    gdb.wait_until(battle_ready, timeout_s=20.0, poll_s=0.2, desc=f"Battle {label} init", proc=ares.proc)

    ctx = gdb.read_u32(ctx_ptr_addr)
    stm = gdb.read_u32(stm_ptr_addr)
    if meta.zero_smc_high_attack:
        if ares.expansion_pak:
            assert stm == 0x80450000, f"Unexpected Expansion Pak battle stream {stm:#x}"
        else:
            assert stm != ctx + 0x57E0 and 0x80000020 <= stm < 0x80400000
            assert gdb.read_u32(stm - 12) == 0x4070, "Expected aligned 0x4064 battle stream allocation"
    init_length = gdb.read_s32(stm + soff["length"])
    init_actors = _read_battle_actors(gdb, ctx)
    initial_hp = {a["slot"]: a["hp"] for a in init_actors}
    wounded_slots = [a["slot"] for a in init_actors if a["hp"] < a["max_hp"]]
    wounded_sides = {a["side"] for a in init_actors if a["slot"] in wounded_slots}
    cleric_slots = [
        a["slot"]
        for a in init_actors
        if a["class_id"] in (18, 32) and (not wounded_sides or a["side"] in wounded_sides)
    ]

    # Brightness check on an early idle daytime frame (halted deterministically at 0x800729C4).
    brightness_info: dict = {}
    if check_brightness and anim_on:
        # Step a few frames so actors are fully drawn onto the battlefield before spells dim the scene.
        gdb.advance_frames(20, proc=ares.proc)
        dl_cmds = gdb.capture_completed_display_list()
        prims = _scan_sprite_prim_colors(dl_cmds)
        if not prims:
            # Step 15 more frames in case opening fade/banner hadn't drawn actors yet.
            gdb.advance_frames(25, proc=ares.proc)
            dl_cmds = gdb.capture_completed_display_list()
            prims = _scan_sprite_prim_colors(dl_cmds)
        fb = gdb.capture_vi_framebuffer()
        _maybe_save_ppm(capture_dir, f"battle_{label}.ppm", fb)
        fb_st = framebuffer_stats(fb)
        if prims:
            med_r = int(statistics.median(p[0] for p in prims))
            med_g = int(statistics.median(p[1] for p in prims))
            med_b = int(statistics.median(p[2] for p in prims))
        else:
            med_r = med_g = med_b = 0
        brightness_info = {
            "prim_count": len(prims),
            "median_rgb": [med_r, med_g, med_b],
            "fb_non_black": round(fb_st["non_black_ratio"], 3),
            "fb_mean_luma": round(fb_st["mean_luma"], 1),
        }
        if fail_ppm_dir is not None and (len(prims) < 2 or min(med_r, med_g, med_b) < 150):
            write_ppm_rgba5551(fail_ppm_dir / f"battle_{label}_dark.ppm", fb)
        if len(prims) < 2:
            fa_cmds = [(i, hex(w0), hex(w1), hex(dl_cmds[i + 1][0]) if i + 1 < len(dl_cmds) else None)
                       for i, (w0, w1) in enumerate(dl_cmds) if (w0 >> 24) == 0xFA]
            print(
                f"    [diag] DL cmds={len(dl_cmds)} active_idx={gdb.read_u8(0x800A81F0)} "
                f"dl0={gdb.read_u32(ADDR_FRAME_STRUCTS + 0x14):#010x} "
                f"dl1={gdb.read_u32(ADDR_FRAME_STRUCTS + 24 + 0x14):#010x} "
                f"fa_count={len(fa_cmds)} sample_fa={fa_cmds[:8]}",
                flush=True,
            )
        assert len(prims) >= 2, f"Battle {label}: expected >= 2 opaque sprite G_SETPRIMCOLOR cmds, saw {len(prims)}"
        assert min(med_r, med_g, med_b) >= 150, (
            f"Battle {label}: DARKENED SPRITES detected! Median G_SETPRIMCOLOR RGB=({med_r},{med_g},{med_b}) < 150 "
            f"(count={len(prims)}, fb_mean_luma={fb_st['mean_luma']:.1f})"
        )
        assert fb_st["non_black_ratio"] >= 0.15 and fb_st["mean_luma"] >= 15.0, (
            f"Battle {label}: rendered framebuffer appears dark/blank (non_black={fb_st['non_black_ratio']:.3f}, "
            f"mean_luma={fb_st['mean_luma']:.1f})"
        )

    # Monitor command stream to completion, checking bounds, stalled waits, healing, and status corruption.
    max_cursor = 0
    last_cursor = -1
    last_cursor_fc = gdb.read_u32(ADDR_FRAME_COUNTER)
    max_wait_gap_frames = 0
    saw_heal_gain = False
    bad_status_events: list[str] = []
    completed = False
    last_phase = 0
    t_mon = time.monotonic()
    while time.monotonic() - t_mon < 75.0:
        gdb.run_for(0.25, proc=ares.proc)
        st = gdb.read_u16(ADDR_CURRENT_STATE)
        if st not in (2, 13):
            completed = True
            break
        cur_ctx = gdb.read_u32(ctx_ptr_addr)
        cur_stm = gdb.read_u32(stm_ptr_addr)
        if cur_ctx != ctx or cur_stm != stm or cur_ctx == 0 or cur_stm == 0:
            completed = True
            break
        phase = gdb.read_u8(ctx + CTX_OFF_RESULT_PHASE)
        last_phase = phase
        cursor = gdb.read_u32(stm + soff["cursor"])
        length = gdb.read_s32(stm + soff["length"])
        fc = gdb.read_u32(ADDR_FRAME_COUNTER)
        if phase == 1:
            assert 0 <= cursor <= max(length, init_length) + 16, (
                f"Battle {label}: cursor {cursor} out of bounds (length={length})"
            )
            if cursor > max_cursor:
                max_cursor = cursor
            if cursor != last_cursor:
                if last_cursor >= 0:
                    max_wait_gap_frames = max(max_wait_gap_frames, fc - last_cursor_fc)
                last_cursor = cursor
                last_cursor_fc = fc
            elif fc - last_cursor_fc >= 120:
                rem_byte = gdb.read_u8(stm + soff["remaining"])
                f822 = gdb.read_u8(stm + soff["field_822"])
                wlim = gdb.read_u8(stm + soff["wait_limit"])
                if rem_byte > 0 and f822 == 0:
                    raise AssertionError(
                        f"Battle {label}: MISSING-CONTACT STREAM STALL! cursor={cursor}/{length} stuck for "
                        f"{fc - last_cursor_fc} frames with remaining={rem_byte} and field_822=0 (wait_limit={wlim})"
                    )
                if fc - last_cursor_fc > 420:
                    raise AssertionError(
                        f"Battle {label}: STREAM STALL detected! cursor={cursor}/{length} stuck for "
                        f"{fc - last_cursor_fc} frames (remaining={rem_byte}, field_822={f822}, wait_limit={wlim})"
                    )

        if check_cleric_heal:
            cur_actors = _read_battle_actors(gdb, ctx)
            for a in cur_actors:
                slot = a["slot"]
                if slot in wounded_slots and a["hp"] > initial_hp.get(slot, 9999):
                    saw_heal_gain = True
                if slot in cleric_slots and (a["battle_flags"] & BAD_HEAL_STATUS_MASK) != 0:
                    bad_status_events.append(
                        f"Cleric slot {slot} got unexpected status battle_flags={a['battle_flags']:#x}"
                    )
                if slot in wounded_slots and (a["battle_flags"] & BAD_HEAL_STATUS_MASK) != 0:
                    bad_status_events.append(
                        f"Wounded ally slot {slot} got unexpected status battle_flags={a['battle_flags']:#x}"
                    )

        if phase >= 3:
            completed = True
            break

        if quick and max_cursor >= 4 and (not check_cleric_heal or saw_heal_gain) and not bad_status_events:
            cur_actors_q = _read_battle_actors(gdb, ctx)
            if sum(a["actions_used"] for a in cur_actors_q) >= 1:
                completed = True
                break

    # Final actor snapshot before leaving battle.
    final_actors = _read_battle_actors(gdb, ctx) if gdb.read_u32(ctx_ptr_addr) == ctx else []
    total_actions = sum(a["actions_used"] for a in final_actors)
    side0_score = gdb.read_s32(ctx + CTX_OFF_SIDE0_SCORE) if gdb.read_u32(ctx_ptr_addr) == ctx else 0
    side1_score = gdb.read_s32(ctx + CTX_OFF_SIDE1_SCORE) if gdb.read_u32(ctx_ptr_addr) == ctx else 0

    assert completed, (
        f"Battle {label}: did not complete within 75s (phase={last_phase}, max_cursor={max_cursor}/{init_length})"
    )
    assert not bad_status_events, f"Battle {label}: SELF-STATUS / STATUS CORRUPTION: {'; '.join(bad_status_events)}"
    if check_cleric_heal:
        assert wounded_slots and cleric_slots, (
            f"Battle {label}: heal check requires both wounded ally and Cleric on same side "
            f"(wounded={wounded_slots}, clerics={cleric_slots}, actors={[(a['slot'], a['side'], a['class_id'], a['hp'], a['max_hp']) for a in init_actors]})"
        )
        assert saw_heal_gain, (
            f"Battle {label}: Cleric failed to heal wounded ally (wounded_slots={wounded_slots}, "
            f"initial_hp={ {s: initial_hp[s] for s in wounded_slots} }, total_actions={total_actions})"
        )
    min_actions = 1 if quick else 2
    assert total_actions >= min_actions or (side0_score + side1_score) > 0, (
        f"Battle {label}: expected active combat actions, saw total_actions={total_actions}, scores=({side0_score},{side1_score})"
    )

    # Return cleanly to State 5 so battle_scene_teardown runs!
    hotload_state(gdb, ares.proc, 5)
    gdb.wait_until(lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5, timeout_s=12.0, desc="Teardown to State 5", proc=ares.proc)
    gdb.advance_frames(10, proc=ares.proc)

    return {
        "ok": True,
        "label": label,
        "elapsed_s": round(time.monotonic() - t0, 2),
        "streamAddr": hex(stm),
        "initLength": init_length,
        "maxCursor": max_cursor,
        "maxWaitGapFrames": max_wait_gap_frames,
        "totalActions": total_actions,
        "sawHealGain": saw_heal_gain,
        "brightness": brightness_info,
    }


def _run_battle_flee(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    setup_fn: Callable[[GdbClient], None],
) -> dict:
    """Launch a 5v5 battle, grant 2 command charges, trigger Retreat via R->Right->A, assert clean exit."""
    t0 = time.monotonic()
    soff = meta.stream_offsets

    def full_setup(g: GdbClient) -> None:
        g.write_u8(ADDR_BATTLE_ANIM_OPT, 1)
        g.write_u8(ADDR_MENU_MODE_FLAG, 0)
        setup_fn(g)
        g.write_u16(ADDR_SCENE_REQUEST, 0x8000)
        g.write_u16(ADDR_SCENE_PARAM, 0)

    ctx_ptr_addr = meta.battle_ctx_ptr_addr
    stm_ptr_addr = meta.battle_stream_ptr_addr
    hotload_state(gdb, ares.proc, 2, pre_setup=full_setup)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) in (2, 13)
        and 0x80000000 <= g.read_u32(ctx_ptr_addr) < 0x80800000
        and 0x80000000 <= g.read_u32(stm_ptr_addr) < 0x80800000
        and g.read_s32(g.read_u32(stm_ptr_addr) + soff["length"]) > 0,
        timeout_s=20.0,
        poll_s=0.2,
        desc="Battle flee init",
        proc=ares.proc,
    )
    ctx = gdb.read_u32(ctx_ptr_addr)
    gdb.advance_frames(20, proc=ares.proc)
    gdb.write_u32(ctx + CTX_OFF_CHARGES, 2)
    # Open Battle Command Menu (R -> menu_state == 3), move to Retreat (cursor == 1), confirm (A).
    for _ in range(4):
        if gdb.read_u8(ctx + CTX_OFF_MENU_STACK) == 3:
            break
        gdb.press_buttons(BTN_R, hold_frames=4, release_frames=14, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_u8(ctx + CTX_OFF_MENU_STACK) == 3,
        timeout_s=12.0,
        poll_s=0.15,
        desc="Battle command menu open (state 3)",
        proc=ares.proc,
    )
    for _ in range(3):
        if gdb.read_u8(ctx + CTX_OFF_MENU_CURSOR) == 1:
            break
        gdb.press_buttons(BTN_RIGHT, hold_frames=3, release_frames=8, proc=ares.proc)
    assert gdb.read_u8(ctx + CTX_OFF_MENU_CURSOR) == 1, "Battle menu failed to highlight Retreat (1)"
    gdb.press_buttons(BTN_A, hold_frames=4, release_frames=16, proc=ares.proc)
    assert gdb.read_u8(ctx + CTX_OFF_FORCED_RESULT) == 1, "Retreat did not set forced_result_mode == 1"

    # Wait for flee/result sequence to complete cleanly.
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) not in (2, 13)
        or g.read_u32(ctx_ptr_addr) != ctx
        or g.read_u8(ctx + CTX_OFF_RESULT_PHASE) >= 3,
        timeout_s=30.0,
        poll_s=0.25,
        desc="Battle flee completion",
        proc=ares.proc,
    )
    hotload_state(gdb, ares.proc, 5)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
        timeout_s=12.0,
        desc="Teardown to State 5 after Battle Flee",
        proc=ares.proc,
    )
    gdb.advance_frames(10, proc=ares.proc)
    return {"ok": True, "label": "battle_flee", "elapsed_s": round(time.monotonic() - t0, 2)}


def _run_cutscene_battle_handoff(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    setup_fn: Callable[[GdbClient], None],
    selector: int = 14,
) -> dict:
    """Exercise pre-battle cutscene -> 0xD7 handoff -> live battle execution.

    Catches cutscene_init_battle_context() / cutscene_resume_battle_if_state_d7() bugs
    where g_battle_command_stream stays aliased to ctx->field_57E0 and overflows into ovl_10
    when highAttackStreamSplit expands BattleCommandStream.
    """
    t0 = time.monotonic()
    soff = meta.stream_offsets
    ctx_ptr_addr = meta.battle_ctx_ptr_addr
    stm_ptr_addr = meta.battle_stream_ptr_addr

    def full_setup(g: GdbClient) -> None:
        g.write_u8(ADDR_REQ_SCENARIO_A, 1)
        g.write_u8(ADDR_REQ_SCENARIO_B, 1)
        g.write_u8(ADDR_BATTLE_ANIM_OPT, 1)
        g.write_u8(ADDR_MENU_MODE_FLAG, 0)
        setup_fn(g)
        g.write_u16(ADDR_SCENE_REQUEST, selector & 0x0FFF)
        g.write_u16(ADDR_SCENE_PARAM, 0)

    hotload_state(gdb, ares.proc, 2, pre_setup=full_setup)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) in (2, 13),
        timeout_s=15.0,
        poll_s=0.2,
        desc=f"Pre-battle Cutscene {selector} enter",
        proc=ares.proc,
    )

    # Advance Cutscene 14 dialogue + walk-in until 0xD7 hands off to battle (D_8022A980 == 0xFF).
    handed_off = False
    for _ in range(70):
        st = gdb.read_u16(ADDR_CURRENT_STATE)
        assert st in (2, 13), f"Cutscene {selector} exited before battle handoff (state={st})"
        if gdb.read_u8(0x8022A980) == 0xFF:
            ctx = gdb.read_u32(ctx_ptr_addr)
            if 0x80000000 <= ctx < 0x80800000 and gdb.read_u8(ctx + CTX_OFF_RESULT_PHASE) >= 1:
                handed_off = True
                break
        gdb.press_buttons(BTN_A, hold_frames=3, release_frames=10, proc=ares.proc)
        gdb.advance_frames(15, proc=ares.proc)
    assert handed_off, f"Cutscene {selector} failed to hand off to live battle (D_8022A980={gdb.read_u8(0x8022A980):#x})"

    ctx = gdb.read_u32(ctx_ptr_addr)
    stm = gdb.read_u32(stm_ptr_addr)
    assert 0x80000000 <= ctx < 0x80800000, f"Invalid g_battle_scene_context after CS{selector} handoff: {ctx:#x}"
    assert 0x80000000 <= stm < 0x80800000, f"Invalid g_battle_command_stream after CS{selector} handoff: {stm:#x}"
    if meta.zero_smc_high_attack:
        assert stm != ctx + 0x57E0, (
            f"CS{selector} battle handoff left g_battle_command_stream ({stm:#x}) aliased to ctx->field_57E0 "
            f"under highAttackStreamSplit (will overflow into ovl_10!)"
        )

    # Wait for battle_build_command_stream (length > 0) and advance through live combat execution!
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) not in (2, 13)
        or (
            g.read_u32(stm_ptr_addr) == stm
            and g.read_s32(stm + soff["length"]) > 0
        ),
        timeout_s=20.0,
        poll_s=0.2,
        desc=f"CS{selector} handoff battle stream build",
        proc=ares.proc,
    )
    init_len = gdb.read_s32(stm + soff["length"]) if gdb.read_u32(stm_ptr_addr) == stm else 0
    max_cursor = 0
    t_mon = time.monotonic()
    while time.monotonic() - t_mon < 45.0:
        gdb.run_for(0.25, proc=ares.proc)
        if gdb.read_u16(ADDR_CURRENT_STATE) not in (2, 13):
            break
        if gdb.read_u32(ctx_ptr_addr) != ctx or gdb.read_u32(stm_ptr_addr) != stm:
            break
        phase = gdb.read_u8(ctx + CTX_OFF_RESULT_PHASE)
        cur = gdb.read_u32(stm + soff["cursor"])
        if cur > max_cursor:
            max_cursor = cur
        if phase >= 3 or max_cursor >= 16:
            break
    assert init_len > 0 and max_cursor > 0, (
        f"CS{selector} handoff battle failed to execute stream (init_len={init_len}, max_cursor={max_cursor})"
    )

    hotload_state(gdb, ares.proc, 5)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
        timeout_s=12.0,
        desc=f"Teardown to State 5 after CS{selector} battle handoff",
        proc=ares.proc,
    )
    gdb.advance_frames(10, proc=ares.proc)
    return {
        "ok": True,
        "label": f"cutscene{selector}_battle_handoff",
        "elapsed_s": round(time.monotonic() - t0, 2),
        "streamAddr": hex(stm),
        "initLength": init_len,
        "maxCursor": max_cursor,
    }


def suite_battles(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    full_tier: bool = True,
    quick: bool = False,
    sram_meta: Optional[dict] = None,
    fail_ppm_dir: Optional[pathlib.Path] = None,
    capture_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Suite 4: Multi-mode battles (Lab 5v5, Template, Combined Magic, Custom/Status/Multi-Hit, Anim-OFF, Flee)."""
    t0 = time.monotonic()
    # Snapshot player roster, soldier pool, and Squad 2 record so post-battle writeback does not mutate later tests.
    gdb.halt_at_frame_sync(proc=ares.proc)
    saved_roster = gdb.read_mem(ADDR_PLAYER_ROSTER, SIZE_PLAYER_ROSTER)
    saved_soldiers = gdb.read_mem(ADDR_SOLDIER_POOL, SIZE_SOLDIER_POOL)
    saved_squad2 = gdb.read_mem(ADDR_SQUAD_RECORDS + 2 * SQUAD_RECORD_STRIDE, SQUAD_RECORD_STRIDE)

    # Locate our seeded Wounded Fighter (class 2, max_hp 150) in g_player_character_records so
    # we can wound him right before entering battle (State 5 World Map restores full HP on entry).
    wounded_char_idx = -1
    for idx in range(SIZE_PLAYER_ROSTER // CHAR56_STRIDE):
        base = idx * CHAR56_STRIDE
        cls_id = saved_roster[base + CHAR56_OFF_PRIMARY_CLASS]
        max_hp = struct.unpack_from(">H", saved_roster, base + CHAR56_OFF_MAX_HP)[0]
        if cls_id == 2 and max_hp == 150:
            wounded_char_idx = idx
            break

    def write_clash(g: GdbClient, flags: int, terrain: int, hour: int, s0: int, s1: int, tmpl: int) -> None:
        desc = bytearray(28)
        desc[0] = flags & 0xFF
        desc[1] = terrain & 0xFF
        desc[2] = hour & 0xFF
        desc[4] = s0 & 0xFF
        desc[16] = s1 & 0xFF
        g.write_mem(ADDR_BATTLE_CLASH_DESC, bytes(desc))
        g.write_u16(ADDR_BATTLE_TEMPLATE_ID, tmpl & 0xFFFF)

    def setup_lab_with_wounded(g: GdbClient) -> None:
        if meta.fixture == "gwc":
            # GWC Phalanxes use Bash (50% paralysis). Use Knights for the no-status Heal check.
            for member in (6, 7, 8):
                base = ADDR_PLAYER_ROSTER + member * CHAR56_STRIDE
                assert g.read_u8(base + CHAR56_OFF_PRIMARY_CLASS) == 8, "Unexpected GWC defender"
                g.write_u8(base + CHAR56_OFF_PRIMARY_CLASS, 5)
                g.write_u8(base + CHAR56_OFF_SECONDARY_CLASS, 5)
        if wounded_char_idx >= 0:
            g.write_u16(ADDR_PLAYER_ROSTER + wounded_char_idx * CHAR56_STRIDE + CHAR56_OFF_HP, 65)
        write_clash(g, flags=0x00, terrain=1, hour=12, s0=0, s1=1, tmpl=0)

    def setup_combined_magic(g: GdbClient) -> None:
        # Force 100% combined-magic trigger chance (field_0C = 100) and non-1 tactic (+0x17) on Squad 2 (3 Wizards).
        g.write_u8(ADDR_SQUAD_RECORDS + 2 * SQUAD_RECORD_STRIDE + 0x0C, 100)
        g.write_u8(ADDR_SQUAD_RECORDS + 2 * SQUAD_RECORD_STRIDE + 0x17, 0)
        write_clash(g, flags=0x00, terrain=1, hour=12, s0=2, s1=1, tmpl=0)

    special_classes = list((sram_meta or {}).get("specialCombatClasses", []))

    def setup_custom_combat(g: GdbClient) -> None:
        # Assign discovered custom/simultaneous-multi-target/status-primary classes to Squad 0 slots 2..5
        # (preserving Magnus in slot 1) so every modded attack family + expanded class >= 166 executes live!
        for slot_char_id, cls_id in zip((2, 3, 4, 5), special_classes[:4]):
            base = ADDR_PLAYER_ROSTER + slot_char_id * CHAR56_STRIDE
            g.write_u8(base + CHAR56_OFF_PRIMARY_CLASS, cls_id & 0xFF)
            g.write_u8(base + CHAR56_OFF_SECONDARY_CLASS, cls_id & 0xFF)
            g.write_u16(base + CHAR56_OFF_MAX_HP, 220)
            g.write_u16(base + CHAR56_OFF_HP, 220)
        write_clash(g, flags=0x00, terrain=1, hour=12, s0=0, s1=1, tmpl=0)

    def restore_roster() -> None:
        gdb.halt_at_frame_sync(proc=ares.proc)
        gdb.write_mem(ADDR_PLAYER_ROSTER, saved_roster)
        gdb.write_mem(ADDR_SOLDIER_POOL, saved_soldiers)
        gdb.write_mem(ADDR_SQUAD_RECORDS + 2 * SQUAD_RECORD_STRIDE, saved_squad2)

    battles: list[dict] = []
    try:
        # 4A: Controlled 5v5 Lab Battle (Squad 0 w/ Cleric+Wounded vs Squad 1 Tanky Defenders).
        battles.append(
            _run_one_battle(
                ares,
                gdb,
                meta,
                label="lab_5v5_anim_on",
                setup_fn=setup_lab_with_wounded,
                anim_on=True,
                check_brightness=True,
                check_cleric_heal=True,
                quick=quick,
                fail_ppm_dir=fail_ppm_dir,
                capture_dir=capture_dir,
            )
        )
        restore_roster()

        if not quick:
            # 4B: Full 5v5 enemydat Template 1 battle (side1 MUST start at 0; D_80197B60 = 1 bit 15 CLEAR!).
            battles.append(
                _run_one_battle(
                    ares,
                    gdb,
                    meta,
                    label="template_5v5",
                    setup_fn=lambda g: write_clash(g, flags=0x00, terrain=1, hour=12, s0=0, s1=0, tmpl=1),
                    anim_on=True,
                    check_brightness=False,
                    check_cleric_heal=False,
                    fail_ppm_dir=fail_ppm_dir,
                )
            )
            restore_roster()

            # 4C: Custom / Expanded Class / Simultaneous Multi-Target / Status-Primary 5v5 Stress Battle.
            if special_classes or meta.zero_smc_high_attack:
                battles.append(
                    _run_one_battle(
                        ares,
                        gdb,
                        meta,
                        label="custom_combat_5v5",
                        setup_fn=setup_custom_combat,
                        anim_on=True,
                        check_brightness=False,
                        check_cleric_heal=False,
                        fail_ppm_dir=fail_ppm_dir,
                    )
                )
                restore_roster()

            if full_tier:
                # 4D: Combined Magic 5v5 (3 back-row Wizards -> lc_attack_combined).
                battles.append(
                    _run_one_battle(
                        ares,
                        gdb,
                        meta,
                        label="combined_magic_5v5",
                        setup_fn=setup_combined_magic,
                        anim_on=True,
                        check_brightness=False,
                        check_cleric_heal=False,
                        fail_ppm_dir=fail_ppm_dir,
                    )
                )
                restore_roster()

                # 4E: Fast Battle (Animations OFF).
                battles.append(
                    _run_one_battle(
                        ares,
                        gdb,
                        meta,
                        label="lab_5v5_anim_off",
                        setup_fn=lambda g: write_clash(g, flags=0x00, terrain=1, hour=12, s0=0, s1=1, tmpl=0),
                        anim_on=False,
                        check_brightness=False,
                        check_cleric_heal=False,
                        fail_ppm_dir=fail_ppm_dir,
                    )
                )
                restore_roster()

                # 4F: Battle Flee / Retreat (exercises battle_update_flee_sequence.c).
                battles.append(
                    _run_battle_flee(
                        ares,
                        gdb,
                        meta,
                        setup_fn=lambda g: write_clash(g, flags=0x00, terrain=1, hour=12, s0=0, s1=1, tmpl=0),
                    )
                )
                restore_roster()

                # 4G: Pre-battle Cutscene 14 -> 0xD7 battle handoff (exercises cutscene_init_battle_context
                #     + cutscene_resume_battle_if_state_d7 + expanded BattleCommandStream safety).
                battles.append(
                    _run_cutscene_battle_handoff(
                        ares,
                        gdb,
                        meta,
                        setup_fn=lambda g: write_clash(g, flags=0x01, terrain=0x81, hour=23, s0=0, s1=1, tmpl=0),
                        selector=14,
                    )
                )
    finally:
        restore_roster()

    return {"ok": True, "elapsed_s": round(time.monotonic() - t0, 2), "battles": battles}


def suite_cutscenes(
    ares: AresInstance,
    gdb: GdbClient,
    meta: RomMetadata,
    selectors: list[int],
    full_tier: bool = False,
    capture_dir: Optional[pathlib.Path] = None,
) -> dict:
    """Suite 5: Director cutscenes (deep Cutscene 10 past cur=998, full Graduation 542, Room 31, etc.)."""
    t0 = time.monotonic()
    scenes: list[dict] = []
    arena0_end = gdb.read_u32(meta.arena0_end_addr)

    for sel in selectors:
        def setup_scene(g: GdbClient, s: int = sel) -> None:
            if s == 1078:
                # Mission Entry card (0x436) indexes keys[32 + D_801936A7] and increments D_801936AB.
                # World Map can leave D_801936A7 = 0xFF when no stage is selected, so seed Tennea (1).
                g.write_u8(ADDR_REQ_SCENARIO_B, 1)
                g.write_u8(ADDR_MISSION_SEQ_COUNTER, 0)
            g.write_u16(ADDR_SCENE_REQUEST, s & 0x0FFF)
            g.write_u16(ADDR_SCENE_PARAM, 0)

        hotload_state(gdb, ares.proc, 2, pre_setup=setup_scene)
        gdb.wait_until(
            lambda g: g.read_u16(ADDR_CURRENT_STATE) in (2, 13),
            timeout_s=15.0,
            poll_s=0.2,
            desc=f"Cutscene sel={sel}",
            proc=ares.proc,
        )
        # Advance dialogue/oath choices cleanly.
        gdb.advance_frames(45, proc=ares.proc)
        extra_info: dict = {}
        if sel == 10:
            # Tenne Plains briefing: advance dialogue beats until past cur=998 (func_002B3D30
            # 150 KiB framebuffer snapshot & war-room -> Tenne Plains map zoom-in transition)
            # and verify Cutscene stays alive with valid pose directory and contiguous Arena 0.
            def _arena0_largest_free_kib() -> float:
                return round(inspect_arenas(gdb, meta)["arenas"][0]["largestRawBlock"] / 1024.0, 1)

            beats = 0
            max_cur = 0
            pre_998_max_free_kib: Optional[float] = None
            while beats < 75:
                if gdb.read_u16(ADDR_CURRENT_STATE) not in (2, 13):
                    break
                cur = gdb.read_u32(meta.cutscene_script_cursor_addr)
                if cur > max_cur:
                    max_cur = cur
                if 940 <= cur < 998 and pre_998_max_free_kib is None:
                    pre_998_max_free_kib = _arena0_largest_free_kib()
                if cur >= 1030:
                    break
                gdb.press_buttons(BTN_A, hold_frames=3, release_frames=10, proc=ares.proc)
                gdb.advance_frames(15, proc=ares.proc)
                beats += 1
            cur = gdb.read_u32(meta.cutscene_script_cursor_addr)
            if cur > max_cur:
                max_cur = cur
            post_max_free_kib = _arena0_largest_free_kib()
            assert gdb.read_u16(ADDR_CURRENT_STATE) in (2, 13), (
                f"Cutscene 10 exited unexpectedly early at cur={max_cur} "
                f"(state={gdb.read_u16(ADDR_CURRENT_STATE)})"
            )
            assert max_cur >= 1020, (
                f"Cutscene 10 failed to cross cur=998 map zoom-in transition "
                f"(reached cur={max_cur} after {beats} beats)"
            )
            pose_dir = gdb.read_u32(meta.cutscene_pose_dir_addr)
            if pose_dir != 0:
                assert 0x80190000 <= pose_dir < arena0_end, (
                    f"Cutscene 10 g_cutscene_pose_dir {pose_dir:#010x} outside Cutscene Arena [0x80190000..{arena0_end:#010x}]"
                )
            raw_cs10_fb = gdb.capture_vi_framebuffer()
            _maybe_save_ppm(capture_dir, "cutscene_10.ppm", raw_cs10_fb)
            fb = framebuffer_stats(raw_cs10_fb)
            assert fb["non_black_ratio"] >= 0.10, f"Cutscene 10 FB blank after deep advance: {fb}"
            extra_info = {
                "beats": beats,
                "maxCursor": max_cur,
                "poseDir": hex(pose_dir),
                "pre998MaxFreeKiB": pre_998_max_free_kib,
                "postMaxFreeKiB": post_max_free_kib,
            }
        elif sel == 542:
            if full_tier:
                # Full Graduation Oath: step through all questions (supporting expanded 1..12 oaths).
                t_oath = time.monotonic()
                beats = 0
                while time.monotonic() - t_oath < 22.0 and beats < 48:
                    if gdb.read_u16(ADDR_CURRENT_STATE) not in (2, 13):
                        break
                    if beats % 3 == 2:
                        gdb.press_buttons(BTN_DOWN, hold_frames=2, release_frames=6, proc=ares.proc)
                    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=12, proc=ares.proc)
                    beats += 1
                extra_info = {"oathBeats": beats}
            else:
                for _ in range(3):
                    gdb.press_buttons(BTN_A, hold_frames=3, release_frames=12, proc=ares.proc)
                gdb.press_buttons(BTN_DOWN, hold_frames=2, release_frames=6, proc=ares.proc)
                gdb.press_buttons(BTN_A, hold_frames=3, release_frames=12, proc=ares.proc)
            fb = framebuffer_stats(gdb.capture_vi_framebuffer())
        else:
            gdb.press_buttons(BTN_A, hold_frames=3, release_frames=10, proc=ares.proc)
            fb = framebuffer_stats(gdb.capture_vi_framebuffer())
        scenes.append({"selector": sel, "nonBlack": round(fb["non_black_ratio"], 3), **extra_info})

        # Bounce cleanly through State 5 so Director overlays/BSS unload between cutscenes.
        if gdb.read_u16(ADDR_CURRENT_STATE) != 5:
            hotload_state(gdb, ares.proc, 5)
            gdb.wait_until(
                lambda g: g.read_u16(ADDR_CURRENT_STATE) == 5,
                timeout_s=12.0,
                desc="Return to State 5",
                proc=ares.proc,
            )
        gdb.advance_frames(8, proc=ares.proc)

    return {"ok": True, "elapsed_s": round(time.monotonic() - t0, 2), "scenes": scenes}


def suite_chronicle(ares: AresInstance, gdb: GdbClient, meta: RomMetadata) -> dict:
    """Suite 6: State 8 Chronicle (640x480 paired FBs & 4 MiB Arena bounds) + terminal State 16 Music Menu."""
    t0 = time.monotonic()
    hotload_state(gdb, ares.proc, 8)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) == 8,
        timeout_s=15.0,
        poll_s=0.2,
        desc="State 8 Chronicle",
        proc=ares.proc,
    )
    gdb.advance_frames(25, proc=ares.proc)

    fb0 = gdb.read_u32(ADDR_CHRONICLE_FB0)
    fb1 = gdb.read_u32(ADDR_CHRONICLE_FB1)
    alloc_pending = gdb.read_u8(ADDR_FB_ALLOC_PENDING)
    arena0_end = gdb.read_u32(meta.arena0_end_addr)
    assert alloc_pending == 0, f"Chronicle D_800AEE72 pending={alloc_pending} != 0"
    assert 0x80243DB0 <= fb0 and fb0 + 0x96040 <= arena0_end, (
        f"Chronicle FB0 {fb0:#010x} outside Arena 0 [0x80243db0..{arena0_end:#010x}]"
    )
    assert 0x80243DB0 <= fb1 and fb1 + 0x96040 <= arena0_end, (
        f"Chronicle FB1 {fb1:#010x} outside Arena 0 [0x80243db0..{arena0_end:#010x}]"
    )

    # Check all 12 frame struct pointers in D_800A81C0[0..1] are valid non-null RDRAM pointers.
    raw_fs = gdb.read_mem(ADDR_FRAME_STRUCTS, 48)
    ptrs = struct.unpack(">12I", raw_fs)
    for idx, p in enumerate(ptrs):
        assert 0x80000000 <= p < (0x80800000 if ares.expansion_pak else 0x80400000), (
            f"Chronicle D_800A81C0 word[{idx}] invalid ptr {p:#010x}"
        )

    # Exercise menu navigation cleanly, then exit Chronicle natively via B so its own cleanup
    # clears D_800E7A44 and restores 320x240 before entering terminal State 16 (Music Menu).
    gdb.press_buttons(BTN_DOWN, hold_frames=2, release_frames=6, proc=ares.proc)
    gdb.press_buttons(BTN_A, hold_frames=2, release_frames=10, proc=ares.proc)
    for _ in range(5):
        if gdb.read_u16(ADDR_CURRENT_STATE) != 8:
            break
        gdb.press_buttons(BTN_B, hold_frames=3, release_frames=16, proc=ares.proc)
    gdb.wait_until(
        lambda g: g.read_u16(ADDR_CURRENT_STATE) != 8,
        timeout_s=12.0,
        poll_s=0.2,
        desc="Native B-button exit from State 8 Chronicle",
        proc=ares.proc,
    )
    gdb.advance_frames(12, proc=ares.proc)
    music_res = _music_menu_probe(ares, gdb)

    return {
        "ok": True,
        "elapsed_s": round(time.monotonic() - t0, 2),
        "fb0": hex(fb0),
        "fb1": hex(fb1),
        "arena0End": hex(arena0_end),
        "musicMenu": music_res,
    }
