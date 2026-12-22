#include "app/sound_output.h"
#include "engine/rom.h"
#include <QTimer>
#include <QtEndian>
#include <algorithm>
#include <array>
#ifdef Q_OS_WIN
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#endif
namespace lordly {
namespace {
void applyGainInPlace(QByteArray &pcm, double gain) {
    if (gain >= 0.999)
        return;
    const double g = std::clamp(gain, 0.0, 1.0);
    auto *samples = reinterpret_cast<qint16 *>(pcm.data());
    const qsizetype n = pcm.size() / 2;
    for (qsizetype i = 0; i < n; ++i) {
        const qint16 s = qFromLittleEndian<qint16>(samples[i]);
        samples[i] = qToLittleEndian<qint16>(qint16(std::clamp(double(s) * g, -32768.0, 32767.0)));
    }
}
} // namespace

struct SoundOutput::Impl {
    static constexpr int streamBufferCount = 3;
    QByteArray pcm;
    std::array<QByteArray, streamBufferCount> streamChunks{};
    std::function<QByteArray(int)> streamProvider;
    int ticksPerChunk = 3;
    bool streaming = false;
    bool streamEof = false;
    double volume = 1.0;
    QTimer *timer = nullptr;
    qint64 finishedMs = 0;
#ifdef Q_OS_WIN
    HWAVEOUT device = nullptr;
    WAVEHDR header{};
    std::array<WAVEHDR, streamBufferCount> streamHeaders{};
#endif
};

SoundOutput::SoundOutput(QObject *parent) : QObject(parent), impl_(std::make_unique<Impl>()) {
    impl_->timer = new QTimer(this);
    impl_->timer->setInterval(20);
    connect(impl_->timer, &QTimer::timeout, this, [this] {
#ifdef Q_OS_WIN
        if (!impl_->device)
            return;
        if (!impl_->streaming) {
            if (impl_->header.dwFlags & WHDR_DONE) {
                const auto duration = impl_->pcm.size() / 128;
                stop();
                impl_->finishedMs = duration;
                if (finished)
                    finished();
            }
            return;
        }
        int inflight = 0;
        for (int i = 0; i < Impl::streamBufferCount; ++i) {
            auto &hdr = impl_->streamHeaders[i];
            if (!(hdr.dwFlags & WHDR_DONE) && (hdr.dwFlags & WHDR_INQUEUE)) {
                ++inflight;
                continue;
            }
            if (hdr.dwFlags & WHDR_PREPARED)
                waveOutUnprepareHeader(impl_->device, &hdr, sizeof(WAVEHDR));
            hdr = {};
            if (impl_->streamEof || !impl_->streamProvider)
                continue;
            QByteArray chunk;
            try {
                chunk = impl_->streamProvider(impl_->ticksPerChunk);
            } catch (...) {
                impl_->streamEof = true;
                continue;
            }
            if (chunk.isEmpty() || chunk.size() % 4) {
                impl_->streamEof = true;
                continue;
            }
            applyGainInPlace(chunk, impl_->volume);
            impl_->streamChunks[i] = std::move(chunk);
            hdr.lpData = impl_->streamChunks[i].data();
            hdr.dwBufferLength = DWORD(impl_->streamChunks[i].size());
            if (waveOutPrepareHeader(impl_->device, &hdr, sizeof(WAVEHDR)) == MMSYSERR_NOERROR &&
                waveOutWrite(impl_->device, &hdr, sizeof(WAVEHDR)) == MMSYSERR_NOERROR) {
                ++inflight;
            } else {
                impl_->streamEof = true;
            }
        }
        if (inflight == 0 && impl_->streamEof) {
            stop();
            if (finished)
                finished();
        }
#endif
    });
}
SoundOutput::~SoundOutput() {
    stop();
}
qsizetype SoundOutput::frameCount() const { return impl_->pcm.size() / 4; }
void SoundOutput::setVolume(double gain) { impl_->volume = std::clamp(gain, 0.0, 1.0); }
double SoundOutput::volume() const { return impl_->volume; }
bool SoundOutput::isPlaying() const {
#ifdef Q_OS_WIN
    return impl_->device != nullptr;
#else
    return false;
#endif
}
void SoundOutput::pause() {
#ifdef Q_OS_WIN
    if (impl_->device) {
        impl_->timer->stop();
        waveOutPause(impl_->device);
    }
#endif
}
void SoundOutput::resume() {
#ifdef Q_OS_WIN
    if (impl_->device) {
        waveOutRestart(impl_->device);
        impl_->timer->start();
    }
#endif
}
void SoundOutput::flush() {
    stop();
}

void SoundOutput::stop() {
    impl_->timer->stop();
    impl_->streaming = false;
    impl_->streamEof = false;
    impl_->streamProvider = nullptr;
#ifdef Q_OS_WIN
    if (impl_->device) {
        waveOutReset(impl_->device);
        if (impl_->header.dwFlags & WHDR_PREPARED)
            waveOutUnprepareHeader(impl_->device, &impl_->header, sizeof(WAVEHDR));
        for (auto &hdr : impl_->streamHeaders) {
            if (hdr.dwFlags & WHDR_PREPARED)
                waveOutUnprepareHeader(impl_->device, &hdr, sizeof(WAVEHDR));
            hdr = {};
        }
        waveOutClose(impl_->device);
        impl_->device = nullptr;
        impl_->header = {};
    }
#endif
    impl_->pcm.clear();
    for (auto &c : impl_->streamChunks)
        c.clear();
    impl_->finishedMs = 0;
}

qint64 SoundOutput::positionMs() const {
#ifdef Q_OS_WIN
    if (impl_->device) {
        MMTIME time{};
        time.wType = TIME_SAMPLES;
        if (waveOutGetPosition(impl_->device, &time, sizeof(time)) == MMSYSERR_NOERROR) {
            if (time.wType == TIME_SAMPLES) return qint64(time.u.sample) * 1000 / 32000;
            if (time.wType == TIME_BYTES) return time.u.cb / 128;
            if (time.wType == TIME_MS) return time.u.ms;
        }
    }
#endif
    return impl_->finishedMs;
}

void SoundOutput::play(QByteArray pcm) {
    stop();
    if (pcm.isEmpty() || pcm.size() % 4)
        throw Error("Sound preview contains no complete audio frames");
#ifdef Q_OS_WIN
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = 32000;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 4;
    format.nAvgBytesPerSec = 128000;
    if (waveOutOpen(&impl_->device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        throw Error("Windows could not open an audio output device");
    applyGainInPlace(pcm, impl_->volume);
    impl_->pcm = std::move(pcm);
    impl_->header.lpData = impl_->pcm.data();
    impl_->header.dwBufferLength = DWORD(impl_->pcm.size());
    if (waveOutPrepareHeader(impl_->device, &impl_->header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR ||
        waveOutWrite(impl_->device, &impl_->header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
        stop();
        throw Error("Windows could not play this sound preview");
    }
    impl_->timer->setInterval(50);
    impl_->timer->start();
#else
    throw Error("Sound output is currently available in the Windows editor");
#endif
}

void SoundOutput::startStream(std::function<QByteArray(int ticks)> provider, int ticksPerChunk) {
    stop();
    if (!provider || ticksPerChunk <= 0)
        return;
#ifdef Q_OS_WIN
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = 32000;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 4;
    format.nAvgBytesPerSec = 128000;
    if (waveOutOpen(&impl_->device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        throw Error("Windows could not open an audio output device");
    impl_->streamProvider = std::move(provider);
    impl_->ticksPerChunk = ticksPerChunk;
    impl_->streaming = true;
    impl_->streamEof = false;
    int queued = 0;
    for (int i = 0; i < Impl::streamBufferCount; ++i) {
        QByteArray chunk = impl_->streamProvider(ticksPerChunk);
        if (chunk.isEmpty() || chunk.size() % 4) {
            impl_->streamEof = true;
            break;
        }
        applyGainInPlace(chunk, impl_->volume);
        impl_->streamChunks[i] = std::move(chunk);
        auto &hdr = impl_->streamHeaders[i];
        hdr.lpData = impl_->streamChunks[i].data();
        hdr.dwBufferLength = DWORD(impl_->streamChunks[i].size());
        if (waveOutPrepareHeader(impl_->device, &hdr, sizeof(WAVEHDR)) != MMSYSERR_NOERROR ||
            waveOutWrite(impl_->device, &hdr, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
            stop();
            throw Error("Windows could not stream audio preview");
        }
        ++queued;
    }
    if (!queued) {
        stop();
        return;
    }
    impl_->timer->setInterval(15);
    impl_->timer->start();
#else
    throw Error("Sound output is currently available in the Windows editor");
#endif
}
} // namespace lordly
