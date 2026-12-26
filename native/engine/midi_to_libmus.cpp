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
    int loopEndMarkerTick = -1;
    QVector<MidiNote> notes;
    QVector<TempoChange> tempos;
    QMap<int, int> firstProgram;
    QMap<int, int> noteCounts;
};

// Verified OB64 bgmBank (0x2B8BA0) unity MIDI note for all 124 samples:
// derived directly from tu_00012530.c:741 (unityNote = -(s8)(basenote[i] - 48)).
// Libmus mutes any note with pitch ratio > 2.0f (+12 semitones above unityNote).
constexpr int kOb64UnityNote[124] = {
    72, 81, 59, 65, 78, 72, 46, 52, 61, 66, 63, 75, 37, 51, 86, 98,
    50, 74, 62, 64, 72, 79, 62, 67, 75, 88, 80, 83, 50, 62, 74, 86,
    98, 72, 76, 56, 61, 66, 30, 34, 24, 66, 53, 71, 48, 60, 85, 45,
    43, 43, 55, 67, 79, 91, 103, 48, 86, 76, 91, 81, 70, 77, 71, 83,
    48, 48, 67, 44, 56, 61, 85, 56, 80, 48, 48, 48, 48, 38, 50, 62,
    74, 86, 32, 44, 56, 68, 80, 92, 38, 50, 62, 74, 44, 56, 68, 38,
    50, 62, 74, 44, 56, 68, 49, 46, 50, 62, 74, 86, 53, 65, 77, 44,
    80, 71, 70, 82, 61, 64, 76, 66, 68, 68, 69, 70,
};

struct ZoneFamily {
    int count;
    int insts[6];
};

// Multi-sampled octave families in OB64 bgmBank (sorted low -> high unity note).
constexpr ZoneFamily kOb64ZoneFamilies[] = {
    {5, {16, 18, 17, 14, 15, -1}},      // Plucked Harp / Acoustic (D3..D7)
    {5, {28, 29, 30, 31, 32, -1}},      // Piano / Bright Keys (D3..D7)
    {6, {49, 50, 51, 52, 53, 54}},      // Organ / Bright Lead (G2..G7)
    {5, {77, 78, 79, 80, 81, -1}},      // Orchestral Strings (D2..D6)
    {6, {82, 83, 84, 85, 86, 87}},      // Brass Ensemble (Ab1..Ab6)
    {4, {88, 89, 90, 91, -1, -1}},      // Woodwind / Horn (D2..D5)
    {3, {92, 93, 94, -1, -1, -1}},      // Warm Horn / Reed (Ab2..Ab4)
    {4, {95, 96, 97, 98, -1, -1}},      // Soft Flute / Wind (D2..D5)
    {3, {99, 100, 101, -1, -1, -1}},    // Warm Pad / Choir (Ab2..Ab4)
    {4, {104, 105, 106, 107, -1, -1}},  // Choir / Ensemble (D3..D6)
    {3, {108, 109, 110, -1, -1, -1}},   // Strings / Choir B (F3..F5)
};

bool isOb64PercussionSample(int inst) {
    return inst == 55 || (inst >= 73 && inst <= 75) || (inst >= 119 && inst <= 123);
}

bool isMidiPercussionChannel(int midiChannel, int firstProgram) {
    // Channel 9 is standard GM percussion; GBA SequenceRipper 2.0 / Sappy MIDIs
    // also store drum kits on arbitrary channels with GM program 127.
    return midiChannel == 9 || firstProgram == 127;
}

struct ResolvedNote {
    int ob64Inst = 79;
    int musKey = 60;
};

// Resolves the exact OB64 sample zone and safe libmus key (0..95) for a MIDI note,
// automatically switching octave zones inside multi-sampled OB64 families and never
// exceeding libmus's +12 semitone hardware pitch ceiling (pitch > 2.0f -> silence).
ResolvedNote resolveOb64Note(int chosenInst, int midiKey, bool percussion, bool useAutoDrumKit) {
    chosenInst = std::clamp(chosenInst, 0, 123);
    if (percussion) {
        if (useAutoDrumKit) {
            if (midiKey == 35 || midiKey == 36)
                return {123, 68}; // Kick / Bass Drum (unity 70)
            if (midiKey == 37 || midiKey == 38 || midiKey == 39 || midiKey == 40)
                return {74, 48}; // Snare / Rim / Clap (unity 48)
            if (midiKey == 42 || midiKey == 44 || midiKey == 46)
                return {55, 48}; // Hi-Hat (unity 48)
            if (midiKey == 49 || midiKey == 51 || midiKey == 52 || midiKey == 55 ||
                midiKey == 57 || midiKey == 59)
                return {55, 43}; // Crash / Ride Cymbal (pitched down slightly)
            if (midiKey == 41 || midiKey == 43 || midiKey == 45 || midiKey == 47 ||
                midiKey == 48 || midiKey == 50)
                return {73, std::clamp(44 + (midiKey - 41) / 2, 40, 54)}; // Toms (unity 48)
            return {75, 48}; // Heavy Drum / Percussion (unity 48)
        }
        return {chosenInst, std::clamp(kOb64UnityNote[chosenInst], 12, 95)};
    }

    int inst = chosenInst;
    for (const auto &fam : kOb64ZoneFamilies) {
        bool inFamily = false;
        for (int i = 0; i < fam.count; ++i) {
            if (fam.insts[i] == chosenInst) {
                inFamily = true;
                break;
            }
        }
        if (!inFamily)
            continue;
        int bestInst = fam.insts[fam.count - 1];
        int bestScore = 100000;
        for (int i = 0; i < fam.count; ++i) {
            const int cand = fam.insts[i];
            const int u = kOb64UnityNote[cand];
            const int diff = midiKey - u;
            // Strictly prefer zones safely below N64's +12 semitone mute threshold.
            const int penalty = (diff > 10) ? (1000 + diff) : std::abs(diff);
            if (penalty < bestScore) {
                bestScore = penalty;
                bestInst = cand;
            }
        }
        inst = bestInst;
        break;
    }

    // OB64 BGM bank unity notes are exact standard MIDI keys (C4 = 60, D4 = 62, A4 = 69).
    int key = std::clamp(midiKey, 12, 95);
    const int maxSafeKey = std::min(95, kOb64UnityNote[inst] + 11);
    while (key > maxSafeKey && key >= 24)
        key -= 12;
    return {inst, std::clamp(key, 12, 95)};
}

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
        int curExpr[16]{};
        for (int c = 0; c < 16; ++c) {
            curPan[c] = 64;
            curVol[c] = 100;
            curExpr[c] = 127;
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
                    else if (txt.contains("loopend"))
                        out.loopEndMarkerTick = tick;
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
                    else if (d1 == 11) curExpr[ch] = d2;
                } else if (hi == 0x90U && d2 > 0) {
                    const int effVol = std::clamp((curVol[ch] * curExpr[ch] + 63) / 127, 1, 127);
                    if (active[ch][d1].on) {
                        const auto &a = active[ch][d1];
                        out.notes.append({a.startTick, std::max(a.startTick + 1, tick), ch, d1,
                                          a.velocity, a.program, a.pan, a.volume});
                    }
                    active[ch][d1] = {tick, d2, curProgram[ch], curPan[ch], effVol, true};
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
    if (index == 0) return "00 · Harp / Bright Pluck";
    if (index >= 14 && index <= 18) return QString("%1 · Plucked Harp / Lute (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 28 && index <= 32) return QString("%1 · Piano / Bright Keys (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index == 47) return "47 · Low Strings / Harp";
    if (index == 48) return "48 · Low Organ / Choir";
    if (index >= 49 && index <= 54) return QString("%1 · Organ / Bright Lead (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index == 55) return "55 · Hi-Hat / Cymbal";
    if (index == 73) return "73 · Tom / Mid Drum";
    if (index == 74) return "74 · Snare / Percussion Kit";
    if (index == 75) return "75 · Heavy Drum / Timpani";
    if (index >= 77 && index <= 81) return QString("%1 · Orchestral Strings (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 82 && index <= 87) return QString("%1 · Brass Ensemble (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 88 && index <= 91) return QString("%1 · Woodwind / Horn (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 92 && index <= 94) return QString("%1 · Warm Horn / Reed (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 95 && index <= 98) return QString("%1 · Soft Flute / Wind (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 99 && index <= 101) return QString("%1 · Warm Pad / Choir (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 104 && index <= 107) return QString("%1 · Choir / Ensemble (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 108 && index <= 110) return QString("%1 · Ensemble Strings (auto-zone)").arg(index, 2, 10, QChar('0'));
    if (index >= 119 && index <= 123) return QString("%1 · Kick / Timpani / Percussion").arg(index, 2, 10, QChar('0'));
    return QString("%1 · OB64 Bank Voice %1").arg(index, 2, 10, QChar('0'));
}

int defaultOb64InstrumentForGm(int gmProgram, bool percussion) {
    if (percussion || gmProgram == 127) return 74; // Snare / Auto Percussion Kit (Kick 123, Snare 74, Hat 55, Toms 73)
    if (gmProgram < 8) return 29;   // Piano -> Piano / Bright Keys (28..32)
    if (gmProgram < 16) return 18;  // Chromatic perc -> Plucked Harp (16,18,17,14,15)
    if (gmProgram < 24) return 50;  // Organ -> Organ / Bright Lead (49..54)
    if (gmProgram < 32) return 18;  // Guitar / Lute -> Plucked Harp (16,18,17,14,15)
    if (gmProgram < 40) return 77;  // Bass -> Low Strings D2 (77..81)
    if (gmProgram < 48) return 79;  // Strings -> Orchestral Strings (77..81)
    if (gmProgram < 56) return 105; // Ensemble / Choir -> Choir / Ensemble (104..107)
    if (gmProgram < 64) return 84;  // Brass -> Brass Ensemble (82..87)
    if (gmProgram < 72) return 90;  // Reed -> Woodwind / Horn (88..91)
    if (gmProgram < 80) return 96;  // Flute / Pipe -> Soft Flute / Wind (95..98)
    if (gmProgram < 88) return 51;  // Synth Lead -> Bright Lead (49..54)
    if (gmProgram < 96) return 100; // Synth Pad -> Warm Pad (99..101)
    if (gmProgram < 104) return 105;// Synth FX -> Ensemble
    if (gmProgram < 112) return 18; // Ethnic -> Plucked Harp
    if (gmProgram < 120) return 75; // Percussive -> Timpani / Heavy Drum
    return 74;                      // Sound FX / GBA drum kit -> Percussion Kit
}

QVector<MidiChannelSummary> inspectMidiChannels(const QByteArray &midiBytes) {
    const auto parsed = parseSmf(midiBytes);
    QVector<MidiChannelSummary> result;
    for (auto it = parsed.noteCounts.cbegin(); it != parsed.noteCounts.cend(); ++it) {
        const int ch = it.key();
        const int gm = parsed.firstProgram.value(ch, 0);
        const bool perc = isMidiPercussionChannel(ch, gm);
        const int ob = defaultOb64InstrumentForGm(gm, perc);
        result.append({ch, gm, it.value(), ob, gmProgramName(gm, perc), ob64InstrumentName(ob)});
    }
    return result;
}

MidiCompileResult compileMidiToLibmus(const QByteArray &midiBytes, const MidiCompileOptions &options) {
    const auto parsed = parseSmf(midiBytes);
    MidiCompileResult result;

    // OB64 libmus v2.15 (tu_00014530.c:45) runs at 48 ticks per quarter note:
    // tempo = (bpm * 0x6000 / 120) / 60 -> 96 ticks/sec at 120 BPM (2 beats/sec) = 48 PPQN.
    constexpr double kLibmusPpqn = 48.0;
    auto toMusTick = [&](int midiTick) -> int {
        return int(std::llround(double(midiTick) * kLibmusPpqn / double(parsed.ppqn)));
    };

    const int rawEndTick =
        (parsed.loopEndMarkerTick > 0 && parsed.loopEndMarkerTick > parsed.loopMarkerTick)
            ? std::min(parsed.maxTick, parsed.loopEndMarkerTick)
            : parsed.maxTick;
    const int totalMusTicks = std::max(48, toMusTick(rawEndTick));
    int loopMusTick = 0;
    if (options.loopStartTick >= 0)
        loopMusTick = std::clamp(toMusTick(options.loopStartTick), 0, std::max(0, totalMusTicks - 12));
    else if (parsed.loopMarkerTick >= 0)
        loopMusTick = std::clamp(toMusTick(parsed.loopMarkerTick), 0, std::max(0, totalMusTicks - 12));

    // Summarize channels and allocate up to 22 monophonic libmus voices (stealing polyphony across voices).
    QMap<int, int> chToOb64;
    QMap<int, bool> chIsPerc;
    QMap<int, bool> chUseAutoKit;
    for (auto it = parsed.noteCounts.cbegin(); it != parsed.noteCounts.cend(); ++it) {
        const int ch = it.key();
        const int gm = parsed.firstProgram.value(ch, 0);
        const bool defaultPerc = isMidiPercussionChannel(ch, gm);
        const bool overridden = options.channelInstrumentOverrides.contains(ch);
        const int ob = std::clamp(
            overridden ? options.channelInstrumentOverrides.value(ch)
                       : defaultOb64InstrumentForGm(gm, defaultPerc),
            0, 123);
        const bool perc = defaultPerc ? (!overridden || isOb64PercussionSample(ob))
                                      : (overridden && isOb64PercussionSample(ob));
        const bool autoKit = defaultPerc && (!overridden || ob == 74);
        chToOb64[ch] = ob;
        chIsPerc[ch] = perc;
        chUseAutoKit[ch] = autoKit;
        result.channels.append({ch, gm, it.value(), ob, gmProgramName(gm, perc), ob64InstrumentName(ob)});
    }

    // Normalize overall MIDI CC7 loudness cleanly for quiet GBA/SNES rips while preserving relative channel mix.
    int maxNoteVol = 0;
    for (const auto &n : parsed.notes)
        maxNoteVol = std::max(maxNoteVol, n.volume);
    const double volScale = (maxNoteVol > 0 && maxNoteVol < 100)
                                ? std::min(2.0, 108.0 / double(maxNoteVol))
                                : 1.0;

    struct VoiceTrack {
        int midiChannel = 0;
        int ob64Inst = 0;
        bool percussion = false;
        int endMusTick = 0;
        QVector<MidiNote> notes;
    };
    QVector<VoiceTrack> voices;
    constexpr int kMaxVoices = 22; // Leaves headroom for OB64 SFX in the 32-voice N64 mixer.
    int droppedNotes = 0;

    for (const auto &rawNote : parsed.notes) {
        const int sTick = toMusTick(rawNote.startTick);
        if (sTick >= totalMusTicks)
            continue;
        const int eTick = std::min(totalMusTicks, std::max(sTick + 2, toMusTick(rawNote.endTick)));
        const int obInst = chToOb64.value(rawNote.midiChannel, 79);
        const bool perc = chIsPerc.value(rawNote.midiChannel, false);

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
            voices.append({rawNote.midiChannel, obInst, perc, 0, {}});
        }
        if (chosen < 0) {
            // Fall back to any free voice with matching percussion/melodic envelope.
            for (int v = 0; v < voices.size(); ++v) {
                if (voices[v].percussion == perc && voices[v].endMusTick <= sTick) {
                    chosen = v;
                    break;
                }
            }
        }
        if (chosen < 0) {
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
        scaled.volume = std::clamp(int(std::llround(double(rawNote.volume) * volScale)), 1, 127);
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

        // Clean ADSR envelope (never zero divisors!); percussion holds full level to let one-shots ring naturally.
        trk.append(char(0x84));
        if (vt.percussion) {
            trk.append(char(1));   // attack_scale
            trk.append(char(127)); // initial_level
            trk.append(char(8));   // stage1_ticks
            trk.append(char(127)); // stage1_level
            trk.append(char(16));  // stage2_ticks
            trk.append(char(127)); // stage2_level
            trk.append(char(18));  // release_ticks
        } else {
            trk.append(char(1));   // attack_scale
            trk.append(char(127)); // initial_level
            trk.append(char(6));   // stage1_ticks
            trk.append(char(116)); // stage1_level
            trk.append(char(18));  // stage2_ticks
            trk.append(char(100)); // stage2_level
            trk.append(char(8));   // release_ticks
        }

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
            const int chosenInst = chToOb64.value(n.midiChannel, vt.ob64Inst);
            const bool perc = chIsPerc.value(n.midiChannel, vt.percussion);
            const bool autoKit = chUseAutoKit.value(n.midiChannel, false);
            const auto resolved = resolveOb64Note(chosenInst, n.key, perc, autoKit);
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
            emitState(resolved.ob64Inst, n.pan, n.volume);
            int dur = std::max(1, n.endTick - curTick);
            if (ni + 1 < vt.notes.size())
                dur = std::min(dur, std::max(1, vt.notes[ni + 1].startTick - curTick));
            writeNote(trk, resolved.musKey, n.velocity, dur);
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

    // Estimate duration from tempo map (libmus v2.15 = 48 ticks per quarter note).
    double totalSec = 0.0;
    int prevTick = 0;
    int curBpm = parsed.tempos.first().bpm;
    for (const auto &tc : parsed.tempos) {
        const int t = std::min(totalMusTicks, toMusTick(tc.tick));
        if (t > prevTick)
            totalSec += double(t - prevTick) / (kLibmusPpqn * double(curBpm) / 60.0);
        prevTick = t;
        curBpm = tc.bpm;
    }
    if (totalMusTicks > prevTick)
        totalSec += double(totalMusTicks - prevTick) / (kLibmusPpqn * double(curBpm) / 60.0);

    result.libmusSong = std::move(song);
    result.durationMs = int(std::llround(totalSec * 1000.0));
    result.channelCount = count;
    return result;
}

} // namespace lordly
