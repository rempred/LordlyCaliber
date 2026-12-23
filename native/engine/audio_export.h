#pragma once
#include "engine/rom.h"
#include <QByteArray>
#include <QString>
#include <atomic>
#include <functional>
#include <memory>

namespace lordly {

class CustomMusicLibrary;

struct WavExportOptions {
    int sampleRate = 32000; // 32000 (native N64 DAC), 44100, or 48000 Hz
    int loops = 2;          // 1..5 full loops before fade-out on looping tracks
    int fadeSeconds = 5;    // 0..15 second cosine fade-out on looping tracks
    int maxSeconds = 600;   // hard safety ceiling (10 minutes)
};

struct WavExportResult {
    QByteArray wavBytes;
    int durationMs = 0;
    int sampleRate = 32000;
    bool looped = false;
};

// Encodes interleaved 16-bit signed stereo PCM at 32000 Hz into a lossless RIFF/WAVE file,
// optionally resampling cleanly to 44100 Hz or 48000 Hz.
QByteArray encodeWavPcm16Stereo(const QByteArray &pcmStereo32k, int targetSampleRate = 32000);

// Renders any retail (0..65) or custom (66..127) music track through the native libmus engine
// into lossless 16-bit signed stereo PCM WAV bytes, respecting loop boundaries and one-shot tails.
WavExportResult renderTrackToWav(
    const Rom &rom, int songId, const WavExportOptions &options = {},
    const CustomMusicLibrary *custom = nullptr,
    const std::shared_ptr<std::atomic_bool> &cancel = {},
    const std::function<void(int currentTicks, int estimatedTicks)> &progress = {});

// Sanitizes a track title into a portable filename stem.
QString sanitizeTrackFilename(int songId, const QString &name);

// Batch exports all non-empty retail and custom tracks into outputDir as lossless .wav files.
// Returns the number of tracks written (stops early if cancel becomes true).
int exportAllTracksToFolder(
    const Rom &rom, const QString &outputDir, const WavExportOptions &options = {},
    const CustomMusicLibrary *custom = nullptr,
    const std::shared_ptr<std::atomic_bool> &cancel = {},
    const std::function<void(int completed, int total, const QString &trackLabel)> &progress = {});

} // namespace lordly
