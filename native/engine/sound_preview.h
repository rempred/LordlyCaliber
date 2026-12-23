#pragma once
#include "engine/rom.h"
#include "engine/attack_audio.h"
#include "engine/audio_cues.h"
#include <QString>
#include <QVector>
#include <atomic>
#include <memory>
namespace lordly {
class CustomMusicLibrary;
struct SongInfo {
    int id = 0;
    QString name;
    QString context;
    bool empty = false;
};
struct SoundPart {
    int tick = 0, voice = 0; // Native audio clock: 60 ticks/second, unlike effect ticks.
    quint32 sampleRomOffset = 0;
    QByteArray pcm; // Stereo 32 kHz, starts at this part's first sample (no leading silence).
    QByteArray state; // Qualified pre-update native channel state + note identity.
};
struct SoundPreview {
    QByteArray pcm; // Interleaved little-endian signed 16-bit stereo, 32 kHz.
    int voices = 0, ticks = 0;
    bool limited = false;
    int unresolved = 0;
    QVector<SoundPart> parts;
};
QVector<SongInfo> songCatalog();
QString songLabel(int songId, const CustomMusicLibrary *custom = nullptr);

// Reusable native libmus audio machine for live BGM + SFX streaming (e.g., Cutscene Preview,
// Stage Map BGM auditioning, Battle BGM auditioning, and lossless WAV export).
class LibmusAudioSession {
  public:
    explicit LibmusAudioSession(const Rom &rom, const CustomMusicLibrary *custom = nullptr);
    ~LibmusAudioSession();
    LibmusAudioSession(const LibmusAudioSession &) = delete;
    LibmusAudioSession &operator=(const LibmusAudioSession &) = delete;

    void playSong(int songId, int fadeFrames = 0);
    void stopSong(int fadeFrames = 0);
    void playSfx(int request);
    void stopAll();
    void setChannelGain(double songGain, double sfxGain);
    QByteArray stepTicks(int ticks);
    int activeVoiceCount() const;
    int currentSongId() const;
    int songLoopHits() const;
    bool songSequencerActive() const;
    void resetLoopCounter();

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Original libmus scheduling, sample selection and modulation; host dry mixer.
SoundPreview renderSongPreview(const Rom &, int songId, int durationMs = 15000,
                               const std::shared_ptr<std::atomic_bool> &cancel = {});
SoundPreview renderSoundPreview(const Rom &, int request,
                                const std::shared_ptr<std::atomic_bool> &cancel = {}, bool parts = false);
SoundPreview renderImportedSoundPreview(const Rom &,const AttackSound &,
                                const std::shared_ptr<std::atomic_bool> &cancel = {}, bool parts = false);
SoundPreview renderAuthoredSound(const Rom &, const AttackSound &, int variant = 1,
                                const std::shared_ptr<std::atomic_bool> &cancel = {}, bool parts = true);
SoundPreview renderSoundTimeline(const Rom &, const QVector<AudioCue> &, int visualTicks,
                                const std::shared_ptr<std::atomic_bool> &cancel = {}, bool parts = false);
} // namespace lordly
