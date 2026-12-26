#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

namespace lordly {

struct Ob64InstrumentInfo {
    int index = 0;        // 0..123
    int unityNote = 60;   // MIDI note where pitch ratio == 1.0
    bool percussion = false;
    bool autoZoned = false;
    QString name;         // Semantic display name (e.g. "79 · Orchestral Strings (auto-zone)")
    QString family;       // Grouping label (Strings, Brass, Bass, Organ, Percussion, etc.)
};

struct MidiChannelSummary {
    int midiChannel = 0;    // 0..15 (9 = GM percussion)
    int gmProgram = 0;      // 0..127 (dominant GM program by note count)
    int noteCount = 0;
    int ob64Instrument = 0; // 0..123 resolved OB64 bgmBank instrument
    int minKey = 60;        // Lowest MIDI note observed on this channel
    int maxKey = 60;        // Highest MIDI note observed on this channel
    bool isPercussion = false;
    QString gmName;
    QString ob64Name;
};

struct MidiChannelTweak {
    int ob64Instrument = -1;    // -1 = Auto (follow MIDI GM program), 0..123 = fixed OB64 voice
    bool autoZone = true;       // Auto-pick octave zone in multi-sample families & GM drum kit
    int volumePercent = 100;    // 0..200% relative channel gain
    int transposeSemitones = 0; // -24..+24 semitones (melodic channels only)
    int panOverride = -1;       // -1 = follow MIDI pan, 0..127 = fixed Left..Center..Right
    bool muted = false;

    bool isDefault() const {
        return ob64Instrument < 0 && autoZone && volumePercent == 100 &&
               transposeSemitones == 0 && panOverride < 0 && !muted;
    }
    bool operator==(const MidiChannelTweak &) const = default;
    QJsonObject json() const;
    static MidiChannelTweak fromJson(const QJsonObject &obj);
};

struct MidiCompileOptions {
    bool loop = true;
    int loopStartTick = -1;     // -1 = auto (0 or MIDI marker)
    int tempoPercent = 100;     // 50..200% tempo scaling without changing pitch
    int globalTranspose = 0;    // -12..+12 semitones (melodic channels only)
    bool normalizeQuiet = true; // Auto-boost quiet GBA/SNES CC7 levels while preserving mix balance
    QMap<int, int> channelInstrumentOverrides; // Legacy shorthand: midiChannel -> 0..123
    QMap<int, MidiChannelTweak> channelTweaks; // Full per-channel mix tweaks

    bool operator==(const MidiCompileOptions &) const = default;
    QJsonObject json() const;
    static MidiCompileOptions fromJson(const QJsonObject &obj);
};

struct MidiCompileResult {
    QByteArray libmusSong; // Native libmus v2.15 binary song (<= 40 KiB)
    int durationMs = 0;
    int initialBpm = 120;
    int channelCount = 0;
    QVector<MidiChannelSummary> channels;
    QStringList warnings;
};

// Returns descriptive, ear-verified names for OB64's 124 bgmBank (0x2B8BA0) sample slots.
QString ob64InstrumentName(int index);

// Returns full metadata for an OB64 bgmBank sample slot (0..123).
Ob64InstrumentInfo ob64InstrumentInfo(int index);

// Returns all 124 OB64 bgmBank sample slot metadata records.
QVector<Ob64InstrumentInfo> ob64InstrumentCatalog();

// Default General MIDI program (0..127) -> OB64 bgmBank index (0..123).
int defaultOb64InstrumentForGm(int gmProgram, bool percussion = false);

// Inspects a Standard MIDI File (.mid, Format 0 or 1) without compiling.
QVector<MidiChannelSummary> inspectMidiChannels(const QByteArray &midiBytes);

// Compiles a Standard MIDI File (.mid) into a native OB64 libmus v2.15 song binary
// targeting OB64's built-in 124-instrument bgmBank (fits inside D_800EBB00, <= 40 KiB).
MidiCompileResult compileMidiToLibmus(const QByteArray &midiBytes,
                                      const MidiCompileOptions &options = {});

} // namespace lordly
