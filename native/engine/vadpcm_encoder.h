#pragma once
#include <QByteArray>
#include <QString>
#include <QVector>
#include <array>
#include <cstdint>

namespace lordly {

struct VadpcmEncoded {
    QByteArray frames;                // 9 bytes per 16-sample frame
    int sampleCount = 0;              // padded multiple of 16
    int order = 2;
    int predictorCount = 4;
    std::array<qint16, 64> codebook{}; // order * predictorCount * 8
    bool hasLoop = false;
    int loopStart = 0;                // multiple of 16 samples
    int loopEnd = 0;                  // multiple of 16 samples
    std::array<qint16, 16> loopState{};
};

struct DecodedWavAudio {
    QVector<qint16> left;
    QVector<qint16> right;            // empty if mono requested
    int sampleRate = 22050;
    bool stereo = true;
    int durationMs = 0;
    bool hasSmplLoop = false;
    int smplLoopStartMs = 0;
    int smplLoopEndMs = 0;
};

// Encodes mono 16-bit signed PCM into N64 Order-2 4-predictor VADPCM frames,
// matching third_party/vadpcm/codec/decode.c bit-for-bit.
VadpcmEncoded encodeVadpcmMono(const QVector<qint16> &pcm, bool loop = true,
                               int loopStartSample = 0, int loopEndSample = 0);

// Decodes an input WAV file (8/16/24/32-bit PCM or 32-bit float, mono or stereo, any sample rate)
// and resamples cleanly to targetSampleRate (16000, 22050, or 32000 Hz).
DecodedWavAudio loadWavForN64(const QByteArray &wavBytes, int targetSampleRate = 22050,
                              bool targetStereo = true);

} // namespace lordly
