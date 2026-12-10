[Game systems index](game-systems.md)

# Audio, Music, and Attack Sound Cues

Reference for Ogre Battle 64's libmus sequenced-audio engine (`func_0001299c`), attack audio overrides and WAV imports, host auditioning, and current editor boundaries in *Ogre Battle 64* (US Rev 0).

## Retail Audio Architecture (N64 libmus)

Ogre Battle 64 uses the **Software Creations / Nintendo 64 Music Tools `libmus`** sequenced-audio player for both BGM and sequenced sound effects:

- **Per-audio-frame callback:** `func_000126ac` (registered as `ALPlayer.handler` at `RAM 0x800822AC` by `func_0001163c`) runs at **60 ticks/second** and calls `func_0001299c` (`z64 0x0001299C..0x00012EE8`, `RAM 0x8008259C`) whenever an active `0x13C`-byte channel reaches its scheduled note end.
- **45-command sequence decoder (`func_0001299c`):** Dispatches high-bit tokens `0x80..0xAC` via the 45-pointer table at `z64 0x00039CB0..0x00039D64` (`RAM 0x800A98B0`); bytes `< 0x80` encode notes or rests. Low-ROM mapping `RAM = z64 + 0x8006FC00` applies to this resident audio library.
- **Retail ROM sequence banks:**
  - **Sequenced sound effects bank:** `z64 0x004E3140..0x004F0FB0` (request IDs `0..739`).
  - **Songs / BGM bank:** `z64 0x004F0FB0..0x00594280` (63 song blocks).
- **Pose and effect audio triggers:** Combat pose animations emit audio opcodes (`17..20`) that trigger spatial or direct libmus effect requests (`tracePoseAudio` in `editor/native/engine/audio_cues.cpp`). Note that pose/effect ticks use their own update clocks rather than the 60 Hz libmus audio clock.

## Editing Attack Audio in Lordly Caliber

Attack sound customization lives on `AttackVisual::audio` (persisted in the `animationOverrides` domain) and is authored interactively through **Attacks and Effects -> Sound** (`attackAudioEditor` in `--workspace`) or via `domain` / `domain.set` `"animationOverrides"`:

- **Cue timing & native effect swaps (`AttackSound`):**
  - `anchor`: `-1` (effect start) or `0..181` (native spatial cue index, preserving impact-relative timing).
  - `delay`: `0..900` ticks.
  - `cue`: `-1..181`; `request`: `0..739` (native libmus effect bank index; optional `enemyRequest`).
- **Custom WAV sample import (`AttackSound::importWav`):**
  - Format: **32 kHz, mono, signed 16-bit little-endian PCM** (`pcm` payload up to `128,000` bytes = **2.0 seconds** max).
  - Imported audio is stored privately per attack override without altering retail sound/sample banks.
- **Per-part sound editing (`sound_parts.h` / `game/attacks/sound-parts.c`):**
  - Individual notes/voices captured from native libmus channels (`soundPartStateSize = 0x14C`) can be isolated, muted, re-timed (`setSoundPartTime`), or replaced (`replaceSoundPart`) while leaving retail sound banks intact.
  - Export compiles and hooks `game/attacks/sound-parts.c` (`lc_attack_edit_sound_frame`, `lc_attack_edit_sound_flush`, `lc_attack_edit_sound_decode`) automatically when authored attack audio is present.

## Host Auditioning (`sound_preview.cpp`)

- The desktop editor previews both retail libmus requests (`renderSoundPreview`) and authored/imported attack sounds (`renderAuthoredSound`, `renderSoundTimeline`) by running original libmus scheduling and VADPCM decoding (`third_party/vadpcm/codec/decode.c`) into a dry **32 kHz interleaved 16-bit stereo PCM** buffer.

## Current Scope and Limits

- **Supported directly:** Attack sound cue timing, native libmus effect swaps (`0..739`), per-part muting/re-timing/replacement, and <= 2.0 s 32 kHz mono WAV imports on attack overrides.
- **Not yet exposed as structured CLI operations:**
  - Full custom BGM composition, song-bank (`0x004F0FB0..0x00594280`) repacking, and general non-attack UI/map/cutscene SFX replacement.
  - Cutscene music/SFX cue selection is still controlled via cutscene Director commands (see [scene-authoring.md](scene-authoring.md)).
  - Low-level audio engine changes require inspecting `func_0001299c` / `func_000126ac` with `symbol`, `xrefs`, `bytes`, and `patch.put`.

## Modder reference

- **CLI & workspace entry points:** `attacks`, `attack.set`, `effect.check`, `domain` / `domain.set` (`animationOverrides`), `--workspace` (`Attacks and Effects` -> `attackAudioEditor`), `symbol` (`func_0001299c`, `func_000126ac`).
- **Native source & adapters:** `editor/native/engine/attack_audio.h`, `editor/native/engine/audio_cues.h`, `editor/native/engine/sound_parts.h`, `editor/native/engine/sound_preview.h`, `game/attacks/sound-parts.c`.
- **Related guides:** [combat-animations-and-art.md](combat-animations-and-art.md), [scene-authoring.md](scene-authoring.md), [rom-and-overlays.md](rom-and-overlays.md).
