#pragma once
#include "engine/rom.h"
#include "engine/vadpcm_encoder.h"
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QVector>

namespace lordly {

enum class CustomTrackKind { VadpcmStream, LibmusMidi };

struct CustomTrackEntry {
    int slot = -1; // 0..65 replaces retail slot, 66..127 adds custom track
    QString name;
    CustomTrackKind kind = CustomTrackKind::VadpcmStream;
    int volume = 100;       // 0..150 percent relative to retail song volume (26624)
    int sampleRate = 22050; // VadpcmStream only: 16000, 22050, or 32000
    bool stereo = true;     // VadpcmStream only
    bool loop = true;
    int loopStartMs = 0;
    int loopEndMs = 0;
    int durationMs = 0;
    QByteArray payload;     // LCBGM1 container (VadpcmStream) or raw libmus v2.15 binary (LibmusMidi)
    QByteArray midiSource;  // Optional original .mid bytes (stored in .lcproject only, never ROM)
    QJsonObject midiTweaks; // Optional MidiCompileOptions JSON (stored in .lcproject only, never ROM)

    bool hasMidiSource() const { return kind == CustomTrackKind::LibmusMidi && !midiSource.isEmpty(); }
    bool operator==(const CustomTrackEntry &) const = default;
    QJsonObject json() const;
    // ROM-comparable projection omitting .lcproject-only authoring metadata (midiSource, midiTweaks).
    QJsonObject romComparableJson() const;
    static CustomTrackEntry fromJson(int slot, const QJsonObject &obj);
};

struct UnpackedLcBgmStream {
    QByteArray headerAndSong; // PtrTablesV2 + ALADPCMBook + ALADPCMLoop + trigger MusSong (DMA'd to D_800EBB00)
    QByteArray streamFrames;  // VADPCM frames (L [+ R]) streamed directly from cartridge ROM
    quint16 songRelOffset = 0;
    int sampleRate = 22050;
    bool stereo = true;
    bool loop = true;
    int durationMs = 0;
};

struct CustomMusicRomLayout {
    quint32 tableRomOffset = 0;
    quint32 totalSpanStart = 0;
    quint32 totalSpanBytes = 0;
    QJsonObject manifestMeta; // Stored in ShiftableManifest::customMusic for reopen round-trip
};

class CustomMusicLibrary {
  public:
    static constexpr int maxSlots = 128;
    static constexpr int firstAddedSlot = 66;
    static constexpr quint64 romCeilingBytes = 0x04000000ULL; // 64 MiB max N64 cart size

    static CustomMusicLibrary load(const Rom &rom);

    // Builds an LCBGM1 streaming payload from WAV file bytes.
    static CustomTrackEntry importWav(int slot, const QString &name, const QByteArray &wavBytes,
                                      int targetSampleRate = 22050, bool stereo = true,
                                      bool loop = true, int loopStartMs = 0, int loopEndMs = 0,
                                      int volume = 100);

    // Builds a native libmus v2.15 entry from a compiled MIDI binary, optionally retaining the
    // original .mid bytes and mix tweaks for non-destructive re-editing in the MIDI Studio.
    static CustomTrackEntry importCompiledMidi(int slot, const QString &name,
                                               const QByteArray &libmusSong, int durationMs,
                                               bool loop = true, int volume = 100,
                                               const QByteArray &midiSource = {},
                                               const QJsonObject &midiTweaks = {});

    // Unpacks an LCBGM1 streaming payload into its RAM header+song and ROM VADPCM stream.
    static UnpackedLcBgmStream unpackStream(const QByteArray &payload);

    // Builds the LCBGM1 container bytes from encoded mono (L) and optional right (R) VADPCM tracks.
    static QByteArray packStream(const VadpcmEncoded &left, const VadpcmEncoded *right,
                                 int sampleRate, bool loop, int durationMs);

    bool isEmpty() const { return tracks_.isEmpty(); }
    bool modified() const { return tracks_ != loaded_; }
    const QMap<int, CustomTrackEntry> &tracks() const { return tracks_; }
    bool contains(int slot) const { return tracks_.contains(slot); }
    const CustomTrackEntry *track(int slot) const;
    int nextAvailableSlot() const;
    void setTrack(const CustomTrackEntry &entry);
    void removeTrack(int slot);
    void clear() { tracks_.clear(); }

    quint64 totalPayloadBytes() const;
    QJsonObject json() const;
    QJsonObject romComparableJson() const;
    void apply(const QJsonObject &obj);

    // Appends all custom track blobs + the 128-entry LcBgmEntry[128] directory to image tail
    // (>= 0x2800000, verified <= 64 MiB). Returns the ROM offset of LcBgmEntry[0].
    CustomMusicRomLayout appendToRom(QByteArray &image) const;

    bool operator==(const CustomMusicLibrary &other) const { return tracks_ == other.tracks_; }

  private:
    QMap<int, CustomTrackEntry> tracks_;
    QMap<int, CustomTrackEntry> loaded_;
};

} // namespace lordly
