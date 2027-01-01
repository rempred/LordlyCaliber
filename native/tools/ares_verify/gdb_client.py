"""Headless Ares v148 launcher and fast GDB stub client for Ogre Battle 64 verification."""

from __future__ import annotations

import os
import pathlib
import shutil
import socket
import struct
import subprocess
import tempfile
import time
from typing import Callable, Optional

# Verified US Rev 0 non-shifted boot addresses (slab:early-boot-linear).
ADDR_OS_MEM_SIZE = 0x80000318
ADDR_CONT_READ_JAL = 0x800729BC  # jal 0x8008A600 (osContGetReadData)
ADDR_CONT_READ_RET = 0x800729C4  # basic-block entry right after osContGetReadData delay slot
ADDR_CONT_RECONCILE_RET = 0x80072614  # basic-block entry right after jal boot_table_mask_reconcile
WORD_CONT_READ_JAL = 0x0C022980
ADDR_FRAME_STRUCTS = 0x800A81C0  # D_800A81C0[2], stride 24, +0x14 = display_list ptr
ADDR_ACTIVE_FB_IDX = 0x800A81F0  # D_800A81F0 (u8: 0 or 1)
ADDR_VANILLA_ARENA0_END = 0x800AEDB4  # D_800AEDB4 primary ArenaRecord.end (when LC05CLAS absent)
ADDR_LC05_ARENA0_END = 0x80187E04  # LC05CLAS directoryAddress + 4 (when LC05CLAS present)
ADDR_CONT_PAD_BUF = 0x800AEE78  # D_800AEE78[4], 6-byte OSContPad entries
ADDR_BOOT_SLOT_STACK = 0x800AEFE0  # D_800AEFE0[8], 8-byte BootSlot entries
ADDR_BOOT_SLOT_DEPTH = 0x800AF020  # D_800AF020 (u8)
ADDR_VI_FB_PTR = 0x800C4BB8  # D_800C4BB8 (u32 current VI framebuffer RDRAM address)
ADDR_BOOT_SLOT_TOP = 0x800C4BBC  # D_800C4BBC (BootSlot*)
ADDR_FRAME_COUNTER = 0x800C4BCC  # D_800C4BCC (u32 monotonic VI retrace / frame counter)
ADDR_STATE_SLOT_STATUS = 0x800C4C26  # g_state_slot_status (u16)
ADDR_CONT_COUNT = 0x800C6D60  # D_800C6D60 (u32 connected controller count)
ADDR_CURRENT_STATE = 0x800E810E  # D_800E810E (u16 current boot state 0..24)

# Hardware RSP MMIO status/PC registers (uncached KSEG1).
ADDR_SP_STATUS = 0xA4040010
ADDR_SP_PC = 0xA4080000

# N64 controller button bitmasks (OSContPad.button).
BTN_A = 0x8000
BTN_B = 0x4000
BTN_Z = 0x2000
BTN_START = 0x1000
BTN_UP = 0x0800
BTN_DOWN = 0x0400
BTN_LEFT = 0x0200
BTN_RIGHT = 0x0100
BTN_L = 0x0020
BTN_R = 0x0010
BTN_C_UP = 0x0008
BTN_C_DOWN = 0x0004
BTN_C_LEFT = 0x0002
BTN_C_RIGHT = 0x0001

# Known big-endian vs 32-bit word-swapped OB64 SRAM magics.
BE_SRAM_MAGICS = (b"QuestOG3", b"LC05OG3!", b"LC07OG3!", b"LC10OG3!", b"LC13OG3!", b"LC06ZSV1")
SWAPPED_SRAM_MAGICS = (b"seuQ3GOt", b"50CL!3GO", b"70CL!3GO", b"01CL!3GO", b"31CL!3GO", b"60CL1VSZ")
SRAM_MAGIC_OFFSETS = (0x14, 0x1864, 0x1884, 0x18C4, 0x1AF4, 0x1CD4, 0x30B4, 0x3994, 0x7BF8, 0x7CB8)


class MipsExceptionError(RuntimeError):
    """Raised when Ares stops on an unexpected MIPS exception (anything other than CpU exc 11)."""

    def __init__(self, exc_code: int, regs: dict, context: str):
        pc = regs.get("pc", 0) & 0xFFFFFFFF
        badv = regs.get("badvaddr", 0) & 0xFFFFFFFF
        super().__init__(
            f"Unexpected MIPS exception ExcCode={exc_code} at PC={pc:#010x} BadVAddr={badv:#010x}\n{context}"
        )
        self.exc_code = exc_code
        self.regs = regs
        self.context = context


class HangError(RuntimeError):
    """Raised when OB64's monotonic frame counter (D_800C4BCC) stops advancing."""


def find_ares_executable(explicit: Optional[str] = None) -> pathlib.Path:
    """Locate ares.exe from explicit arg, LORDLY_ARES_EXE, or local workspace caches."""
    candidates: list[pathlib.Path] = []
    if explicit:
        candidates.append(pathlib.Path(explicit))
    env_val = os.environ.get("LORDLY_ARES_EXE")
    if env_val:
        candidates.append(pathlib.Path(env_val))
    here = pathlib.Path(__file__).resolve()
    # editor/native/tools/ares_verify -> editor/native
    native_root = here.parents[2]
    candidates.extend([
        native_root / ".local" / "ares" / "ares.exe",
        native_root / ".local" / "ares" / "ares-v148" / "ares.exe",
        pathlib.Path(
            r"C:\Users\Joe\.gemini\antigravity\brain\1ee8557f-3e8b-40c7-8c0f-8f5ec3967527"
            r"\scratch\ares\ares-v148\ares.exe"
        ),
    ])
    for path in candidates:
        if path.is_file():
            return path
    which = shutil.which("ares") or shutil.which("ares.exe")
    if which:
        return pathlib.Path(which)
    raise FileNotFoundError(
        "Could not locate ares.exe. Pass --ares <path> or set LORDLY_ARES_EXE."
    )


def normalize_sram_to_big_endian(raw: bytes) -> bytes:
    """Ensure a 32 KiB OB64 SRAM image is in hardware big-endian byte order for Ares .ram."""
    if len(raw) != 0x8000:
        raise ValueError(f"OB64 SRAM must be 32768 bytes (0x8000), got {len(raw)}")
    has_be = any(
        raw[off : off + 8] in BE_SRAM_MAGICS
        for off in SRAM_MAGIC_OFFSETS
        if off + 8 <= len(raw)
    )
    if has_be:
        return raw
    has_swapped = any(
        raw[off : off + 8] in SWAPPED_SRAM_MAGICS
        for off in SRAM_MAGIC_OFFSETS
        if off + 8 <= len(raw)
    )
    if has_swapped:
        out = bytearray(len(raw))
        for i in range(0, len(raw), 4):
            out[i : i + 4] = raw[i : i + 4][::-1]
        return bytes(out)
    # Blank or custom save without recognized magic: return verbatim.
    return raw


def normalize_rom_to_z64(src_rom: pathlib.Path, dst_rom: pathlib.Path) -> pathlib.Path:
    """Copy ROM to worker dir, converting .v64 byte-swapped images to .z64 if needed."""
    data = src_rom.read_bytes()
    if len(data) < 0x1000:
        raise ValueError(f"ROM too small: {src_rom}")
    magic = data[:4]
    if magic == b"\x80\x37\x12\x40":
        dst_rom.write_bytes(data)
    elif magic == b"\x37\x80\x40\x12":
        swapped = bytearray(len(data))
        swapped[0::2] = data[1::2]
        swapped[1::2] = data[0::2]
        dst_rom.write_bytes(swapped)
    elif magic == b"\x40\x12\x37\x80":
        swapped = bytearray(len(data))
        for i in range(0, len(data), 4):
            swapped[i : i + 4] = data[i : i + 4][::-1]
        dst_rom.write_bytes(swapped)
    else:
        raise ValueError(f"Unrecognized N64 ROM header magic {magic.hex()} in {src_rom}")
    return dst_rom


def write_ares_settings(
    path: pathlib.Path,
    saves_dir: pathlib.Path,
    port: int,
    expansion_pak: bool = False,
    force_interpreter: bool = False,
) -> None:
    """Write isolated max-speed headless settings.bml for an Ares v148 worker."""
    saves_str = str(saves_dir).replace("\\", "/")
    if not saves_str.endswith("/"):
        saves_str += "/"
    bml = (
        "Video\n"
        "  Driver: None\n"
        "  Blocking: false\n"
        "  ThreadedRenderer: false\n"
        "Audio\n"
        "  Driver: None\n"
        "  Blocking: false\n"
        "  Dynamic: false\n"
        "  Mute: true\n"
        "Input\n"
        "  Driver: None\n"
        "  Defocus: Allow\n"
        "Boot\n"
        "  Fast: false\n"
        "  Debugger: false\n"
        "  AwaitGDBClient: true\n"
        "  Prefer: NTSC-U\n"
        "General\n"
        "  ShowStatusBar: false\n"
        "  Rewind: false\n"
        "  RunAhead: false\n"
        "  AutoSaveMemory: false\n"
        "  HomebrewMode: false\n"
        f"  ForceInterpreter: {'true' if force_interpreter else 'false'}\n"
        "  NoFilePrompt: true\n"
        "Paths\n"
        "  Saves: \n"
        "DebugServer\n"
        f"  Port: {port}\n"
        "  Enabled: true\n"
        "  UseIPv4: true\n"
        "Nintendo64\n"
        f"  ExpansionPak: {'true' if expansion_pak else 'false'}\n"
        "  Input\n"
        "    Controller.Port.1\n"
        "      Gamepad\n"
        "        A: ;;\n"
    )
    path.write_text(bml, encoding="utf-8")


class GdbClient:
    """Fast RSP GDB client tailored for Ares v148's N64 MIPS64 stub."""

    def __init__(self, host: str = "127.0.0.1", port: int = 9123, timeout: float = 15.0):
        deadline = time.monotonic() + timeout
        last_err: Optional[Exception] = None
        while time.monotonic() < deadline:
            try:
                sock = socket.create_connection((host, port), timeout=2.0)
                sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                sock.settimeout(2.0)
                self.sock = sock
                self.buf = bytearray()
                self.no_ack = False
                self._armed_bps: set[int] = set()
                self._verified_cont_hook = False
                self._last_mem_resp: Optional[str] = None
                self.sock.sendall(b"+")
                # Handshake and enable NoAck mode for 2x throughput.
                self.cmd("?", timeout=5.0)
                self.cmd("qSupported:multiprocess+", timeout=5.0)
                if self.cmd("QStartNoAckMode", timeout=3.0) == "OK":
                    self.no_ack = True
                return
            except Exception as exc:
                last_err = exc
                time.sleep(0.1)
        raise RuntimeError(f"Could not connect to Ares GDB on {host}:{port}: {last_err}")

    def close(self) -> None:
        try:
            self.sock.close()
        except Exception:
            pass

    @staticmethod
    def _checksum(payload: bytes) -> bytes:
        return f"{sum(payload) & 0xFF:02x}".encode("ascii")

    def send_packet(self, payload: str) -> None:
        raw = payload.encode("ascii")
        pkt = b"$" + raw + b"#" + self._checksum(raw)
        self.sock.sendall(pkt)

    def recv_packet(self, timeout: float = 3.0) -> Optional[str]:
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            idx = self.buf.find(b"$")
            if idx >= 0:
                end = self.buf.find(b"#", idx)
                if end >= 0 and len(self.buf) >= end + 3:
                    data = bytes(self.buf[idx + 1 : end])
                    del self.buf[: end + 3]
                    if not self.no_ack:
                        try:
                            self.sock.sendall(b"+")
                        except Exception:
                            pass
                    return data.decode("ascii", errors="replace")
            rem = deadline - time.monotonic()
            if rem <= 0:
                break
            try:
                self.sock.settimeout(min(0.25, rem))
                chunk = self.sock.recv(8192)
                if not chunk:
                    return None
                self.buf.extend(chunk)
            except socket.timeout:
                continue
        return None

    def drain_pending_packets(self) -> None:
        """Consume any stale buffered packets before issuing a synchronous command."""
        self.sock.setblocking(False)
        try:
            while True:
                try:
                    chunk = self.sock.recv(8192)
                    if not chunk:
                        break
                    self.buf.extend(chunk)
                except BlockingIOError:
                    break
        finally:
            self.sock.setblocking(True)
            self.sock.settimeout(2.0)
        while True:
            idx = self.buf.find(b"$")
            if idx < 0:
                self.buf.clear()
                break
            end = self.buf.find(b"#", idx)
            if end < 0 or len(self.buf) < end + 3:
                break
            del self.buf[: end + 3]

    @staticmethod
    def _is_stop_reply(pkt: str) -> bool:
        return (
            len(pkt) >= 3
            and pkt[0] in ("T", "S")
            and all(c in "0123456789abcdefABCDEF" for c in pkt[1:3])
        )

    def cmd(self, payload: str, timeout: float = 5.0) -> Optional[str]:
        self.drain_pending_packets()
        self.send_packet(payload)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            pkt = self.recv_packet(timeout=max(0.1, deadline - time.monotonic()))
            if pkt is None:
                return None
            if payload != "?" and self._is_stop_reply(pkt):
                continue
            return pkt
        return None

    def interrupt(self, timeout: float = 5.0) -> Optional[str]:
        self.sock.sendall(b"\x03")
        pkt = self.recv_packet(timeout=timeout)
        time.sleep(0.01)
        self.drain_pending_packets()
        return pkt

    def read_mem(self, addr: int, size: int, exact: bool = True) -> bytes:
        if size <= 0:
            return b""
        out = bytearray()
        pos = addr & 0xFFFFFFFF
        rem = size
        chunk_max = 2048
        while rem > 0:
            n = min(rem, chunk_max)
            resp = self.cmd(f"m{pos:x},{n:x}", timeout=5.0)
            self._last_mem_resp = resp
            if not resp or (len(resp) == 3 and resp[0] == "E"):
                break
            try:
                part = bytes.fromhex(resp)
            except ValueError:
                break
            if not part:
                break
            out.extend(part)
            pos = (pos + len(part)) & 0xFFFFFFFF
            rem -= len(part)
        if exact and len(out) != size:
            raise RuntimeError(
                f"Short read_mem at {addr:#010x}: got {len(out)}/{size} B (last_resp={self._last_mem_resp!r})"
            )
        return bytes(out)

    def write_mem(self, addr: int, data: bytes) -> None:
        pos = addr & 0xFFFFFFFF
        view = memoryview(data)
        chunk_max = 1024
        off = 0
        while off < len(view):
            part = view[off : off + chunk_max]
            resp = self.cmd(f"M{pos:x},{len(part):x}:{part.tobytes().hex()}", timeout=5.0)
            if resp != "OK":
                raise RuntimeError(f"GDB write_mem failed at {pos:#010x} (len={len(part)}): {resp!r}")
            pos = (pos + len(part)) & 0xFFFFFFFF
            off += len(part)

    def read_u8(self, addr: int) -> int:
        b = self.read_mem(addr, 1)
        if len(b) != 1:
            raise RuntimeError(f"Short read_u8 at {addr:#010x}")
        return b[0]

    def read_u16(self, addr: int) -> int:
        b = self.read_mem(addr, 2)
        if len(b) != 2:
            raise RuntimeError(f"Short read_u16 at {addr:#010x}")
        return struct.unpack(">H", b)[0]

    def read_s16(self, addr: int) -> int:
        b = self.read_mem(addr, 2)
        if len(b) != 2:
            raise RuntimeError(f"Short read_s16 at {addr:#010x}")
        return struct.unpack(">h", b)[0]

    def read_u32(self, addr: int) -> int:
        b = self.read_mem(addr, 4)
        if len(b) != 4:
            raise RuntimeError(
                f"Short read_u32 at {addr:#010x} (got {len(b)} B, last_resp={self._last_mem_resp!r})"
            )
        return struct.unpack(">I", b)[0]

    def read_s32(self, addr: int) -> int:
        b = self.read_mem(addr, 4)
        if len(b) != 4:
            raise RuntimeError(f"Short read_s32 at {addr:#010x}")
        return struct.unpack(">i", b)[0]

    def read_f32(self, addr: int) -> float:
        b = self.read_mem(addr, 4)
        if len(b) != 4:
            raise RuntimeError(f"Short read_f32 at {addr:#010x}")
        return struct.unpack(">f", b)[0]

    def write_u8(self, addr: int, val: int) -> None:
        self.write_mem(addr, bytes([val & 0xFF]))

    def write_u16(self, addr: int, val: int) -> None:
        self.write_mem(addr, struct.pack(">H", val & 0xFFFF))

    def write_u32(self, addr: int, val: int) -> None:
        self.write_mem(addr, struct.pack(">I", val & 0xFFFFFFFF))

    def write_f32(self, addr: int, val: float) -> None:
        self.write_mem(addr, struct.pack(">f", val))

    def read_regs(self) -> dict:
        resp = self.cmd("g", timeout=5.0)
        if not resp or resp.startswith("E"):
            raise RuntimeError(f"GDB read_regs failed: {resp!r}")
        if len(resp) >= 38 * 16:
            regs = [int(resp[i * 16 : (i + 1) * 16], 16) for i in range(38)]
        elif len(resp) >= 38 * 8:
            regs = [int(resp[i * 8 : (i + 1) * 8], 16) for i in range(38)]
        else:
            raise RuntimeError(f"Unexpected GDB register packet length: {len(resp)}")
        return {
            "gprs": regs[:32],
            "v0": regs[2],
            "v1": regs[3],
            "a0": regs[4],
            "a1": regs[5],
            "a2": regs[6],
            "a3": regs[7],
            "gp": regs[28],
            "sp": regs[29],
            "fp": regs[30],
            "ra": regs[31],
            "sr": regs[32],
            "lo": regs[33],
            "hi": regs[34],
            "badvaddr": regs[35],
            "cause": regs[36],
            "pc": regs[37],
        }

    def set_bp(self, addr: int) -> None:
        a = addr & 0xFFFFFFFF
        resp = self.cmd(f"Z0,{a:x},4", timeout=3.0)
        if resp != "OK":
            raise RuntimeError(f"Failed to set breakpoint at {a:#010x}: {resp!r}")
        self._armed_bps.add(a)

    def clear_bp(self, addr: int) -> None:
        a = addr & 0xFFFFFFFF
        resp = self.cmd(f"z0,{a:x},4", timeout=3.0)
        if resp != "OK":
            raise RuntimeError(f"Failed to clear breakpoint at {a:#010x}: {resp!r}")
        self._armed_bps.discard(a)

    def clear_all_bps(self) -> None:
        for a in list(self._armed_bps):
            try:
                self.clear_bp(a)
            except Exception:
                pass

    def format_crash_context(self, regs: dict) -> str:
        pc = regs.get("pc", 0) & 0xFFFFFFFF
        ra = regs.get("ra", 0) & 0xFFFFFFFF
        sp = regs.get("sp", 0) & 0xFFFFFFFF
        sr = regs.get("sr", 0) & 0xFFFFFFFF
        cause = regs.get("cause", 0) & 0xFFFFFFFF
        badv = regs.get("badvaddr", 0) & 0xFFFFFFFF
        lines = [
            f"  PC={pc:#010x} RA={ra:#010x} SP={sp:#010x} SR={sr:#010x} Cause={cause:#010x} (Exc={(cause>>2)&0x1F}) BadV={badv:#010x}"
        ]
        try:
            st = self.read_u16(ADDR_CURRENT_STATE)
            fc = self.read_u32(ADDR_FRAME_COUNTER)
            lines.append(f"  OB64 State={st} FrameCounter={fc}")
        except Exception:
            pass
        gprs = regs.get("gprs", [])
        if gprs:
            names = [
                "zero", "at", "v0", "v1", "a0", "a1", "a2", "a3",
                "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7",
                "s0", "s1", "s2", "s3", "s4", "s5", "s6", "s7",
                "t8", "t9", "k0", "k1", "gp", "sp", "fp", "ra",
            ]
            for row in range(0, 32, 4):
                lines.append(
                    "  " + " ".join(f"{names[i]:>4}={gprs[i] & 0xFFFFFFFF:#010x}" for i in range(row, row + 4))
                )
        for label, addr in (("PC", pc), ("RA", ra)):
            if 0x80000000 <= addr < 0x80800000:
                base = (addr & ~3) - 16
                code = self.read_mem(base, 40)
                if len(code) >= 4:
                    ws = struct.unpack(f">{len(code)//4}I", code[: (len(code) // 4) * 4])
                    lines.append(f"  Code around {label} ({addr:#010x}):")
                    for i, w in enumerate(ws):
                        a = base + i * 4
                        mark = " <--" if a == (addr & ~3) else ""
                        lines.append(f"    {a:#010x}: {w:08x}{mark}")
        if 0x80000000 <= sp < 0x80800000:
            stk = self.read_mem(sp, 160)
            if len(stk) >= 4:
                sws = struct.unpack(f">{len(stk)//4}I", stk[: (len(stk) // 4) * 4])
                ras = [f"{w:#010x}" for w in sws if 0x8006FC00 <= w < 0x80260000 and (w & 3) == 0]
                if ras:
                    lines.append("  Stack code ptrs: " + ", ".join(ras[:12]))
        return "\n".join(lines)

    def hang_diagnostics(self) -> str:
        """Read CP0 + RSP hardware state when a timeout or VI hang triggers."""
        parts: list[str] = []
        try:
            r = self.read_regs()
            pc = r.get("pc", 0) & 0xFFFFFFFF
            ra = r.get("ra", 0) & 0xFFFFFFFF
            sp = r.get("sp", 0) & 0xFFFFFFFF
            cause = r.get("cause", 0) & 0xFFFFFFFF
            exc = (cause >> 2) & 0x1F
            badv = r.get("badvaddr", 0) & 0xFFFFFFFF
            parts.append(
                f"PC={pc:#010x} RA={ra:#010x} SP={sp:#010x} "
                f"Cause={cause:#010x}(Exc={exc}) BadV={badv:#010x}"
            )
        except Exception as exc:
            parts.append(f"regs_err={exc}")
        try:
            st = self.read_u16(ADDR_CURRENT_STATE)
            fc = self.read_u32(ADDR_FRAME_COUNTER)
            parts.append(f"state={st} fc={fc}")
        except Exception as exc:
            parts.append(f"ob64_err={exc}")
        try:
            sp_status = self.read_u32(ADDR_SP_STATUS)
            sp_pc = self.read_u32(ADDR_SP_PC)
            flags = []
            if sp_status & 0x0001:
                flags.append("HALT")
            if sp_status & 0x0002:
                flags.append("BROKE")
            if sp_status & 0x0004:
                flags.append("DMA_BUSY")
            if sp_status & 0x0010:
                flags.append("IO_FULL")
            if sp_status & 0x0080:
                flags.append("YIELD")
            flag_str = "|".join(flags) if flags else "RUNNING"
            parts.append(f"SP_STATUS={sp_status:#010x}({flag_str}) SP_PC={sp_pc:#06x}")
        except Exception as exc:
            parts.append(f"rsp_err={exc}")
        return " | ".join(parts)

    def _check_stop(self, stop_pkt: Optional[str]) -> tuple[str, dict]:
        regs = self.read_regs()
        pc = regs["pc"] & 0xFFFFFFFF
        cause = regs["cause"] & 0xFFFFFFFF
        exc = (cause >> 2) & 0x1F
        if pc in self._armed_bps:
            return ("bp", regs)
        if exc == 11:
            return ("cpu_lazy_fpu", regs)
        # Unexpected MIPS exception.
        raise MipsExceptionError(exc, regs, self.format_crash_context(regs))

    def run_for(self, duration_s: float, proc: Optional[subprocess.Popen] = None) -> dict:
        """Run CPU uncapped for up to duration_s, ignoring lazy CpU (exc 11) and raising on crashes."""
        deadline = time.monotonic() + duration_s
        while True:
            if proc is not None and proc.poll() is not None:
                raise RuntimeError(f"Ares exited prematurely with code {proc.returncode}")
            rem = deadline - time.monotonic()
            if rem <= 0:
                break
            self.send_packet("c")
            stop = self.recv_packet(timeout=rem)
            if stop is None:
                # Normal burst timeout: interrupt and return regs cleanly.
                if proc is not None and proc.poll() is not None:
                    raise RuntimeError(f"Ares exited prematurely with code {proc.returncode}")
                self.interrupt(timeout=5.0)
                if proc is not None and proc.poll() is not None:
                    raise RuntimeError(f"Ares exited prematurely with code {proc.returncode}")
                return self.read_regs()
            kind, regs = self._check_stop(stop)
            if kind == "cpu_lazy_fpu":
                continue
            return regs
        self.interrupt(timeout=5.0)
        return self.read_regs()

    def _verify_cont_hook(self) -> None:
        if self._verified_cont_hook:
            return
        w = self.read_u32(ADDR_CONT_READ_JAL)
        if w != WORD_CONT_READ_JAL:
            raise RuntimeError(
                f"Expected jal osContGetReadData ({WORD_CONT_READ_JAL:#010x}) at "
                f"{ADDR_CONT_READ_JAL:#010x}, found {w:#010x}"
            )
        self._verified_cont_hook = True

    def _continue_until_bp(
        self,
        target_bp: int,
        timeout_s: float = 8.0,
        proc: Optional[subprocess.Popen] = None,
    ) -> dict:
        """Arm a single breakpoint at target_bp, run until hit, and clear it."""
        self.set_bp(target_bp)
        try:
            deadline = time.monotonic() + timeout_s
            while time.monotonic() < deadline:
                if proc is not None and proc.poll() is not None:
                    raise RuntimeError(f"Ares exited prematurely with code {proc.returncode}")
                self.send_packet("c")
                stop = self.recv_packet(timeout=max(0.2, deadline - time.monotonic()))
                if stop is None:
                    self.interrupt(timeout=5.0)
                    raise HangError(
                        f"Timed out waiting for breakpoint at {target_bp:#010x} "
                        f"[{self.hang_diagnostics()}]"
                    )
                kind, regs = self._check_stop(stop)
                if kind == "cpu_lazy_fpu":
                    continue
                if kind == "bp" and (regs["pc"] & 0xFFFFFFFF) == (target_bp & 0xFFFFFFFF):
                    return regs
            raise HangError(
                f"Timed out waiting for breakpoint at {target_bp:#010x} [{self.hang_diagnostics()}]"
            )
        finally:
            self.clear_bp(target_bp)

    def halt_at_frame_sync(
        self,
        timeout_s: float = 8.0,
        proc: Optional[subprocess.Popen] = None,
    ) -> dict:
        """Halt deterministically at 0x800729C4 (post-osContGetReadData, between frames)."""
        self._verify_cont_hook()
        regs = self.read_regs()
        if (regs["pc"] & 0xFFFFFFFF) == ADDR_CONT_READ_RET:
            # Already parked at 0x800729C4: advance to block entry 0x80072614 first.
            self._continue_until_bp(ADDR_CONT_RECONCILE_RET, timeout_s=timeout_s, proc=proc)
        return self._continue_until_bp(ADDR_CONT_READ_RET, timeout_s=timeout_s, proc=proc)

    def advance_frames(
        self,
        n_frames: int,
        button_mask: int = 0,
        stick_x: int = 0,
        stick_y: int = 0,
        timeout_s: float = 15.0,
        proc: Optional[subprocess.Popen] = None,
    ) -> dict:
        """Step exact OB64 main-loop frames, injecting virtual OSContPad bytes when input is non-zero."""
        if n_frames <= 0:
            return self.halt_at_frame_sync(timeout_s=timeout_s, proc=proc)
        if button_mask == 0 and stick_x == 0 and stick_y == 0:
            # Fast uncapped path: run at full Ares speed until VI frame counter advances by n_frames,
            # then park deterministically at 0x800729C4 so display-list capture stays frame-aligned.
            start_fc = self.read_u32(ADDR_FRAME_COUNTER)
            self.wait_until(
                lambda g: g.read_u32(ADDR_FRAME_COUNTER) >= start_fc + n_frames,
                timeout_s=max(timeout_s, 15.0),
                poll_s=0.05,
                desc=f"advance {n_frames} frames",
                proc=proc,
            )
            return self.halt_at_frame_sync(timeout_s=10.0, proc=proc)
        self._verify_cont_hook()
        if self.read_u32(ADDR_CONT_COUNT) < 1:
            self.write_u32(ADDR_CONT_COUNT, 1)
        pad_bytes = struct.pack(">HbbBB", button_mask & 0xFFFF, stick_x, stick_y, 0, 0)
        zero_pad = b"\x00" * 6
        last_regs: dict = {}
        deadline = time.monotonic() + timeout_s
        for step in range(n_frames):
            rem = deadline - time.monotonic()
            if rem <= 0:
                raise HangError(
                    f"Timed out stepping {n_frames} frames (completed {step}) [{self.hang_diagnostics()}]"
                )
            # Alternate two basic-block entry points (0x800729C4 <-> 0x80072614) so Ares's
            # JIT never splits a basic block mid-sequence and always executes a full frame.
            cur_pc = self.read_regs()["pc"] & 0xFFFFFFFF
            if cur_pc == ADDR_CONT_READ_RET:
                self._continue_until_bp(ADDR_CONT_RECONCILE_RET, timeout_s=min(4.0, rem), proc=proc)
                rem = max(0.2, deadline - time.monotonic())
            last_regs = self._continue_until_bp(ADDR_CONT_READ_RET, timeout_s=min(4.0, rem), proc=proc)
            if step + 1 < n_frames:
                self.write_mem(ADDR_CONT_PAD_BUF, pad_bytes)
            else:
                self.write_mem(ADDR_CONT_PAD_BUF, zero_pad)
        return last_regs

    def press_buttons(
        self,
        mask: int,
        hold_frames: int = 3,
        release_frames: int = 4,
        stick_x: int = 0,
        stick_y: int = 0,
        proc: Optional[subprocess.Popen] = None,
    ) -> dict:
        """Inject a clean virtual controller press and release."""
        self.advance_frames(hold_frames + 1, button_mask=mask, stick_x=stick_x, stick_y=stick_y, proc=proc)
        return self.advance_frames(release_frames, button_mask=0, proc=proc)

    def wait_until(
        self,
        predicate: Callable[["GdbClient"], bool],
        timeout_s: float = 25.0,
        poll_s: float = 0.25,
        hang_limit_s: float = 4.0,
        desc: str = "condition",
        proc: Optional[subprocess.Popen] = None,
    ) -> float:
        """Run uncapped in bursts until predicate(self) is True, checking D_800C4BCC heartbeat."""
        t0 = time.monotonic()
        last_fc: Optional[int] = None
        last_fc_change = t0
        while True:
            elapsed = time.monotonic() - t0
            if predicate(self):
                return elapsed
            if elapsed >= timeout_s:
                raise HangError(
                    f"Timed out after {elapsed:.1f}s waiting for {desc} [{self.hang_diagnostics()}]"
                )
            self.run_for(min(poll_s, timeout_s - elapsed), proc=proc)
            fc = self.read_u32(ADDR_FRAME_COUNTER)
            now = time.monotonic()
            if last_fc is None or fc != last_fc:
                last_fc = fc
                last_fc_change = now
            elif now - last_fc_change >= hang_limit_s:
                raise HangError(
                    f"VI frame counter D_800C4BCC hung at {fc} for {now - last_fc_change:.1f}s "
                    f"while waiting for {desc} [{self.hang_diagnostics()}]"
                )

    def capture_completed_display_list(self, max_bytes: int = 131072) -> list[tuple[int, int]]:
        """Read the just-completed frame's RDP display list (must be halted at 0x800729C4)."""
        completed_idx = self.read_u8(ADDR_ACTIVE_FB_IDX) ^ 1
        dl_ptr = self.read_u32(ADDR_FRAME_STRUCTS + completed_idx * 24 + 0x14)
        if not (0x80000000 <= dl_ptr < 0x80800000):
            return []
        cmds: list[tuple[int, int]] = []
        offset = 0
        chunk_bytes = 4096
        while offset < max_bytes:
            raw = self.read_mem(dl_ptr + offset, chunk_bytes, exact=False)
            if len(raw) < 8:
                break
            count = len(raw) // 8
            for i in range(count):
                w0, w1 = struct.unpack_from(">II", raw, i * 8)
                cmds.append((w0, w1))
                if (w0 >> 24) == 0xDF:  # G_ENDDL
                    return cmds
            offset += count * 8
        return cmds

    def capture_vi_framebuffer(self, width: int = 320, height: int = 240) -> bytes:
        """Read active 16-bit RGBA5551 VI framebuffer from RDRAM."""
        fb_ptr = self.read_u32(ADDR_VI_FB_PTR)
        if not (0x80000000 <= fb_ptr < 0x80800000):
            return b""
        return self.read_mem(fb_ptr, width * height * 2)

    def sample_vi_patch(
        self, sx: int, sy: int, half: int = 16, width: int = 320, height: int = 240
    ) -> list[float]:
        """Read a (2*half)x(2*half) RGBA5551 patch around (sx, sy) and return luminance values."""
        fb_ptr = self.read_u32(ADDR_VI_FB_PTR)
        if not (0x80000000 <= fb_ptr < 0x80800000):
            return []
        x0 = max(0, min(width - 1, sx - half))
        x1 = max(x0 + 1, min(width, sx + half))
        y0 = max(0, min(height - 1, sy - half))
        y1 = max(y0 + 1, min(height, sy + half))
        row_px = x1 - x0
        lumas: list[float] = []
        # Read contiguous vertical span in one transfer when small, or per-row.
        span_start = fb_ptr + (y0 * width) * 2
        span_rows = y1 - y0
        raw = self.read_mem(span_start, span_rows * width * 2)
        if len(raw) < span_rows * width * 2:
            return []
        for ry in range(span_rows):
            row_base = (ry * width + x0) * 2
            for rx in range(row_px):
                px = struct.unpack_from(">H", raw, row_base + rx * 2)[0]
                r = ((px >> 11) & 0x1F) * 255.0 / 31.0
                g = ((px >> 6) & 0x1F) * 255.0 / 31.0
                b = ((px >> 1) & 0x1F) * 255.0 / 31.0
                lumas.append(0.299 * r + 0.587 * g + 0.114 * b)
        return lumas


def framebuffer_stats(fb_bytes: bytes, expected_bytes: int = 320 * 240 * 2) -> dict:
    """Compute non-black pixel ratio and mean luminance for an RGBA5551 framebuffer."""
    if len(fb_bytes) < expected_bytes:
        return {"pixels": 0, "non_black_ratio": 0.0, "mean_luma": 0.0}
    total = len(fb_bytes) // 2
    # Sample every 4th pixel for fast (~2ms) whole-frame stats.
    step = 4
    sampled = 0
    non_black = 0
    luma_sum = 0.0
    for off in range(0, len(fb_bytes) - 1, 2 * step):
        px = struct.unpack_from(">H", fb_bytes, off)[0]
        r = ((px >> 11) & 0x1F) * 255.0 / 31.0
        g = ((px >> 6) & 0x1F) * 255.0 / 31.0
        b = ((px >> 1) & 0x1F) * 255.0 / 31.0
        y = 0.299 * r + 0.587 * g + 0.114 * b
        sampled += 1
        luma_sum += y
        if y >= 12.0:
            non_black += 1
    return {
        "pixels": total,
        "non_black_ratio": (non_black / sampled) if sampled else 0.0,
        "mean_luma": (luma_sum / sampled) if sampled else 0.0,
    }


def write_ppm_rgba5551(path: pathlib.Path, fb_bytes: bytes, width: int = 320, height: int = 240) -> None:
    """Save an N64 RGBA5551 framebuffer to a binary P6 PPM image for crash/failure triage."""
    rgb = bytearray(width * height * 3)
    n = min(width * height, len(fb_bytes) // 2)
    for i in range(n):
        px = struct.unpack_from(">H", fb_bytes, i * 2)[0]
        rgb[i * 3] = ((px >> 11) & 0x1F) * 255 // 31
        rgb[i * 3 + 1] = ((px >> 6) & 0x1F) * 255 // 31
        rgb[i * 3 + 2] = ((px >> 1) & 0x1F) * 255 // 31
    header = f"P6\n{width} {height}\n255\n".encode("ascii")
    path.write_bytes(header + bytes(rgb))


class AresInstance:
    """Isolated headless Ares v148 worker with private settings, saves dir, and GDB port."""

    def __init__(
        self,
        rom_path: pathlib.Path,
        ares_exe: pathlib.Path,
        port: int = 9123,
        expansion_pak: bool = False,
        force_interpreter: bool = False,
        sram_bytes: Optional[bytes] = None,
        work_dir: Optional[pathlib.Path] = None,
    ):
        self.rom_path = rom_path.resolve()
        self.ares_exe = ares_exe.resolve()
        self.port = port
        self.expansion_pak = expansion_pak
        self.force_interpreter = force_interpreter
        self.sram_bytes = normalize_sram_to_big_endian(sram_bytes) if sram_bytes else None
        self._explicit_work_dir = work_dir
        self._tmp_ctx: Optional[tempfile.TemporaryDirectory] = None
        self.work_dir: Optional[pathlib.Path] = None
        self.saves_dir: Optional[pathlib.Path] = None
        self.staged_rom: Optional[pathlib.Path] = None
        self.proc: Optional[subprocess.Popen] = None
        self.gdb: Optional[GdbClient] = None
        self._log_file = None

    def __enter__(self) -> tuple["AresInstance", GdbClient]:
        if self._explicit_work_dir:
            self.work_dir = self._explicit_work_dir.resolve()
            self.work_dir.mkdir(parents=True, exist_ok=True)
        else:
            self._tmp_ctx = tempfile.TemporaryDirectory(prefix=f"lc_ares_{self.port}_")
            self.work_dir = pathlib.Path(self._tmp_ctx.name)
        self.saves_dir = self.work_dir / "saves"
        self.saves_dir.mkdir(parents=True, exist_ok=True)
        self.staged_rom = normalize_rom_to_z64(self.rom_path, self.work_dir / "target.z64")
        if self.sram_bytes is not None:
            # Ares looks for <Paths/Saves>/<rom_stem>.ram and/or alongside ROM.
            (self.saves_dir / "target.ram").write_bytes(self.sram_bytes)
            (self.work_dir / "target.ram").write_bytes(self.sram_bytes)
        settings_bml = self.work_dir / "settings.bml"
        write_ares_settings(
            settings_bml,
            self.saves_dir,
            port=self.port,
            expansion_pak=self.expansion_pak,
            force_interpreter=self.force_interpreter,
        )
        args = [
            str(self.ares_exe),
            "--settings-file",
            str(settings_bml),
            "--no-file-prompt",
            "--system",
            "Nintendo 64",
            str(self.staged_rom),
        ]
        startupinfo = None
        if os.name == "nt":
            startupinfo = subprocess.STARTUPINFO()
            startupinfo.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            startupinfo.wShowWindow = 0  # SW_HIDE
        self._log_file = open(self.work_dir / "ares_stdio.log", "wb")
        self.proc = subprocess.Popen(
            args,
            cwd=str(self.ares_exe.parent),
            startupinfo=startupinfo,
            stdout=self._log_file,
            stderr=subprocess.STDOUT,
        )
        try:
            self.gdb = GdbClient(port=self.port, timeout=20.0)
        except Exception:
            self._cleanup()
            raise
        return self, self.gdb

    def _cleanup(self) -> None:
        if self.gdb is not None:
            self.gdb.close()
            self.gdb = None
        if self.proc is not None:
            try:
                self.proc.terminate()
                self.proc.wait(timeout=3.0)
            except Exception:
                try:
                    self.proc.kill()
                    self.proc.wait(timeout=2.0)
                except Exception:
                    pass
            self.proc = None
        if self._log_file is not None:
            try:
                self._log_file.close()
            except Exception:
                pass
            self._log_file = None
        if self._tmp_ctx is not None:
            try:
                self._tmp_ctx.cleanup()
            except Exception:
                pass
            self._tmp_ctx = None

    def __exit__(self, exc_type, exc, tb) -> None:
        self._cleanup()
