#pragma once
#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVector>

namespace lordly {

struct MidiChannelSummary {
    int midiChannel = 0;    // 0..15 (9 = GM percussion)
    int gmProgram = 0;      // 0..127
    int noteCount = 0;
    int ob64Instrument = 0; // 0..123 in OB64 bgmBank
    QString gmName;
    QString ob64Name;
};

struct MidiCompileOptions {
    bool loop = true;
    int loopStartTick = -1; // -1 = auto (0 or MIDI marker)
    QMap<int, int> channelInstrumentOverrides; // midiChannel -> OB64 bgmBank index (0..123)
};

struct MidiCompileResult {
    QByteArray libmusSong; // Native libmus v2.15 binary song (<= 40 KiB)
    int durationMs = 0;
    int initialBpm = 120;
    int channelCount = 0;
    QVector<MidiChannelSummary> channels;
    QStringList warnings;
};

// Returns descriptive names for OB64's 124 bgmBank (0x2B8BA0) sample slots.
QString ob64InstrumentName(int index);

// Default General MIDI program (0..127) -> OB64 bgmBank index (0..123).
int defaultOb64InstrumentForGm(int gmProgram, bool percussion = false);

// Inspects a Standard MIDI File (.mid, Format 0 or 1) without compiling.
QVector<MidiChannelSummary> inspectMidiChannels(const QByteArray &midiBytes);

// Compiles a Standard MIDI File (.mid) into a native OB64 libmus v2.15 song binary
// targeting OB64's built-in 124-instrument bgmBank (fits inside D_800EBB00, <= 40 KiB).
MidiCompileResult compileMidiToLibmus(const QByteArray &midiBytes,
                                      const MidiCompileOptions &options = {});

} // namespace lordly
