#include "engine/vadpcm_encoder.h"
#include "engine/rom.h"
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace lordly {
namespace {

inline int clamp16(int x) {
    return x < -32768 ? -32768 : (x > 32767 ? 32767 : x);
}

// Universal 4-predictor Order-2 N64 music codebook (a1, a2 in Q11):
//   0: (0, 0)       - zero prediction for transients/percussion/silence
//   1: (1920, 0)    - 1st-order 0.9375 for bass/pads
//   2: (3686, -1740)- 2nd-order 1.80, -0.85 for smooth melodic/orchestral music
//   3: (2765, -922) - 2nd-order 1.35, -0.45 for bright strings/brass/vocals
std::array<qint16, 64> buildMusicCodebook() {
    static constexpr std::array<std::pair<int, int>, 4> kFilters{{
        {0, 0},
        {1920, 0},
        {3686, -1740},
        {2765, -922},
    }};
    std::array<qint16, 64> book{};
    for (int p = 0; p < 4; ++p) {
        const double a1 = kFilters[p].first / 2048.0;
        const double a2 = kFilters[p].second / 2048.0;
        double r0[8]{};
        double r1[8]{};
        r0[0] = a2;
        r0[1] = a1 * r0[0];
        r1[0] = a1;
        r1[1] = a1 * r1[0] + a2;
        for (int i = 2; i < 8; ++i) {
            r0[i] = a1 * r0[i - 1] + a2 * r0[i - 2];
            r1[i] = a1 * r1[i - 1] + a2 * r1[i - 2];
        }
        for (int i = 0; i < 8; ++i) {
            book[p * 16 + i] = qint16(clamp16(int(std::llround(r0[i] * 2048.0))));
            book[p * 16 + 8 + i] = qint16(clamp16(int(std::llround(r1[i] * 2048.0))));
        }
    }
    return book;
}

// Evaluates one 16-sample frame with predictor p and scaling s using the exact
// integer decoder loop from third_party/vadpcm/codec/decode.c.
qint64 encodeFrameTrial(const qint16 *src16, const qint16 *pred0, const qint16 *pred1,
                        const std::array<qint16, 8> &initState, int scaling,
                        uint8_t outNibbles[8], std::array<qint16, 8> &outState,
                        qint16 outDecoded[16]) {
    std::array<qint16, 8> state = initState;
    const int step = 1 << scaling;
    qint64 sse = 0;
    for (int vec = 0; vec < 2; ++vec) {
        qint32 acc[8]{};
        const int s6 = state[6];
        const int s7 = state[7];
        for (int i = 0; i < 8; ++i)
            acc[i] = s6 * pred0[i] + s7 * pred1[i];
        int q[8]{};
        for (int k = 0; k < 8; ++k) {
            const int target = src16[vec * 8 + k];
            const int predicted = acc[k] >> 11;
            const double raw = double(target - predicted) / double(step);
            int bestQ = std::clamp(int(std::llround(raw)), -8, 7);
            // Check neighboring integer nibble to minimize exact post-shift error.
            int bestErr = std::abs(clamp16((acc[k] + (bestQ * step) * 2048) >> 11) - target);
            for (int dq : {-1, 1}) {
                const int cand = bestQ + dq;
                if (cand < -8 || cand > 7)
                    continue;
                const int dec = clamp16((acc[k] + (cand * step) * 2048) >> 11);
                const int err = std::abs(dec - target);
                if (err < bestErr) {
                    bestErr = err;
                    bestQ = cand;
                }
            }
            q[k] = bestQ;
            const int residual = bestQ * step;
            acc[k] += residual * 2048;
            for (int i = 0; i < 7 - k; ++i)
                acc[k + 1 + i] += residual * pred1[i];
        }
        for (int i = 0; i < 8; ++i) {
            const int sample = clamp16(acc[i] >> 11);
            state[i] = qint16(sample);
            outDecoded[vec * 8 + i] = qint16(sample);
            const qint64 d = qint64(sample) - qint64(src16[vec * 8 + i]);
            sse += d * d;
        }
        for (int i = 0; i < 4; ++i) {
            outNibbles[vec * 4 + i] = uint8_t(((q[2 * i] & 0xF) << 4) | (q[2 * i + 1] & 0xF));
        }
    }
    outState = state;
    return sse;
}

int estimateScaling(const qint16 *src16, const qint16 *pred0, const qint16 *pred1,
                    const std::array<qint16, 8> &initState) {
    int maxErr = 0;
    std::array<qint16, 8> st = initState;
    for (int vec = 0; vec < 2; ++vec) {
        qint32 acc[8]{};
        for (int i = 0; i < 8; ++i)
            acc[i] = st[6] * pred0[i] + st[7] * pred1[i];
        for (int k = 0; k < 8; ++k) {
            const int err = src16[vec * 8 + k] - (acc[k] >> 11);
            maxErr = std::max(maxErr, std::abs(err));
            acc[k] += err * 2048;
            for (int i = 0; i < 7 - k; ++i)
                acc[k + 1 + i] += err * pred1[i];
        }
        for (int i = 0; i < 8; ++i)
            st[i] = src16[vec * 8 + i];
    }
    int s = 0;
    while (s < 12 && (7 << s) < maxErr)
        ++s;
    return s;
}

QVector<qint16> resampleMonoHermite(const QVector<double> &src, int srcRate, int dstRate) {
    if (src.isEmpty())
        return {};
    if (srcRate == dstRate) {
        QVector<qint16> out(src.size());
        for (qsizetype i = 0; i < src.size(); ++i)
            out[i] = qint16(clamp16(int(std::llround(src[i] * 32767.0))));
        return out;
    }
    const double ratio = double(srcRate) / double(dstRate);
    const qsizetype dstLen = qsizetype(std::llround(double(src.size()) * double(dstRate) / double(srcRate)));
    if (dstLen <= 0)
        return {};
    QVector<qint16> out(dstLen);
    auto at = [&](qsizetype idx) -> double {
        return src[std::clamp<qsizetype>(idx, 0, src.size() - 1)];
    };
    for (qsizetype i = 0; i < dstLen; ++i) {
        const double pos = double(i) * ratio;
        const qsizetype idx = qsizetype(std::floor(pos));
        const double t = pos - double(idx);
        const double t2 = t * t;
        const double t3 = t2 * t;
        const double y0 = at(idx - 1), y1 = at(idx), y2 = at(idx + 1), y3 = at(idx + 2);
        const double val = y1 + 0.5 * (y2 - y0) * t +
                           (y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3) * t2 +
                           (0.5 * (y3 - y0) + 1.5 * (y1 - y2)) * t3;
        out[i] = qint16(clamp16(int(std::llround(val * 32767.0))));
    }
    return out;
}

} // namespace

VadpcmEncoded encodeVadpcmMono(const QVector<qint16> &pcm, bool loop,
                               int loopStartSample, int loopEndSample) {
    if (pcm.isEmpty())
        throw Error("Cannot encode empty audio stream to VADPCM");
    VadpcmEncoded out;
    out.order = 2;
    out.predictorCount = 4;
    out.codebook = buildMusicCodebook();

    const int paddedSamples = ((int(pcm.size()) + 15) / 16) * 16;
    const int frameCount = paddedSamples / 16;
    out.sampleCount = paddedSamples;
    out.frames.resize(frameCount * 9);

    int clampedLoopStart = 0;
    int clampedLoopEnd = paddedSamples;
    if (loop) {
        clampedLoopStart = std::clamp((loopStartSample / 16) * 16, 0, std::max(0, paddedSamples - 16));
        if (loopEndSample > clampedLoopStart + 16 && loopEndSample <= paddedSamples)
            clampedLoopEnd = (loopEndSample / 16) * 16;
        else
            clampedLoopEnd = paddedSamples;
        out.hasLoop = true;
        out.loopStart = clampedLoopStart;
        out.loopEnd = clampedLoopEnd;
    }

    const int loopStartFrame = clampedLoopStart / 16;
    std::array<qint16, 8> state{};
    qint16 framePcm[16]{};

    for (int f = 0; f < frameCount; ++f) {
        const int base = f * 16;
        for (int i = 0; i < 16; ++i)
            framePcm[i] = (base + i < pcm.size()) ? pcm[base + i] : 0;

        qint64 bestSse = std::numeric_limits<qint64>::max();
        int bestPred = 0;
        int bestScale = 0;
        uint8_t bestNibbles[8]{};
        std::array<qint16, 8> bestState{};
        qint16 bestDecoded[16]{};

        for (int p = 0; p < 4; ++p) {
            const qint16 *pred0 = out.codebook.data() + p * 16;
            const qint16 *pred1 = out.codebook.data() + p * 16 + 8;
            const int est = estimateScaling(framePcm, pred0, pred1, state);
            const int sMin = std::max(0, est - 1);
            const int sMax = std::min(12, est + 1);
            for (int s = sMin; s <= sMax; ++s) {
                uint8_t candNibbles[8]{};
                std::array<qint16, 8> candState{};
                qint16 candDecoded[16]{};
                const qint64 sse = encodeFrameTrial(framePcm, pred0, pred1, state, s,
                                                    candNibbles, candState, candDecoded);
                if (sse < bestSse) {
                    bestSse = sse;
                    bestPred = p;
                    bestScale = s;
                    std::memcpy(bestNibbles, candNibbles, 8);
                    bestState = candState;
                    std::memcpy(bestDecoded, candDecoded, sizeof(bestDecoded));
                    if (bestSse == 0)
                        break;
                }
            }
            if (bestSse == 0)
                break;
        }

        uint8_t *dst = reinterpret_cast<uint8_t *>(out.frames.data()) + f * 9;
        dst[0] = uint8_t(((bestScale & 0xF) << 4) | (bestPred & 0xF));
        std::memcpy(dst + 1, bestNibbles, 8);
        state = bestState;

        if (out.hasLoop && loopStartFrame > 0 && f + 1 == loopStartFrame) {
            for (int i = 0; i < 16; ++i)
                out.loopState[i] = bestDecoded[i];
        }
    }
    return out;
}

DecodedWavAudio loadWavForN64(const QByteArray &wavBytes, int targetSampleRate, bool targetStereo) {
    if (targetSampleRate != 16000 && targetSampleRate != 22050 && targetSampleRate != 32000)
        throw Error("Target N64 sample rate must be 16000, 22050, or 32000 Hz");
    if (wavBytes.size() < 44 || wavBytes.mid(0, 4) != "RIFF" || wavBytes.mid(8, 4) != "WAVE")
        throw Error("Unsupported audio file: expected a RIFF/WAVE (.wav) file");

    int audioFormat = 0;
    int channels = 0;
    int srcSampleRate = 0;
    int bitsPerSample = 0;
    qsizetype dataOffset = -1;
    qsizetype dataSize = 0;
    bool hasSmpl = false;
    quint32 smplLoopStart = 0;
    quint32 smplLoopEnd = 0;

    qsizetype pos = 12;
    while (pos + 8 <= wavBytes.size()) {
        const QByteArray id = wavBytes.mid(pos, 4);
        const quint32 chunkSize = qFromLittleEndian<quint32>(wavBytes.constData() + pos + 4);
        pos += 8;
        if (pos + qsizetype(chunkSize) > wavBytes.size())
            break;
        if (id == "fmt " && chunkSize >= 16) {
            audioFormat = qFromLittleEndian<quint16>(wavBytes.constData() + pos + 0);
            channels = qFromLittleEndian<quint16>(wavBytes.constData() + pos + 2);
            srcSampleRate = int(qFromLittleEndian<quint32>(wavBytes.constData() + pos + 4));
            bitsPerSample = qFromLittleEndian<quint16>(wavBytes.constData() + pos + 14);
            // WAVE_FORMAT_EXTENSIBLE (0xFFFE) stores actual subformat tag at offset +24.
            if (audioFormat == 0xFFFE && chunkSize >= 40)
                audioFormat = qFromLittleEndian<quint16>(wavBytes.constData() + pos + 24);
        } else if (id == "data") {
            dataOffset = pos;
            dataSize = qsizetype(chunkSize);
        } else if (id == "smpl" && chunkSize >= 60) {
            const quint32 numLoops = qFromLittleEndian<quint32>(wavBytes.constData() + pos + 28);
            if (numLoops >= 1) {
                smplLoopStart = qFromLittleEndian<quint32>(wavBytes.constData() + pos + 44);
                smplLoopEnd = qFromLittleEndian<quint32>(wavBytes.constData() + pos + 48);
                if (smplLoopEnd > smplLoopStart)
                    hasSmpl = true;
            }
        }
        pos += qsizetype(chunkSize) + (chunkSize & 1U);
    }

    if (dataOffset < 0 || dataSize <= 0 || channels < 1 || channels > 8 ||
        srcSampleRate < 8000 || srcSampleRate > 192000)
        throw Error("Invalid or unsupported WAV format header");
    const bool isPcm = (audioFormat == 1);
    const bool isFloat = (audioFormat == 3 && bitsPerSample == 32);
    if ((!isPcm && !isFloat) ||
        (isPcm && bitsPerSample != 8 && bitsPerSample != 16 && bitsPerSample != 24 && bitsPerSample != 32))
        throw Error("Unsupported WAV encoding: expected uncompressed PCM (8/16/24/32-bit) or 32-bit float");

    const int bytesPerSample = bitsPerSample / 8;
    const int frameBytes = channels * bytesPerSample;
    const qsizetype frameCount = dataSize / frameBytes;
    if (frameCount <= 0)
        throw Error("WAV file contains no audio samples");
    if (frameCount > qsizetype(srcSampleRate) * 900)
        throw Error("WAV track exceeds the 15-minute maximum length");

    QVector<double> srcL(frameCount);
    QVector<double> srcR(targetStereo ? frameCount : 0);
    const auto *raw = reinterpret_cast<const uint8_t *>(wavBytes.constData() + dataOffset);

    auto readSample = [&](const uint8_t *p) -> double {
        if (isFloat) {
            float v = 0.0f;
            std::memcpy(&v, p, 4);
            return std::clamp(double(v), -1.0, 1.0);
        }
        if (bitsPerSample == 8)
            return (double(p[0]) - 128.0) / 128.0;
        if (bitsPerSample == 16)
            return double(qFromLittleEndian<qint16>(p)) / 32768.0;
        if (bitsPerSample == 24) {
            qint32 v = qint32(p[0]) | (qint32(p[1]) << 8) | (qint32(p[2]) << 16);
            if (v & 0x800000) v |= ~0xFFFFFF;
            return double(v) / 8388608.0;
        }
        return double(qFromLittleEndian<qint32>(p)) / 2147483648.0;
    };

    for (qsizetype i = 0; i < frameCount; ++i) {
        const uint8_t *f = raw + i * frameBytes;
        const double ch0 = readSample(f);
        const double ch1 = (channels >= 2) ? readSample(f + bytesPerSample) : ch0;
        if (targetStereo) {
            srcL[i] = ch0;
            srcR[i] = ch1;
        } else {
            srcL[i] = 0.5 * (ch0 + ch1);
        }
    }

    DecodedWavAudio out;
    out.sampleRate = targetSampleRate;
    out.stereo = targetStereo;
    out.left = resampleMonoHermite(srcL, srcSampleRate, targetSampleRate);
    if (targetStereo)
        out.right = resampleMonoHermite(srcR, srcSampleRate, targetSampleRate);
    out.durationMs = int((qint64(out.left.size()) * 1000LL) / targetSampleRate);
    if (hasSmpl) {
        out.hasSmplLoop = true;
        out.smplLoopStartMs = int((qint64(smplLoopStart) * 1000LL) / srcSampleRate);
        out.smplLoopEndMs = int((qint64(smplLoopEnd) * 1000LL) / srcSampleRate);
    }
    return out;
}

} // namespace lordly
