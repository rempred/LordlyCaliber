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
    QMap<int, int> dominantProgram;
    QMap<int, int> noteCounts;
    QMap<int, int> minKey;
    QMap<int, int> maxKey;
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
    int insts[11];
};

// Ear-verified & ROM-verified disjoint multi-sample families in OB64 bgmBank (0x2B8BA0).
// Several orchestral sections in OB64 are sampled every 6 semitones (half-octave zones)
// so pitch shifting stays within +/-3 semitones across 4 to 5 octaves.
constexpr ZoneFamily kOb64ZoneFamilies[] = {
    // 11-zone half-octave Orchestral Strings (Ab1=32 to Ab6=92)
    {11, {82, 77, 83, 78, 84, 79, 85, 80, 86, 81, 87}},
    // 7-zone half-octave Orchestral Brass / French Horn (D2=38 to D5=74)
    {7, {88, 92, 89, 93, 90, 94, 91, -1, -1, -1, -1}},
    // 7-zone half-octave Warm Horn / Mellow Brass (D2=38 to D5=74)
    {7, {95, 99, 96, 100, 97, 101, 98, -1, -1, -1, -1}},
    // 6-zone Cathedral Pipe Organ (G2=43 to G7=103)
    {6, {49, 50, 51, 52, 53, 54, -1, -1, -1, -1, -1}},
    // 6-zone Fanfare Brass / Tuba-Trombone-Trumpet (Ab2=44 to Bb5=82)
    {6, {67, 68, 69, 66, 114, 115, -1, -1, -1, -1, -1}},
    // 5-zone Concert Harp / Plucked Keys (D3=50 to D7=98)
    {5, {28, 29, 30, 31, 32, -1, -1, -1, -1, -1, -1}},
    // 5-zone Pizzicato Strings (one-shot, D3=50 to D7=98)
    {5, {16, 18, 17, 14, 15, -1, -1, -1, -1, -1, -1}},
    // 4-zone Operatic Choir "AAH" (D3=50 to D6=86)
    {4, {104, 105, 106, 107, -1, -1, -1, -1, -1, -1, -1}},
    // 5-zone Soft Choir "OOH" & Soprano (F3=53 to Ab5=80)
    {5, {108, 109, 113, 110, 112, -1, -1, -1, -1, -1, -1}},
    // 5-zone Solo Violin / Expressive High Strings (Bb4=70 to G6=91)
    {5, {60, 57, 59, 56, 58, -1, -1, -1, -1, -1, -1}},
    // 3-zone Concert Flute (Db4=61, F#4=66, C5=72)
    {3, {8, 9, 5, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 3-zone Clarinet / Woodwind (B3=59, F4=65, F#5=78)
    {3, {2, 3, 4, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 3-zone Bassoon / Oboe (Ab3=56, Db4=61, F#4=66)
    {3, {35, 36, 37, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 3-zone Warm Solo Trumpet / Cornet (Db4=61, E4=64, E5=76)
    {3, {116, 117, 118, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 2-zone Punchy Bass / Low Brass (Db2=37, Eb3=51)
    {2, {12, 13, -1, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 2-zone Contrabass / Double Bass (G2=43, A2=45)
    {2, {48, 47, -1, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 2-zone Solo Trumpet / Bright Horn (Eb4=63, Eb5=75)
    {2, {10, 11, -1, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 2-zone Orchestral Timpani (Bb2=46, Db3=49)
    {2, {103, 102, -1, -1, -1, -1, -1, -1, -1, -1, -1}},
    // 2-zone Pipe Organ Pad (Ab3=56, Ab5=80)
    {2, {71, 72, -1, -1, -1, -1, -1, -1, -1, -1, -1}},
};

bool isInZoneFamily(int inst) {
    for (const auto &fam : kOb64ZoneFamilies) {
        for (int i = 0; i < fam.count; ++i) {
            if (fam.insts[i] == inst)
                return true;
        }
    }
    return false;
}

bool isOb64PercussionSample(int inst) {
    return inst == 0 || inst == 19 || inst == 20 || inst == 33 || inst == 55 ||
           inst == 64 || inst == 65 || (inst >= 73 && inst <= 76) ||
           (inst >= 119 && inst <= 123);
}

bool isMidiPercussionChannel(int midiChannel, int program) {
    // Channel 9 is standard GM percussion; GBA SequenceRipper 2.0 / Sappy MIDIs
    // also store drum kits on arbitrary channels with GM program 127.
    return midiChannel == 9 || program == 127;
}

struct ResolvedNote {
    int ob64Inst = 79;
    int musKey = 60;
};

// Resolves the exact OB64 sample zone and safe libmus key (0..95) for a MIDI note,
// optionally switching octave zones inside multi-sampled OB64 families and never
// exceeding libmus's +12 semitone hardware pitch ceiling (pitch > 2.0f -> silence).
ResolvedNote resolveOb64Note(int chosenInst, int midiKey, bool percussion, bool useAutoDrumKit,
                             bool allowAutoZone) {
    chosenInst = std::clamp(chosenInst, 0, 123);
    if (percussion) {
        if (useAutoDrumKit) {
            if (midiKey == 35 || midiKey == 36)
                return {75, 48}; // Heavy Kick / Bass Drum (unity 48)
            if (midiKey == 38 || midiKey == 40)
                return {74, 48}; // Marching Snare Drum (unity 48)
            if (midiKey == 37 || midiKey == 39)
                return {121, 68}; // Rimshot / Hand Clap (unity 68)
            if (midiKey == 42 || midiKey == 44)
                return {55, 48}; // Closed / Pedal Hi-Hat (unity 48)
            if (midiKey == 46)
                return {55, 44}; // Open Hi-Hat (pitched slightly lower for longer decay)
            if (midiKey == 49 || midiKey == 52 || midiKey == 55 || midiKey == 57)
                return {73, 48}; // Crash / Splash Cymbal (unity 48)
            if (midiKey == 51 || midiKey == 53 || midiKey == 59)
                return {0, 72}; // Ride Cymbal / Shimmer (unity 72)
            if (midiKey == 41 || midiKey == 43)
                return {119, std::clamp(64 + (midiKey - 41), 58, 72)}; // Low Tom (unity 66)
            if (midiKey == 45 || midiKey == 47)
                return {120, std::clamp(66 + (midiKey - 45), 60, 74)}; // Mid Tom (unity 68)
            if (midiKey == 48 || midiKey == 50)
                return {122, std::clamp(68 + (midiKey - 48), 62, 76)}; // High Tom (unity 69)
            if (midiKey == 54 || midiKey == 69 || midiKey == 70 || midiKey == 82)
                return {55, 52}; // Tambourine / Shaker
            if (midiKey == 56 || midiKey == 75 || midiKey == 76 || midiKey == 77)
                return {123, 70}; // Woodblock / Claves / Cowbell (unity 70)
            return {75, 48}; // Heavy Drum / Bass Drum fallback
        }
        return {chosenInst, std::clamp(kOb64UnityNote[chosenInst], 12, 95)};
    }

    int inst = chosenInst;
    if (allowAutoZone) {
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
    }

    // OB64 BGM bank unity notes are exact standard MIDI keys (C4 = 60, D4 = 62, A4 = 69).
    int key = std::clamp(midiKey, 12, 95);
    const int maxSafeKey = std::min(95, kOb64UnityNote[inst] + 11);
    while (key > maxSafeKey && key >= 24)
        key -= 12;
    return {inst, std::clamp(key, 12, 95)};
}

constexpr const char *kGmNames[128] = {
    "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano", "Honky-tonk Piano",
    "Electric Piano 1", "Electric Piano 2", "Harpsichord", "Clavinet",
    "Celesta", "Glockenspiel", "Music Box", "Vibraphone",
    "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
    "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
    "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
    "Acoustic Guitar (Nylon)", "Acoustic Guitar (Steel)", "Electric Guitar (Jazz)", "Electric Guitar (Clean)",
    "Electric Guitar (Muted)", "Overdriven Guitar", "Distortion Guitar", "Guitar Harmonics",
    "Acoustic Bass", "Electric Bass (Finger)", "Electric Bass (Pick)", "Fretless Bass",
    "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
    "Violin", "Viola", "Cello", "Contrabass",
    "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani",
    "String Ensemble 1", "String Ensemble 2", "SynthStrings 1", "SynthStrings 2",
    "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
    "Trumpet", "Trombone", "Tuba", "Muted Trumpet",
    "French Horn", "Brass Section", "SynthBrass 1", "SynthBrass 2",
    "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax",
    "Oboe", "English Horn", "Bassoon", "Clarinet",
    "Piccolo", "Flute", "Recorder", "Pan Flute",
    "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
    "Lead 1 (Square)", "Lead 2 (Sawtooth)", "Lead 3 (Calliope)", "Lead 4 (Chiff)",
    "Lead 5 (Charang)", "Lead 6 (Voice)", "Lead 7 (Fifths)", "Lead 8 (Bass + Lead)",
    "Pad 1 (New Age)", "Pad 2 (Warm)", "Pad 3 (Polysynth)", "Pad 4 (Choir)",
    "Pad 5 (Bowed)", "Pad 6 (Metallic)", "Pad 7 (Halo)", "Pad 8 (Sweep)",
    "FX 1 (Rain)", "FX 2 (Soundtrack)", "FX 3 (Crystal)", "FX 4 (Atmosphere)",
    "FX 5 (Brightness)", "FX 6 (Goblins)", "FX 7 (Echoes)", "FX 8 (Sci-Fi)",
    "Sitar", "Banjo", "Shamisen", "Koto",
    "Kalimba", "Bagpipe", "Fiddle", "Shanai",
    "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock",
    "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
    "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet",
    "Telephone Ring", "Helicopter", "Applause", "Gunshot",
};

QString gmProgramName(int prog, bool percussion, int midiChannel = 0) {
    if (percussion) {
        if (midiChannel != 9 && prog == 127)
            return "Drum Kit (GBA / Sappy)";
        return "Percussion Kit";
    }
    return QString::fromLatin1(kGmNames[std::clamp(prog, 0, 127)]);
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
    QMap<int, QMap<int, int>> programNoteCounts;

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
                    programNoteCounts[ch][curProgram[ch]] =
                        programNoteCounts[ch].value(curProgram[ch], 0) + 1;
                    out.minKey[ch] = out.minKey.contains(ch) ? std::min(out.minKey[ch], d1) : d1;
                    out.maxKey[ch] = out.maxKey.contains(ch) ? std::max(out.maxKey[ch], d1) : d1;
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

    for (auto it = out.noteCounts.cbegin(); it != out.noteCounts.cend(); ++it) {
        const int ch = it.key();
        int bestProg = out.firstProgram.value(ch, 0);
        int bestCount = -1;
        const auto &counts = programNoteCounts.value(ch);
        for (auto pit = counts.cbegin(); pit != counts.cend(); ++pit) {
            if (pit.value() > bestCount) {
                bestCount = pit.value();
                bestProg = pit.key();
            }
        }
        out.dominantProgram.insert(ch, bestProg);
    }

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

QString instrumentFamilyLabel(int index) {
    if (isOb64PercussionSample(index)) return "Percussion";
    if (index == 102 || index == 103 || index == 22 || index == 23) return "Timpani / Drums";
    if (index == 21 || index == 46 || index == 70 || (index >= 24 && index <= 27) || index == 1) return "Bells / Chimes";
    if (index >= 28 && index <= 32) return "Harp / Keys";
    if (index == 34) return "Harpsichord";
    if (index >= 14 && index <= 18) return "Pizzicato";
    if (index == 47 || index == 48 || index == 12 || index == 13) return "Bass";
    if ((index >= 49 && index <= 54) || index == 71 || index == 72) return "Organ";
    if (index >= 77 && index <= 87) return "Strings";
    if (index >= 56 && index <= 60) return "Solo Strings";
    if ((index >= 88 && index <= 101) || (index >= 66 && index <= 69) ||
        index == 10 || index == 11 || (index >= 114 && index <= 118))
        return "Brass";
    if ((index >= 2 && index <= 9) || (index >= 35 && index <= 37) || index == 61) return "Woodwinds";
    if ((index >= 38 && index <= 45) || (index >= 104 && index <= 113) || index == 62 || index == 63) return "Choir / Pad";
    return "Other";
}

} // namespace

QJsonObject MidiChannelTweak::json() const {
    QJsonObject o;
    if (ob64Instrument >= 0) o["ob64Instrument"] = ob64Instrument;
    if (!autoZone) o["autoZone"] = false;
    if (volumePercent != 100) o["volumePercent"] = volumePercent;
    if (transposeSemitones != 0) o["transposeSemitones"] = transposeSemitones;
    if (panOverride >= 0) o["panOverride"] = panOverride;
    if (muted) o["muted"] = true;
    return o;
}

MidiChannelTweak MidiChannelTweak::fromJson(const QJsonObject &obj) {
    MidiChannelTweak t;
    if (obj.contains("ob64Instrument"))
        t.ob64Instrument = std::clamp(obj["ob64Instrument"].toInt(-1), -1, 123);
    t.autoZone = obj["autoZone"].toBool(true);
    t.volumePercent = std::clamp(obj["volumePercent"].toInt(100), 0, 200);
    t.transposeSemitones = std::clamp(obj["transposeSemitones"].toInt(0), -24, 24);
    if (obj.contains("panOverride"))
        t.panOverride = std::clamp(obj["panOverride"].toInt(-1), -1, 127);
    t.muted = obj["muted"].toBool(false);
    return t;
}

QJsonObject MidiCompileOptions::json() const {
    QJsonObject o{
        {"loop", loop},
        {"tempoPercent", std::clamp(tempoPercent, 50, 200)},
        {"globalTranspose", std::clamp(globalTranspose, -12, 12)},
        {"normalizeQuiet", normalizeQuiet},
    };
    if (loopStartTick >= 0)
        o["loopStartTick"] = loopStartTick;
    QJsonObject chObj;
    for (auto it = channelTweaks.cbegin(); it != channelTweaks.cend(); ++it) {
        if (!it.value().isDefault())
            chObj[QString::number(it.key())] = it.value().json();
    }
    for (auto it = channelInstrumentOverrides.cbegin(); it != channelInstrumentOverrides.cend(); ++it) {
        const QString key = QString::number(it.key());
        if (!chObj.contains(key)) {
            MidiChannelTweak tw;
            tw.ob64Instrument = std::clamp(it.value(), 0, 123);
            chObj[key] = tw.json();
        }
    }
    if (!chObj.isEmpty())
        o["channelTweaks"] = chObj;
    return o;
}

MidiCompileOptions MidiCompileOptions::fromJson(const QJsonObject &obj) {
    MidiCompileOptions o;
    if (obj.isEmpty())
        return o;
    o.loop = obj["loop"].toBool(true);
    o.loopStartTick = obj.contains("loopStartTick") ? std::max(-1, obj["loopStartTick"].toInt(-1)) : -1;
    o.tempoPercent = std::clamp(obj["tempoPercent"].toInt(100), 50, 200);
    o.globalTranspose = std::clamp(obj["globalTranspose"].toInt(0), -12, 12);
    o.normalizeQuiet = obj["normalizeQuiet"].toBool(true);
    const auto legacy = obj["channelInstrumentOverrides"].toObject();
    for (auto it = legacy.begin(); it != legacy.end(); ++it) {
        bool ok = false;
        const int ch = it.key().toInt(&ok);
        if (ok && ch >= 0 && ch < 16)
            o.channelInstrumentOverrides[ch] = std::clamp(it.value().toInt(), 0, 123);
    }
    const auto tweaks = obj["channelTweaks"].toObject();
    for (auto it = tweaks.begin(); it != tweaks.end(); ++it) {
        bool ok = false;
        const int ch = it.key().toInt(&ok);
        if (ok && ch >= 0 && ch < 16 && it.value().isObject())
            o.channelTweaks[ch] = MidiChannelTweak::fromJson(it.value().toObject());
    }
    return o;
}

QString ob64InstrumentName(int index) {
    if (index < 0 || index >= 124)
        return QString("Instrument %1").arg(index);
    auto fmt = [&](const char *label) {
        return QString("%1 · %2").arg(index, 2, 10, QChar('0')).arg(QString::fromLatin1(label));
    };
    switch (index) {
    case 0: return fmt("Ride / Crash Cymbal (Shimmer)");
    case 1: return fmt("High Metallic Bell / Shimmer");
    case 2: case 3: case 4: return fmt("Clarinet / Woodwind (auto-zone)");
    case 5: case 8: case 9: return fmt("Concert Flute (auto-zone)");
    case 6: case 7: return fmt("Low Woodwind / Bassoon");
    case 10: case 11: return fmt("Solo Trumpet / Bright Horn (auto-zone)");
    case 12: return fmt("Punchy Bass / Low Brass (auto-zone)");
    case 13: return fmt("Punchy Bass / Trombone Lead (auto-zone)");
    case 14: case 15: case 16: case 17: case 18: return fmt("Pizzicato Strings (auto-zone)");
    case 19: return fmt("Suspended Cymbal Swell");
    case 20: return fmt("Snare Roll / Cymbal Sizzle");
    case 21: return fmt("Tubular Bells / Church Chime");
    case 22: return fmt("Deep Tom / Woodblock");
    case 23: return fmt("Low Timpani / Taiko");
    case 24: case 25: case 26: case 27: return fmt("High Chime / Bell");
    case 28: case 29: case 30: case 31: case 32: return fmt("Concert Harp / Plucked Keys (auto-zone)");
    case 33: return fmt("Bass Drum / Deep Timpani Hit");
    case 34: return fmt("Harpsichord / Clavinet");
    case 35: case 36: case 37: return fmt("Bassoon / Oboe (auto-zone)");
    case 38: case 39: case 40: return fmt("Deep Male Choir \"OOH\"");
    case 41: case 42: case 44: case 45: return fmt("Warm Vocal Choir \"AAH\"");
    case 43: return fmt("Ethereal High Flute / Voice");
    case 46: return fmt("Glockenspiel / Triangle Chime");
    case 47: case 48: return fmt("Contrabass / Double Bass (auto-zone)");
    case 49: case 50: case 51: case 52: case 53: case 54: return fmt("Cathedral Pipe Organ (auto-zone)");
    case 55: return fmt("Closed Hi-Hat / Shaker");
    case 56: case 57: case 58: case 59: case 60: return fmt("Solo Violin / High Strings (auto-zone)");
    case 61: return fmt("High Flute / Piccolo");
    case 62: case 63: return fmt("Soprano Voice / Soft Lead");
    case 64: return fmt("Cymbal / Metallic Swell");
    case 65: return fmt("Crash Cymbal / Sizzle");
    case 66: return fmt("Fanfare Trumpet (auto-zone)");
    case 67: return fmt("Tuba / Low Fanfare Brass (auto-zone)");
    case 68: return fmt("Trombone / Mid Fanfare Brass (auto-zone)");
    case 69: return fmt("Fanfare Brass Section (auto-zone)");
    case 70: return fmt("High Bell / Chime");
    case 71: case 72: return fmt("Pipe Organ Pad (auto-zone)");
    case 73: return fmt("Crash / Splash Cymbal");
    case 74: return fmt("Marching Snare / Auto Drum Kit");
    case 75: return fmt("Heavy Kick / Bass Drum");
    case 76: return fmt("Short Percussion Click");
    case 77: case 78: case 82: case 83: case 84: return fmt("Orchestral Strings Low / Cello (auto-zone)");
    case 79: case 85: return fmt("Orchestral Strings Ensemble (auto-zone)");
    case 80: case 81: case 86: case 87: return fmt("Orchestral Strings Violins (auto-zone)");
    case 88: case 89: case 90: case 91: case 92: case 93: case 94:
        return fmt("Orchestral Brass / French Horn (auto-zone)");
    case 95: case 96: case 97: case 98: case 99: case 100: case 101:
        return fmt("Warm French Horn / Mellow Brass (auto-zone)");
    case 102: case 103: return fmt("Orchestral Timpani (auto-zone)");
    case 104: case 105: case 106: case 107: return fmt("Operatic Choir \"AAH\" (auto-zone)");
    case 108: case 109: case 110: case 112: case 113: return fmt("Soft Choir \"OOH\" (auto-zone)");
    case 111: return fmt("Deep Warm Pad");
    case 114: case 115: return fmt("Bright Fanfare Trumpet (auto-zone)");
    case 116: case 117: case 118: return fmt("Warm Solo Trumpet / Cornet (auto-zone)");
    case 119: return fmt("Low Tom / Soft Kick");
    case 120: return fmt("Mid Tom / Frame Drum");
    case 121: return fmt("Rimshot / Hand Clap");
    case 122: return fmt("High Tom / Bongo");
    case 123: return fmt("Woodblock / High Percussion");
    default: return QString("%1 · OB64 Bank Voice %1").arg(index, 2, 10, QChar('0'));
    }
}

Ob64InstrumentInfo ob64InstrumentInfo(int index) {
    const int i = std::clamp(index, 0, 123);
    return {i, kOb64UnityNote[i], isOb64PercussionSample(i), isInZoneFamily(i),
            ob64InstrumentName(i), instrumentFamilyLabel(i)};
}

QVector<Ob64InstrumentInfo> ob64InstrumentCatalog() {
    QVector<Ob64InstrumentInfo> out;
    out.reserve(124);
    for (int i = 0; i < 124; ++i)
        out.append(ob64InstrumentInfo(i));
    return out;
}

int defaultOb64InstrumentForGm(int gmProgram, bool percussion) {
    if (percussion || gmProgram == 127)
        return 74; // Auto Drum Kit (Kick 75, Snare 74, Rim/Clap 121, Hat 55, Crash 73, Toms 119/120/122)
    gmProgram = std::clamp(gmProgram, 0, 127);

    // 0..7 Piano / Harpsichord / Clav
    if (gmProgram == 6 || gmProgram == 7) return 34; // Harpsichord / Clavinet
    if (gmProgram < 8) return 29;                    // Piano -> Concert Harp / Plucked Keys (28..32)

    // 8..15 Chromatic Percussion
    if (gmProgram == 9 || gmProgram == 10) return 46; // Glockenspiel / Music Box
    if (gmProgram == 14) return 21;                   // Tubular Bells
    if (gmProgram < 16) return 30;                    // Celesta / Vibraphone / Marimba -> Concert Harp

    // 16..23 Organ
    if (gmProgram < 24) return 50; // Cathedral Pipe Organ (49..54)

    // 24..31 Guitar / Lute
    if (gmProgram == 28) return 18; // Muted Guitar -> Pizzicato
    if (gmProgram < 29) return 29;  // Acoustic / Clean Guitar -> Concert Harp
    if (gmProgram < 32) return 50;  // Overdriven / Distortion Guitar -> Pipe Organ / Bright Lead

    // 32..39 Bass
    if (gmProgram == 32) return 48; // Acoustic Bass -> Contrabass (48, 47)
    if (gmProgram < 40) return 12;  // Electric / Picked / Synth Bass -> Punchy Bass (12, 13)

    // 40..47 Strings & Timpani
    if (gmProgram == 45) return 18; // Pizzicato Strings (14..18)
    if (gmProgram == 46) return 29; // Orchestral Harp (28..32)
    if (gmProgram == 47) return 102;// Timpani (103, 102)
    if (gmProgram == 43) return 48; // Contrabass (48, 47)
    if (gmProgram < 48) return 79;  // Violin / Viola / Cello / Tremolo -> 11-zone Orchestral Strings

    // 48..55 Ensemble (48..51 are STRINGS, NOT Choir! 52..54 are Choir/Voice!)
    if (gmProgram <= 51) return 79; // String Ensemble 1/2, SynthStrings 1/2 -> 11-zone Orchestral Strings
    if (gmProgram == 53) return 109;// Voice Oohs -> Soft Choir "OOH" (108..113)
    if (gmProgram <= 54) return 105;// Choir Aahs, Synth Voice -> Operatic Choir "AAH" (104..107)
    if (gmProgram == 55) return 69; // Orchestra Hit -> Fanfare Brass Section

    // 56..63 Brass
    if (gmProgram == 56 || gmProgram == 59) return 114; // Trumpet -> Bright Fanfare Trumpet
    if (gmProgram == 57 || gmProgram == 58) return 90;  // Trombone / Tuba -> Orchestral Brass / Horn
    if (gmProgram == 60) return 97;                     // French Horn -> Warm French Horn
    if (gmProgram < 64) return 69;                      // Brass Section / SynthBrass -> Fanfare Brass

    // 64..71 Reed
    if (gmProgram >= 68 && gmProgram <= 70) return 36; // Oboe / English Horn / Bassoon
    if (gmProgram < 72) return 3;                      // Clarinet / Sax -> Clarinet / Woodwind

    // 72..79 Flute / Pipe
    if (gmProgram < 80) return 5; // Concert Flute (8, 9, 5)

    // 80..87 Synth Lead
    if (gmProgram < 88) return 51; // Pipe Organ / Bright Lead

    // 88..95 Synth Pad
    if (gmProgram == 91) return 109; // Pad 4 (Choir) -> Soft Choir "OOH"
    if (gmProgram < 96) return 97;   // Warm Horn / Mellow Pad

    // 96..103 Synth FX
    if (gmProgram < 104) return 71; // Pipe Organ Pad

    // 104..111 Ethnic
    if (gmProgram < 112) return 29; // Plucked Concert Harp

    // 112..119 Percussive
    if (gmProgram == 112) return 46; // Tinkle Bell -> Glockenspiel
    if (gmProgram == 115) return 123;// Woodblock
    if (gmProgram == 116 || gmProgram == 117) return 102; // Taiko / Melodic Tom -> Timpani
    if (gmProgram < 120) return 75;  // Heavy Drum

    return 74; // Sound FX / GBA Drum Kit -> Auto Drum Kit
}

QVector<MidiChannelSummary> inspectMidiChannels(const QByteArray &midiBytes) {
    const auto parsed = parseSmf(midiBytes);
    QVector<MidiChannelSummary> result;
    for (auto it = parsed.noteCounts.cbegin(); it != parsed.noteCounts.cend(); ++it) {
        const int ch = it.key();
        const int gm = parsed.dominantProgram.value(ch, parsed.firstProgram.value(ch, 0));
        const bool perc = isMidiPercussionChannel(ch, gm);
        const int ob = defaultOb64InstrumentForGm(gm, perc);
        result.append({ch, gm, it.value(), ob, parsed.minKey.value(ch, 60),
                       parsed.maxKey.value(ch, 60), perc, gmProgramName(gm, perc, ch),
                       ob64InstrumentName(ob)});
    }
    return result;
}

MidiCompileResult compileMidiToLibmus(const QByteArray &midiBytes, const MidiCompileOptions &options) {
    const auto parsed = parseSmf(midiBytes);
    MidiCompileResult result;

    // OB64 libmus v2.15 (tu_00014530.c:45) runs at 48 ticks per quarter note:
    // tempo = (bpm * 0x6000 / 120) / 60 -> 96 ticks/sec at 120 BPM (2 beats/sec) = 48 PPQN.
    constexpr double kLibmusPpqn = 48.0;
    const int tempoPercent = std::clamp(options.tempoPercent, 50, 200);
    const int globalTranspose = std::clamp(options.globalTranspose, -12, 12);
    auto scaleBpm = [&](int bpm) -> int {
        return std::clamp(int(std::llround(double(bpm) * double(tempoPercent) / 100.0)), 20, 250);
    };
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

    // Resolve per-channel tweaks (supporting both channelTweaks and legacy channelInstrumentOverrides).
    struct ResolvedChannel {
        MidiChannelTweak tweak;
        int defaultOb64 = 79;
        bool defaultPerc = false;
        bool effectivePerc = false;
        bool useAutoKit = false;
        bool followMidiProgram = true;
        int fixedOb64 = 79;
    };
    QMap<int, ResolvedChannel> chCfg;
    for (auto it = parsed.noteCounts.cbegin(); it != parsed.noteCounts.cend(); ++it) {
        const int ch = it.key();
        const int gm = parsed.dominantProgram.value(ch, parsed.firstProgram.value(ch, 0));
        const bool defaultPerc = isMidiPercussionChannel(ch, gm);
        MidiChannelTweak tw = options.channelTweaks.value(ch);
        if (tw.ob64Instrument < 0 && options.channelInstrumentOverrides.contains(ch))
            tw.ob64Instrument = std::clamp(options.channelInstrumentOverrides.value(ch), 0, 123);
        tw.volumePercent = std::clamp(tw.volumePercent, 0, 200);
        tw.transposeSemitones = std::clamp(tw.transposeSemitones, -24, 24);
        if (tw.panOverride >= 0)
            tw.panOverride = std::clamp(tw.panOverride, 0, 127);

        const bool overridden = (tw.ob64Instrument >= 0);
        const int defOb = defaultOb64InstrumentForGm(gm, defaultPerc);
        const int effOb = overridden ? std::clamp(tw.ob64Instrument, 0, 123) : defOb;
        const bool effPerc = defaultPerc ? (!overridden || isOb64PercussionSample(effOb))
                                         : (overridden && isOb64PercussionSample(effOb));
        const bool autoKit = defaultPerc && tw.autoZone && (!overridden || effOb == 74);

        ResolvedChannel rc;
        rc.tweak = tw;
        rc.defaultOb64 = defOb;
        rc.defaultPerc = defaultPerc;
        rc.effectivePerc = effPerc;
        rc.useAutoKit = autoKit;
        rc.followMidiProgram = !overridden && !defaultPerc;
        rc.fixedOb64 = effOb;
        chCfg[ch] = rc;

        result.channels.append({ch, gm, it.value(), effOb, parsed.minKey.value(ch, 60),
                                parsed.maxKey.value(ch, 60), effPerc,
                                gmProgramName(gm, defaultPerc, ch), ob64InstrumentName(effOb)});
    }

    // Normalize overall MIDI CC7 loudness cleanly for quiet GBA/SNES rips while preserving relative channel mix.
    // Computed over ALL parsed notes so muting or soloing one channel never jumps its mix volume.
    int maxNoteVol = 0;
    for (const auto &n : parsed.notes)
        maxNoteVol = std::max(maxNoteVol, n.volume);
    const double globalNormScale = (options.normalizeQuiet && maxNoteVol > 0 && maxNoteVol < 100)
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
        const auto &cfg = chCfg[rawNote.midiChannel];
        if (cfg.tweak.muted || cfg.tweak.volumePercent <= 0)
            continue;
        const int sTick = toMusTick(rawNote.startTick);
        if (sTick >= totalMusTicks)
            continue;
        const int eTick = std::min(totalMusTicks, std::max(sTick + 2, toMusTick(rawNote.endTick)));
        const int obInst = cfg.followMidiProgram
                               ? defaultOb64InstrumentForGm(rawNote.program, false)
                               : cfg.fixedOb64;
        const bool perc = cfg.effectivePerc;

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
        if (!perc) {
            scaled.key = std::clamp(rawNote.key + globalTranspose + cfg.tweak.transposeSemitones, 12, 108);
        }
        if (cfg.tweak.panOverride >= 0)
            scaled.pan = cfg.tweak.panOverride;

        // Apply global normalization + per-channel gain. Carry any >127 channel gain overflow into velocity
        // so boosting a channel above 100% produces real audible lift even when CC7 is already near 100.
        const double gain = globalNormScale * (double(cfg.tweak.volumePercent) / 100.0);
        const double rawScaledVol = double(rawNote.volume) * gain;
        if (rawScaledVol > 127.0) {
            const double overflow = rawScaledVol / 127.0;
            scaled.volume = 127;
            scaled.velocity = std::clamp(int(std::llround(double(rawNote.velocity) * overflow)), 1, 127);
        } else {
            scaled.volume = std::clamp(int(std::llround(rawScaledVol)), 1, 127);
        }

        voices[chosen].notes.append(scaled);
        voices[chosen].endMusTick = eTick;
    }

    if (voices.isEmpty()) {
        // Keep libmus valid even if every channel is temporarily muted during live preview audition.
        voices.append({0, 79, false, 0, {}});
        result.warnings << "All MIDI channels are currently muted (compiling silent placeholder).";
    }

    if (droppedNotes > 0) {
        result.warnings << QString("%1 overlapping polyphonic note(s) exceeded the 22-voice N64 budget and were dropped.")
                               .arg(droppedNotes);
    }

    // Build master track (tempo changes + loop or stop).
    QByteArray masterTrack;
    int mCursor = 0;
    int lastBpm = scaleBpm(parsed.tempos.first().bpm);
    result.initialBpm = lastBpm;
    masterTrack.append(char(0x85));
    masterTrack.append(char(lastBpm));
    int masterLoopByteOff = masterTrack.size();
    bool masterLoopSet = (loopMusTick == 0);

    for (const auto &tc : parsed.tempos) {
        const int t = std::min(totalMusTicks, toMusTick(tc.tick));
        const int bpm = scaleBpm(tc.bpm);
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
        if (bpm != lastBpm) {
            masterTrack.append(char(0x85));
            masterTrack.append(char(bpm));
            lastBpm = bpm;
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
            const auto &cfg = chCfg[n.midiChannel];
            const int chosenInst = cfg.followMidiProgram
                                       ? defaultOb64InstrumentForGm(n.program, false)
                                       : cfg.fixedOb64;
            const auto resolved = resolveOb64Note(
                chosenInst, n.key, cfg.effectivePerc, cfg.useAutoKit, cfg.tweak.autoZone);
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
                            "Mute unused channels, simplify the MIDI, or upload a WAV stream instead.")
                        .arg(song.size()));
    }

    // Estimate duration from scaled tempo map (libmus v2.15 = 48 ticks per quarter note).
    double totalSec = 0.0;
    int prevTick = 0;
    int curBpm = scaleBpm(parsed.tempos.first().bpm);
    for (const auto &tc : parsed.tempos) {
        const int t = std::min(totalMusTicks, toMusTick(tc.tick));
        if (t > prevTick)
            totalSec += double(t - prevTick) / (kLibmusPpqn * double(curBpm) / 60.0);
        prevTick = t;
        curBpm = scaleBpm(tc.bpm);
    }
    if (totalMusTicks > prevTick)
        totalSec += double(totalMusTicks - prevTick) / (kLibmusPpqn * double(curBpm) / 60.0);

    result.libmusSong = std::move(song);
    result.durationMs = int(std::llround(totalSec * 1000.0));
    result.channelCount = count;
    return result;
}

} // namespace lordly
