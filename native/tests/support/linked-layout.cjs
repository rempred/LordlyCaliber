'use strict';
const fs = require('node:fs');
const zlib = require('node:zlib');

function readShiftableManifest(rom) {
  const off = 0x27c5c00;
  if (rom.length < off + 96 || rom.subarray(off, off + 8).toString('ascii') !== 'LCBF0001') return null;
  const payloadOffset = rom.readUInt32BE(off + 12);
  const payloadSize = rom.readUInt32BE(off + 16);
  const flags = rom.readUInt32BE(off + 20);
  const raw = rom.subarray(payloadOffset, payloadOffset + payloadSize);
  const jsonBytes = (flags & 1) ? zlib.inflateSync(raw.subarray(4)) : raw;
  return JSON.parse(jsonBytes.toString('utf8'));
}

function parseLayout(input) {
  if (!input) return null;
  const raw = typeof input === 'string' ? JSON.parse(fs.readFileSync(input, 'utf8')) : input;
  const scopes = new Map();
  for (const row of raw.scopes || []) {
    const desc = Buffer.from(row[3], 'hex');
    scopes.set(row[0], {
      id: row[0],
      mode: row[1],
      overlayId: row[2],
      start: desc.readUInt32BE(0),
      reservationEnd: desc.readUInt32BE(4),
      romStart: desc.readUInt32BE(8),
      romEnd: desc.readUInt32BE(12),
      bssStart: desc.readUInt32BE(16),
      bssEnd: desc.readUInt32BE(20),
      textStart: desc.readUInt32BE(24),
      textEnd: desc.readUInt32BE(28),
      dataStart: desc.readUInt32BE(32),
      dataEnd: desc.readUInt32BE(36),
    });
  }
  const byRetail = new Map();
  const byScopeRetail = new Map();
  const byName = new Map();
  for (const row of raw.symbols || []) {
    const scope = row[0], name = row[2], retailVram = row[6] >>> 0, vram = row[7] >>> 0;
    if (name) byName.set(name, vram);
    if (retailVram) {
      byRetail.set(retailVram, vram);
      byScopeRetail.set(scope + ':' + retailVram, vram);
    }
  }
  const overflow = raw.overflow && raw.overflow.romEnd > raw.overflow.romStart ? {
    ramBase: raw.overflow.ramBase >>> 0,
    romStart: raw.overflow.romStart >>> 0,
    romEnd: raw.overflow.romEnd >>> 0,
    bssBase: (raw.overflow.bssBase || 0) >>> 0,
    bssBytes: (raw.overflow.bssBytes || 0) >>> 0,
  } : null;
  return {
    scopes,
    overflow,
    byRetail,
    byScopeRetail,
    byName,
    sym(addr, scopeId) {
      const key = addr >>> 0;
      if (scopeId && byScopeRetail.has(scopeId + ':' + key)) return byScopeRetail.get(scopeId + ':' + key);
      return byRetail.has(key) ? byRetail.get(key) : key;
    },
  };
}

function loadScope(m, rom, parsed, scopeId, fallbackVram, fallbackRomStart, fallbackRomEnd) {
  const s = parsed && parsed.scopes.get(scopeId);
  if (s && s.romEnd > s.romStart) {
    m.load(s.start, rom.subarray(s.romStart, s.romEnd));
    return s;
  }
  m.load(fallbackVram, rom.subarray(fallbackRomStart, fallbackRomEnd));
  return null;
}

function loadOverflow(m, rom, parsed) {
  if (parsed && parsed.overflow) {
    m.load(parsed.overflow.ramBase, rom.subarray(parsed.overflow.romStart, parsed.overflow.romEnd));
    if (parsed.overflow.bssBytes > 0 && parsed.overflow.bssBase) {
      m.load(parsed.overflow.bssBase, Buffer.alloc(parsed.overflow.bssBytes));
    }
    return parsed.overflow.ramBase;
  }
  return 0;
}

function readAttackPlacement(rom) {
  const off = 0x27c5300;
  if (rom.length < off + 96 || rom.subarray(off, off + 8).toString('ascii') !== 'LCATK001') return null;
  const version = rom.readUInt32BE(off + 8);
  const waveA = version >= 2;
  const address = rom.readUInt32BE(off + 16);
  return {
    version,
    waveA,
    romOffset: rom.readUInt32BE(off + 12),
    address,
    size: rom.readUInt32BE(off + 20),
    records: rom.readUInt32BE(off + 28),
    settings: rom.readUInt32BE(off + 32),
    count: rom.readUInt32BE(off + 36),
    code: rom.readUInt32BE(off + 40),
    codeSize: rom.readUInt32BE(off + 44),
    scratch: address + 0x3040,
    captionData: address,
    captionState: waveA ? rom.readUInt32BE(off + 48) : 0,
    strikeState: waveA ? rom.readUInt32BE(off + 52) : 0,
    effectState: waveA ? rom.readUInt32BE(off + 56) : 0,
    audioState: waveA ? rom.readUInt32BE(off + 60) : 0,
    waveAFlags: waveA ? rom.readUInt32BE(off + 64) : 0,
    audioInstallEntry: rom.readUInt32BE(off + 68),
    audioSubmitEntry: waveA ? rom.readUInt32BE(off + 72) : 0,
  };
}

function waveAAttackSymbols(rom, parsed) {
  const p = readAttackPlacement(rom);
  const out = {};
  if (parsed && parsed.byName) {
    for (const [k, v] of parsed.byName.entries()) out[k] = v;
  }
  if (p) {
    out.lc_attack_records = p.records;
    out.lc_attack_settings = p.settings;
    out.lc_attack_scratch = p.scratch;
    out.lc_caption_data = p.captionData;
    if (p.captionState) out.lc_caption_state = p.captionState;
    if (p.strikeState) out.lc_strike_state = p.strikeState;
    if (p.effectState) out.lc_effect_state = p.effectState;
    if (p.audioState) out.lc_audio_state = p.audioState;
    if (p.audioSubmitEntry) out.lc_audio_submit = p.audioSubmitEntry;
  }
  const aliases = {
    lc_attack_visual_impact: 'battle_consume_strike_contact',
    lc_original_visual_impact: 'lc_orig_battle_consume_strike_contact',
    lc_attack_playback: 'func_0021EBBC',
    lc_attack_combined: 'battle_try_resolve_combined_row_attack',
    lc_attack_generic: 'func_0022D14C',
    lc_attack_pedra: 'func_00232458',
    lc_attack_melee: 'battle_actor_resolve_approach_attack',
    lc_attack_ranged: 'func_0022BFF8',
    lc_attack_alternate: 'func_0022C78C',
    lc_attack_targets: 'battle_build_action_target_packet',
    lc_original_targets: 'lc_orig_battle_build_action_target_packet',
    lc_original_anchor: 'lc_orig_battle_select_front_row_first_target_index',
    lc_original_ranged_anchor: 'lc_orig_battle_select_kind_1_target_index',
    lc_original_animation: 'lc_orig_battle_art_get_action_pose_selector',
    lc_attack_single_amount: 'battle_resolve_single_attack_amount',
    lc_original_caption_element: 'lc_orig_attack_get_effective_element',
    lc_original_caption_image: 'lc_orig_battle_scene_get_cached_attack_label',
  };
  for (const [alias, target] of Object.entries(aliases)) {
    if (!out[alias] && out[target]) out[alias] = out[target];
  }
  return out;
}

module.exports = { parseLayout, loadScope, loadOverflow, readAttackPlacement, waveAAttackSymbols, readShiftableManifest };
