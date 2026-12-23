#include "engine/audio_export.h"
#include "engine/sound_preview.h"
#include <QDir>
#include <QFile>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace lordly {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kNativeSampleRate = 32000;

QByteArray resampleStereoHermite(const QByteArray &pcm32k, int targetRate) {
    const qsizetype srcFrames = pcm32k.size() / 4;
    if (srcFrames <= 0 || targetRate == kNativeSampleRate)
        return pcm32k;
    const double ratio = double(kNativeSampleRate) / double(targetRate);
    const qsizetype dstFrames = qsizetype(std::llround(double(srcFrames) * double(targetRate) / double(kNativeSampleRate)));
    if (dstFrames <= 0)
        return {};
    const auto *src = reinterpret_cast<const qint16 *>(pcm32k.constData());
    QByteArray out(dstFrames * 4, Qt::Uninitialized);
    auto *dst = reinterpret_cast<qint16 *>(out.data());
    auto sampleAt = [&](qsizetype frame, int ch) -> double {
        const qsizetype clamped = std::clamp<qsizetype>(frame, 0, srcFrames - 1);
        return double(qFromLittleEndian<qint16>(src[clamped * 2 + ch]));
    };
    for (qsizetype i = 0; i < dstFrames; ++i) {
        const double pos = double(i) * ratio;
        const qsizetype idx = qsizetype(std::floor(pos));
        const double t = pos - double(idx);
        const double t2 = t * t;
        const double t3 = t2 * t;
        for (int ch = 0; ch < 2; ++ch) {
            const double y0 = sampleAt(idx - 1, ch);
            const double y1 = sampleAt(idx, ch);
            const double y2 = sampleAt(idx + 1, ch);
            const double y3 = sampleAt(idx + 2, ch);
            // 4-point Catmull-Rom / Hermite interpolation for clean audio resampling.
            const double c0 = y1;
            const double c1 = 0.5 * (y2 - y0);
            const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
            const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            const double val = c0 + c1 * t + c2 * t2 + c3 * t3;
            dst[i * 2 + ch] = qToLittleEndian<qint16>(qint16(std::clamp(std::llround(val), -32768LL, 32767LL)));
        }
    }
    return out;
}

bool chunkIsSilent(const QByteArray &pcm) {
    const qsizetype samples = pcm.size() / 2;
    const auto *data = reinterpret_cast<const qint16 *>(pcm.constData());
    for (qsizetype i = 0; i < samples; ++i) {
        if (std::abs(int(qFromLittleEndian<qint16>(data[i]))) > 2)
            return false;
    }
    return true;
}

void applyCosineFadeOut(QByteArray &pcm, qsizetype startFrame, qsizetype fadeFrames) {
    const qsizetype totalFrames = pcm.size() / 4;
    if (fadeFrames <= 0 || startFrame >= totalFrames)
        return;
    const qsizetype endFrame = std::min(totalFrames, startFrame + fadeFrames);
    const qsizetype actualFrames = endFrame - startFrame;
    auto *samples = reinterpret_cast<qint16 *>(pcm.data());
    for (qsizetype i = 0; i < actualFrames; ++i) {
        const double u = double(i) / double(actualFrames);
        const double gain = 0.5 * (1.0 + std::cos(kPi * u));
        const qsizetype f = startFrame + i;
        for (int ch = 0; ch < 2; ++ch) {
            const double s = double(qFromLittleEndian<qint16>(samples[f * 2 + ch])) * gain;
            samples[f * 2 + ch] = qToLittleEndian<qint16>(qint16(std::clamp(std::llround(s), -32768LL, 32767LL)));
        }
    }
}

} // namespace

QByteArray encodeWavPcm16Stereo(const QByteArray &pcmStereo32k, int targetSampleRate) {
    if (targetSampleRate != 32000 && targetSampleRate != 44100 && targetSampleRate != 48000)
        throw Error("Unsupported WAV sample rate (expected 32000, 44100, or 48000 Hz)");
    if (pcmStereo32k.size() % 4 != 0)
        throw Error("PCM stereo buffer size must be a multiple of 4 bytes");
    const QByteArray payload = (targetSampleRate == kNativeSampleRate)
                                   ? pcmStereo32k
                                   : resampleStereoHermite(pcmStereo32k, targetSampleRate);
    const quint32 dataSize = quint32(payload.size());
    const quint32 riffSize = 36U + dataSize;
    const quint32 byteRate = quint32(targetSampleRate) * 4U;

    QByteArray wav;
    wav.reserve(44 + payload.size());
    wav.append("RIFF", 4);
    char hdr[40]{};
    qToLittleEndian<quint32>(riffSize, hdr + 0);
    std::memcpy(hdr + 4, "WAVEfmt ", 8);
    qToLittleEndian<quint32>(16U, hdr + 12);        // PCM fmt chunk size
    qToLittleEndian<quint16>(1U, hdr + 16);         // AudioFormat = 1 (PCM)
    qToLittleEndian<quint16>(2U, hdr + 18);         // NumChannels = 2 (stereo)
    qToLittleEndian<quint32>(quint32(targetSampleRate), hdr + 20);
    qToLittleEndian<quint32>(byteRate, hdr + 24);
    qToLittleEndian<quint16>(4U, hdr + 28);         // BlockAlign = 2 ch * 2 bytes
    qToLittleEndian<quint16>(16U, hdr + 30);        // BitsPerSample = 16
    std::memcpy(hdr + 32, "data", 4);
    qToLittleEndian<quint32>(dataSize, hdr + 36);
    wav.append(hdr, 40);
    wav.append(payload);
    return wav;
}

WavExportResult renderTrackToWav(
    const Rom &rom, int songId, const WavExportOptions &rawOptions,
    const CustomMusicLibrary *custom, const std::shared_ptr<std::atomic_bool> &cancel,
    const std::function<void(int, int)> &progress) {
    WavExportOptions opts = rawOptions;
    if (opts.sampleRate != 32000 && opts.sampleRate != 44100 && opts.sampleRate != 48000)
        opts.sampleRate = 32000;
    opts.loops = std::clamp(opts.loops, 1, 5);
    opts.fadeSeconds = std::clamp(opts.fadeSeconds, 0, 15);
    opts.maxSeconds = std::clamp(opts.maxSeconds, 10, 1200);

    LibmusAudioSession session(rom, custom);
    session.playSong(songId, 0);
    if (session.currentSongId() < 0)
        throw Error(QString("Track %1 is empty and cannot be exported").arg(songId));

    const int maxTicks = opts.maxSeconds * 60;
    const int fadeTicks = opts.fadeSeconds * 60;
    QByteArray pcm;
    pcm.reserve(60 * 60 * 534 * 4);

    bool sawAudio = false;
    bool hitLoop = false;
    int silentTicksAfterStop = 0;
    int ticksRendered = 0;
    int estimatedTicks = std::min(maxTicks, 120 * 60);

    while (ticksRendered < maxTicks) {
        if (cancel && cancel->load())
            return {};
        constexpr int kStep = 6; // 0.1s chunks
        const QByteArray chunk = session.stepTicks(kStep);
        pcm.append(chunk);
        ticksRendered += kStep;

        const bool silent = chunkIsSilent(chunk);
        if (!silent)
            sawAudio = true;

        if (session.songLoopHits() >= opts.loops) {
            hitLoop = true;
            break;
        }
        // Check natural end of one-shot fanfares / jingles.
        const bool active = session.songSequencerActive() || session.activeVoiceCount() > 0;
        if (sawAudio && !active && silent) {
            silentTicksAfterStop += kStep;
            if (silentTicksAfterStop >= 30) // 0.5 seconds of clean silence after stop
                break;
        } else {
            silentTicksAfterStop = 0;
        }
        // Guard against completely silent/broken track running to maxTicks.
        if (!sawAudio && ticksRendered >= 300 && !active)
            break;

        if (progress && (ticksRendered % 30 == 0)) {
            if (session.songLoopHits() == 1 && opts.loops > 1)
                estimatedTicks = std::min(maxTicks, ticksRendered * opts.loops + fadeTicks);
            progress(ticksRendered, std::max(ticksRendered + 60, estimatedTicks));
        }
    }

    if (hitLoop || ticksRendered >= maxTicks) {
        const qsizetype fadeStartFrame = pcm.size() / 4;
        for (int t = 0; t < fadeTicks; t += 6) {
            if (cancel && cancel->load())
                return {};
            const int step = std::min(6, fadeTicks - t);
            pcm.append(session.stepTicks(step));
            ticksRendered += step;
        }
        const qsizetype fadeFrames = (pcm.size() / 4) - fadeStartFrame;
        applyCosineFadeOut(pcm, fadeStartFrame, fadeFrames);
    } else if (sawAudio) {
        // Trim excess trailing silence on one-shots, leaving a clean 0.25s tail.
        const qsizetype totalFrames = pcm.size() / 4;
        const auto *samples = reinterpret_cast<const qint16 *>(pcm.constData());
        qsizetype lastNonZero = totalFrames;
        for (qsizetype f = totalFrames - 1; f >= 0; --f) {
            if (std::abs(int(qFromLittleEndian<qint16>(samples[f * 2]))) > 2 ||
                std::abs(int(qFromLittleEndian<qint16>(samples[f * 2 + 1]))) > 2) {
                lastNonZero = f + 1;
                break;
            }
        }
        const qsizetype keepFrames = std::min(totalFrames, lastNonZero + kNativeSampleRate / 4);
        pcm.truncate(keepFrames * 4);
    }

    if (progress)
        progress(ticksRendered, ticksRendered);

    WavExportResult result;
    result.sampleRate = opts.sampleRate;
    result.looped = hitLoop;
    result.durationMs = int((qint64(pcm.size() / 4) * 1000LL) / kNativeSampleRate);
    result.wavBytes = encodeWavPcm16Stereo(pcm, opts.sampleRate);
    return result;
}

QString sanitizeTrackFilename(int songId, const QString &name) {
    QString clean = name;
    for (QChar &c : clean) {
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' ||
            c == '"' || c == '<' || c == '>' || c == '|')
            c = ' ';
    }
    clean = clean.simplified();
    if (clean.isEmpty())
        clean = QString("Track %1").arg(songId);
    return QString("%1 - %2.wav").arg(songId, 2, 10, QChar('0')).arg(clean);
}

int exportAllTracksToFolder(
    const Rom &rom, const QString &outputDir, const WavExportOptions &options,
    const CustomMusicLibrary *custom, const std::shared_ptr<std::atomic_bool> &cancel,
    const std::function<void(int, int, const QString &)> &progress) {
    QDir dir(outputDir);
    if (!dir.exists() && !dir.mkpath("."))
        throw Error("Could not create export directory: " + outputDir);

    QVector<QPair<int, QString>> queue;
    for (const auto &song : songCatalog()) {
        const QString label = songLabel(song.id, custom);
        const bool hasCustom = custom && !label.isEmpty() && song.empty && !label.contains("Empty slot");
        if (!song.empty || hasCustom)
            queue.append({song.id, song.name});
    }
    // Include custom slots 66..127 when present (checked via LibmusAudioSession probe if custom != nullptr).
    if (custom) {
        for (int id = 66; id <= 127; ++id) {
            const QString lbl = songLabel(id, custom);
            if (!lbl.startsWith("Track ")) {
                const int sep = lbl.indexOf(QString::fromUtf8(" · "));
                queue.append({id, sep >= 0 ? lbl.mid(sep + 3) : lbl});
            }
        }
    }

    int written = 0;
    const int total = int(queue.size());
    for (int i = 0; i < total; ++i) {
        if (cancel && cancel->load())
            break;
        const auto &[id, name] = queue[i];
        if (progress)
            progress(i, total, songLabel(id, custom));
        const auto rendered = renderTrackToWav(rom, id, options, custom, cancel);
        if (cancel && cancel->load())
            break;
        const QString filePath = dir.filePath(sanitizeTrackFilename(id, name));
        QFile f(filePath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            throw Error("Could not write WAV file: " + filePath);
        if (f.write(rendered.wavBytes) != rendered.wavBytes.size())
            throw Error("Failed to write complete WAV file: " + filePath);
        f.close();
        ++written;
    }
    if (progress)
        progress(written, total, QString());
    return written;
}

} // namespace lordly
