#include "engine/midi_to_libmus.h"
#include "engine/rom.h"
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace lordly {
namespace {

struct MidiNote {
    int startTick = 0;
    int endTick = 0;
    int midiChannel = 0;
    int key = 60;
    int velocity = 100;
    int program = 0;
    int pan = 64;
    int volume = 100;
};

struct TempoChange {
    int tick = 0;
    int bpm = 120;
};

struct ParsedMidi {
    int ppqn = 480;
    int maxTick = 0;
    int loopMarkerTick = -1;
    QVector<MidiNote> notes;
    QVector<TempoChange> tempos;
    QMap<int, int> firstProgram;
    QMap<int, int> noteCounts;
};

QString gmProgramName(int prog, bool percussion) {
    if (percussion) return "Percussion Kit";
    if (prog < 8) return "Piano";
    if (prog < 16) return "Chromatic Percussion";
    if (prog < 24) return "Organ";
    if (prog < 32) return "Guitar / Lute";
    if (prog < 40) return "Bass";
    if (prog < 48) return "Strings";
    if (prog < 56) return "Ensemble / Choir";
    if (prog < 64) return "Brass";
    if (prog < 72) return "Reed";
    if (prog < 80) return "Flute / Pipe";
    if (prog < 88) return "Synth Lead";
    if (prog < 96) return "Synth Pad";
    if (prog < 104) return "Synth FX";
    if (prog < 112) return "Ethnic";
    if (prog < 120) return "Percussive";
    return "Sound FX";
}

quint32 readVarLen(const QByteArray &b, qsizetype &pos, qsizetype end) {
    quint32 val = 0;
    for (int i = 0; i < 4 && pos < end; ++i) {
        const quint8 c = quint8(b.at(pos++));
        val = (val << 7) | (c & 0x7FU);
        if ((c & 0x80U) == 0)
            break;
    }
    return val;
}

ParsedMidi parseSmf(const QByteArray &b) {
    if (b.size() < 14 || b.mid(0, 4) != "MThd")
        throw Error("Unsupported MIDI file: missing MThd header");
    const quint32 hdrLen = qFromBigEndian<quint32>(b.constData() + 4);
    const quint16 fmt = qFromBigEndian<quint16>(b.constData() + 8);
    const quint16 numTracks = qFromBigEndian<quint16>(b.constData() + 10);
    const quint16 division = qFromBigEndian<quint16>(b.constData() + 12);
    if (fmt > 1 || numTracks == 0 || (division & 0x8000U) != 0 || division == 0)
        throw Error("Unsupported MIDI format: expected Format 0 or 1 with ticks-per-quarter-note timing");

    ParsedMidi out;
    out.ppqn = int(division);
    qsizetype pos = 8 + qsizetype(hdrLen);

    for (int trk = 0; trk < numTracks && pos + 8 <= b.size(); ++trk) {
        if (b.mid(pos, 4) != "MTrk")
            break;
        const quint32 trkLen = qFromBigEndian<quint32>(b.constData() + pos + 4);
        pos += 8;
        const qsizetype trkEnd = std::min<qsizetype>(b.size(), pos + qsizetype(trkLen));

        int tick = 0;
        quint8 runningStatus = 0;
        int curProgram[16]{};
        int curPan[16]{};
        int curVol[16]{};
        for (int c = 0; c < 16; ++c) {
            curPan[c] = 64;
            curVol[c] = 100;
        }
        struct ActiveNote {
            int startTick = 0;
            int velocity = 100;
            int program = 0;
            int pan = 64;
            int volume = 100;
            bool on = false;
        };
        ActiveNote active[16][128]{};

        while (pos < trkEnd) {
            tick += int(readVarLen(b, pos, trkEnd));
            if (pos >= trkEnd) break;
            quint8 status = quint8(b.at(pos));
            if (status & 0x80U) {
                ++pos;
                if (status < 0xF0U)
                    runningStatus = status;
            } else {
                status = runningStatus;
            }
            if (status == 0xFFU) {
                if (pos >= trkEnd) break;
                const quint8 metaType = quint8(b.at(pos++));
                const quint32 len = readVarLen(b, pos, trkEnd);
                if (pos + qsizetype(len) > trkEnd) break;
                if (metaType == 0x51 && len == 3) {
                    const quint32 usPerBeat = (quint32(quint8(b.at(pos))) << 16) |
                                              (quint32(quint8(b.at(pos + 1))) << 8) |
                                              quint32(quint8(b.at(pos + 2)));
                    if (usPerBeat > 0) {
                        const int bpm = std::clamp(int(std::llround(60000000.0 / double(usPerBeat))), 20, 250);
                        out.tempos.append({tick, bpm});
                    }
                } else if (metaType == 0x06 || metaType == 0x01) {
                    const QString txt = QString::fromLatin1(b.mid(pos, qsizetype(len))).trimmed().toLower();
                    if (txt.contains("loopstart") || txt == "loop")
                        out.loopMarkerTick = tick;
                }
                pos += qsizetype(len);
                continue;
            }
            if (status == 0xF0U || status == 0xF7U) {
                const quint32 len = readVarLen(b, pos, trkEnd);
                pos = std::min(trkEnd, pos + qsizetype(len));
                continue;
            }
            const quint8 hi = status & 0xF0U;
            const int ch = int(status & 0x0FU);
            if (hi == 0xC0U) {
                if (pos < trkEnd) {
                    curProgram[ch] = quint8(b.at(pos++)) & 0x7F;
                    if (!out.firstProgram.contains(ch))
                        out.firstProgram.insert(ch, curProgram[ch]);
                }
            } else if (hi == 0xD0U) {
                if (pos < trkEnd) ++pos;
            } else if (hi == 0x80U || hi == 0x90U || hi == 0xA0U || hi == 0xB0U || hi == 0xE0U) {
                if (pos + 2 > trkEnd) break;
                const int d1 = quint8(b.at(pos++)) & 0x7F;
                const int d2 = quint8(b.at(pos++)) & 0x7F;
                if (hi == 0xB0U) {
                    if (d1 == 7) curVol[ch] = d2;
                    else if (d1 == 10) curPan[ch] = d2;
                } else if (hi == 0x90U && d2 > 0) {
                    if (active[ch][d1].on) {
                        const auto &a = active[ch][d1];
                        out.notes.append({a.startTick, std::max(a.startTick + 1, tick), ch, d1,
                                          a.velocity, a.program, a.pan, a.volume});
                    }
                    active[ch][d1] = {tick, d2, curProgram[ch], curPan[ch], curVol[ch], true};
                    out.noteCounts[ch] = out.noteCounts.value(ch, 0) + 1;
                    if (!out.firstProgram.contains(ch))
                        out.firstProgram.insert(ch, curProgram[ch]);
                } else if (hi == 0x80U || (hi == 0x90U && d2 == 0)) {
                    if (active[ch][d1].on) {
                        const auto &a = active[ch][d1];
                        out.notes.append({a.startTick, std::max(a.startTick + 1, tick), ch, d1,
                                          a.velocity, a.program, a.pan, a.volume});
                        active[ch][d1].on = false;
                    }
                }
            }
            out.maxTick = std::max(out.maxTick, tick);
        }
        // Close any still-open notes at track end.
        for (int c = 0; c < 16; ++c) {
            for (int k = 0; k < 128; ++k) {
                if (active[c][k].on) {
                    const auto &a = active[c][k];
                    out.notes.append({a.startTick, std::max(a.startTick + 1, tick), c, k,
                                      a.velocity, a.program, a.pan, a.volume});
                }
            }
        }
        pos = trkEnd;
    }

    if (out.notes.isEmpty())
        throw Error("MIDI file contains no playable notes");
    std::stable_sort(out.notes.begin(), out.notes.end(), [](const MidiNote &a, const MidiNote &b) {
        if (a.startTick != b.startTick) return a.startTick < b.startTick;
        if (a.midiChannel != b.midiChannel) return a.midiChannel < b.midiChannel;
        return a.key > b.key;
    });
    if (out.tempos.isEmpty())
        out.tempos.append({0, 120});
    else
        std::stable_sort(out.tempos.begin(), out.tempos.end(),
                         [](const TempoChange &a, const TempoChange &b) { return a.tick < b.tick; });
    return out;
}

void writeVarDur(QByteArray &out, int dur) {
    dur = std::max(1, dur);
    while (dur > 0) {
        const int chunk = std::min(dur, 16128);
        if (chunk < 128) {
            out.append(char(chunk));
        } else {
            out.append(char(0x80 | ((chunk >> 8) & 0x7F)));
            out.append(char(chunk & 0xFF));
        }
        dur -= chunk;
    }
}

void writeRest(QByteArray &out, int ticks) {
    while (ticks > 0) {
        const int chunk = std::min(ticks, 16128);
        out.append(char(0x60)); // libmus rest note = 96
        out.append(char(0x00)); // velon is active -> velocity byte
        writeVarDur(out, chunk);
        ticks -= chunk;
    }
}

void writeNote(QByteArray &out, int libmusKey, int vel, int ticks) {
    const int k = std::clamp(libmusKey, 0, 95);
    const int v = std::clamp(vel, 1, 127);
    const int first = std::min(ticks, 16128);
    out.append(char(k));
    out.append(char(v));
    writeVarDur(out, first);
    if (ticks > first)
        writeRest(out, ticks - first);
}

} // namespace

QString ob64InstrumentName(int index) {
    if (index < 0 || index >= 124)
        return QString("Instrument %1").arg(index);
    if (index == 0) return "00 · Harp / Pluck";
    if (index >= 14 && index <= 18) return QString("%1 · Timpani / Drum").arg(index, 2, 10, QChar('0'));
    if (index == 47) return "47 · Orchestral Harp";
    if (index == 48) return "48 · Choir / Voice";
    if (index == 55) return "55 · Snare / Percussion";
    if (index >= 73 && index <= 75) return QString("%1 · Cymbal / Hit").arg(index, 2, 10, QChar('0'));
    if (index >= 77 && index <= 81) return QString("%1 · Orchestral Strings").arg(index, 2, 10, QChar('0'));
    if (index >= 82 && index <= 87) return QString("%1 · Brass Ensemble").arg(index, 2, 10, QChar('0'));
    if (index >= 88 && index <= 95) return QString("%1 · Woodwind / Horn").arg(index, 2, 10, QChar('0'));
    if (index >= 96 && index <= 101) return QString("%1 · Warm Lead / Reed").arg(index, 2, 10, QChar('0'));
    if (index >= 119 && index <= 123) return QString("%1 · Percussion FX").arg(index, 2, 10, QChar('0'));
    return QString("%1 · OB64 Bank Voice %1").arg(index, 2, 10, QChar('0'));
}

int defaultOb64InstrumentForGm(int gmProgram, bool percussion) {
    if (percussion) return 15; // Timpani / Percussion
    if (gmProgram < 8) return 47;   // Piano -> Harp / Keys
    if (gmProgram < 16) return 47;  // Chromatic perc -> Harp
    if (gmProgram < 24) return 48;  // Organ -> Choir / Organ
    if (gmProgram < 32) return 0;   // Guitar / Lute -> Pluck
    if (gmProgram < 40) return 81;  // Bass -> Low Strings
    if (gmProgram < 48) return 79;  // Strings -> Orchestral Strings
    if (gmProgram < 56) return 48;  // Choir / Ensemble -> Choir
    if (gmProgram < 64) return 84;  // Brass -> Brass Ensemble
    if (gmProgram < 72) return 96;  // Reed -> Woodwind / Reed
    if (gmProgram < 80) return 90;  // Flute / Pipe -> Woodwind
    if (gmProgram < 96) return 79;  // Synth Lead / Pad -> Strings
    if (gmProgram < 112) return 0;  // Ethnic -> Pluck
    return 15;                      // Percussive -> Drum
}

QVector<MidiChannelSummary> inspectMidiChannels(const QByteArray &midiBytes) {
    const auto parsed = parseSmf(midiBytes);
    QVector<MidiChannelSummary> result;
    for (auto it = parsed.noteCounts.cbegin(); it != parsed.noteCounts.cend(); ++it) {
        const int ch = it.key();
        const bool perc = (ch == 9);
        const int gm = parsed.firstProgram.value(ch, 0);
        const int ob = defaultOb64InstrumentForGm(gm, perc);
        result.append({ch, gm, it.value(), ob, gmProgramName(gm, perc), ob64InstrumentName(ob)});
    }
    return result;
}

MidiCompileResult compileMidiToLibmus(const QByteArray &midiBytes, const MidiCompileOptions &options) {
    const auto parsed = parseSmf(midiBytes);
    MidiCompileResult result;

    // Convert MIDI ticks (ppqn) -> libmus ticks (96 per quarter note).
    auto toMusTick = [&](int midiTick) -> int {
        return int(std::llround(double(midiTick) * 96.0 / double(parsed.ppqn)));
    };

    const int totalMusTicks = std::max(96, toMusTick(parsed.maxTick));
    int loopMusTick = 0;
    if (options.loopStartTick >= 0)
        loopMusTick = std::clamp(toMusTick(options.loopStartTick), 0, std::max(0, totalMusTicks - 24));
    else if (parsed.loopMarkerTick >= 0)
        loopMusTick = std::clamp(toMusTick(parsed.loopMarkerTick), 0, std::max(0, totalMusTicks - 24));

    // Summarize channels and allocate up to 24 monophonic libmus voices (stealing polyphony across voices).
    QMap<int, int> chToOb64;
    for (auto it = parsed.noteCounts.cbegin(); it != parsed.noteCounts.cend(); ++it) {
        const int ch = it.key();
        const bool perc = (ch == 9);
        const int gm = parsed.firstProgram.value(ch, 0);
        const int ob = std::clamp(
            options.channelInstrumentOverrides.contains(ch)
                ? options.channelInstrumentOverrides.value(ch)
                : defaultOb64InstrumentForGm(gm, perc),
            0, 123);
        chToOb64[ch] = ob;
        result.channels.append({ch, gm, it.value(), ob, gmProgramName(gm, perc), ob64InstrumentName(ob)});
    }

    struct VoiceTrack {
        int midiChannel = 0;
        int ob64Inst = 0;
        int endMusTick = 0;
        QVector<MidiNote> notes;
    };
    QVector<VoiceTrack> voices;
    constexpr int kMaxVoices = 22; // Leaves headroom for OB64 SFX in the 32-voice N64 mixer.
    int droppedNotes = 0;

    for (const auto &rawNote : parsed.notes) {
        const int sTick = toMusTick(rawNote.startTick);
        const int eTick = std::max(sTick + 6, toMusTick(rawNote.endTick));
        const int obInst = chToOb64.value(rawNote.midiChannel, 79);

        // Reuse a free voice already assigned to this MIDI channel & instrument.
        int chosen = -1;
        for (int v = 0; v < voices.size(); ++v) {
            if (voices[v].midiChannel == rawNote.midiChannel && voices[v].ob64Inst == obInst &&
                voices[v].endMusTick <= sTick) {
                chosen = v;
                break;
            }
        }
        if (chosen < 0 && voices.size() < kMaxVoices) {
            chosen = int(voices.size());
            voices.append({rawNote.midiChannel, obInst, 0, {}});
        }
        if (chosen < 0) {
            // Fall back to any free voice across channels.
            for (int v = 0; v < voices.size(); ++v) {
                if (voices[v].endMusTick <= sTick) {
                    chosen = v;
                    break;
                }
            }
        }
        if (chosen < 0) {
            ++droppedNotes;
            continue;
        }
        MidiNote scaled = rawNote;
        scaled.startTick = sTick;
        scaled.endTick = eTick;
        voices[chosen].notes.append(scaled);
        voices[chosen].endMusTick = eTick;
    }

    if (droppedNotes > 0) {
        result.warnings << QString("%1 overlapping polyphonic note(s) exceeded the 22-voice N64 budget and were dropped.")
                               .arg(droppedNotes);
    }

    // Build master track (tempo changes + loop or stop).
    QByteArray masterTrack;
    int mCursor = 0;
    int lastBpm = parsed.tempos.first().bpm;
    result.initialBpm = lastBpm;
    masterTrack.append(char(0x85));
    masterTrack.append(char(lastBpm));
    int masterLoopByteOff = masterTrack.size();
    bool masterLoopSet = (loopMusTick == 0);

    for (const auto &tc : parsed.tempos) {
        const int t = std::min(totalMusTicks, toMusTick(tc.tick));
        if (!masterLoopSet && t >= loopMusTick) {
            if (loopMusTick > mCursor) {
                writeRest(masterTrack, loopMusTick - mCursor);
                mCursor = loopMusTick;
            }
            masterLoopByteOff = masterTrack.size();
            masterLoopSet = true;
        }
        if (t > mCursor) {
            writeRest(masterTrack, t - mCursor);
            mCursor = t;
        }
        if (tc.bpm != lastBpm) {
            masterTrack.append(char(0x85));
            masterTrack.append(char(tc.bpm));
            lastBpm = tc.bpm;
        }
    }
    if (!masterLoopSet) {
        if (loopMusTick > mCursor) {
            writeRest(masterTrack, loopMusTick - mCursor);
            mCursor = loopMusTick;
        }
        masterLoopByteOff = masterTrack.size();
    }
    if (totalMusTicks > mCursor)
        writeRest(masterTrack, totalMusTicks - mCursor);
    if (options.loop && masterLoopByteOff < 65535) {
        masterTrack.append(char(0xA1));
        masterTrack.append(char((masterLoopByteOff >> 8) & 0xFF));
        masterTrack.append(char(masterLoopByteOff & 0xFF));
        masterTrack.append(QByteArray(4, 0));
    } else {
        masterTrack.append(char(0x80));
    }

    // Build per-voice channel tracks.
    QVector<QByteArray> chStreams;
    chStreams.reserve(voices.size());
    for (const auto &vt : voices) {
        QByteArray trk;
        int curInst = -1;
        int curPan = -1;
        int curVol = -1;
        int curTick = 0;
        int loopByteOff = 0;
        bool loopOffCaptured = false;

        // Clean orchestral ADSR envelope (never zero divisors!).
        trk.append(char(0x84));
        trk.append(char(1));   // attack_ticks
        trk.append(char(127)); // attack_level
        trk.append(char(8));   // decay_ticks
        trk.append(char(112)); // decay_level
        trk.append(char(24));  // release_ticks
        trk.append(char(96));  // release_level
        trk.append(char(12));  // hold_ticks

        auto emitState = [&](int inst, int pan, int vol) {
            if (inst != curInst) {
                trk.append(char(0x81));
                trk.append(char(inst & 0x7F));
                curInst = inst;
            }
            if (pan != curPan) {
                trk.append(char(0x9C));
                trk.append(char(std::clamp(pan * 2, 0, 254)));
                curPan = pan;
            }
            if (vol != curVol) {
                trk.append(char(0xA6));
                trk.append(char(std::clamp(vol, 0, 127)));
                curVol = vol;
            }
        };

        for (int ni = 0; ni < vt.notes.size(); ++ni) {
            const auto &n = vt.notes[ni];
            const int inst = chToOb64.value(n.midiChannel, vt.ob64Inst);
            if (!loopOffCaptured && n.startTick >= loopMusTick) {
                if (loopMusTick > curTick) {
                    writeRest(trk, loopMusTick - curTick);
                    curTick = loopMusTick;
                }
                loopByteOff = trk.size();
                loopOffCaptured = true;
                // Re-emit active instrument/pan/vol right at loop target so loops stay consistent.
                curInst = curPan = curVol = -1;
            }
            if (n.startTick > curTick) {
                writeRest(trk, n.startTick - curTick);
                curTick = n.startTick;
            }
            emitState(inst, n.pan, n.volume);
            int dur = std::max(1, n.endTick - curTick);
            if (ni + 1 < vt.notes.size())
                dur = std::min(dur, std::max(1, vt.notes[ni + 1].startTick - curTick));
            // Map GM key (middle C = 60) into OB64 libmus range; percussion plays at fixed base pitch.
            const int musKey = (n.midiChannel == 9) ? 48 : std::clamp(n.key - 12, 12, 84);
            writeNote(trk, musKey, n.velocity, dur);
            curTick += dur;
        }
        if (!loopOffCaptured) {
            if (loopMusTick > curTick) {
                writeRest(trk, loopMusTick - curTick);
                curTick = loopMusTick;
            }
            loopByteOff = trk.size();
        }
        if (totalMusTicks > curTick)
            writeRest(trk, totalMusTicks - curTick);

        if (options.loop && loopByteOff < 65535) {
            trk.append(char(0xA1));
            trk.append(char((loopByteOff >> 8) & 0xFF));
            trk.append(char(loopByteOff & 0xFF));
            trk.append(QByteArray(4, 0));
        } else {
            trk.append(char(0x80));
        }
        chStreams.append(std::move(trk));
    }

    // Assemble native libmus v2.15 MusSong binary.
    // Header: 44 bytes (11 x u32):
    //   +00: 0x00000215 (version)
    //   +04: count (channels)
    //   +08: 124 (wavetable entries)
    //   +0C: channels table offset
    //   +10: volumes table offset
    //   +14: pitchbends table offset
    //   +18: envelopes (0)
    //   +1C: drums (0)
    //   +20: wavetable offset (124 x u16 identity map 0..123)
    //   +24: master track offset
    //   +28: relocated = 0
    const int count = int(chStreams.size());
    const quint32 channelsOff = 0x30U;
    const quint32 volumesOff = channelsOff + quint32(count * 4);
    const quint32 pitchOff = volumesOff + quint32(count * 4);
    const quint32 waveOff = (pitchOff + quint32(count * 4) + 3U) & ~3U;
    const quint32 masterOff = (waveOff + 124U * 2U + 3U) & ~3U;

    QByteArray song(int(masterOff), 0);
    put32(song, 0x00, 0x00000215U);
    put32(song, 0x04, quint32(count));
    put32(song, 0x08, 124U);
    put32(song, 0x0C, channelsOff);
    put32(song, 0x10, volumesOff);
    put32(song, 0x14, pitchOff);
    put32(song, 0x18, 0U);
    put32(song, 0x1C, 0U);
    put32(song, 0x20, waveOff);
    put32(song, 0x24, masterOff);
    put32(song, 0x28, 0U);

    for (int i = 0; i < 124; ++i)
        put16(song, int(waveOff) + i * 2, quint16(i));

    song.append(masterTrack);
    for (int i = 0; i < count; ++i) {
        const quint32 off = quint32(song.size());
        put32(song, int(channelsOff) + i * 4, off);
        put32(song, int(volumesOff) + i * 4, 0U);
        put32(song, int(pitchOff) + i * 4, 0U);
        song.append(chStreams[i]);
    }
    while (song.size() % 16)
        song.append(char(0));

    if (song.size() > 40960) {
        throw Error(QString("Compiled MIDI song (%1 bytes) exceeds the 40 KiB N64 song buffer. "
                            "Simplify the MIDI or upload a WAV stream instead.")
                        .arg(song.size()));
    }

    // Estimate duration from tempo map.
    double totalSec = 0.0;
    int prevTick = 0;
    int curBpm = parsed.tempos.first().bpm;
    for (const auto &tc : parsed.tempos) {
        const int t = std::min(totalMusTicks, toMusTick(tc.tick));
        if (t > prevTick)
            totalSec += double(t - prevTick) / (96.0 * double(curBpm) / 60.0);
        prevTick = t;
        curBpm = tc.bpm;
    }
    if (totalMusTicks > prevTick)
        totalSec += double(totalMusTicks - prevTick) / (96.0 * double(curBpm) / 60.0);

    result.libmusSong = std::move(song);
    result.durationMs = int(std::llround(totalSec * 1000.0));
    result.channelCount = count;
    return result;
}

} // namespace lordly
