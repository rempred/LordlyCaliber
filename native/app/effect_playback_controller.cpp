#include "app/effect_playback_controller.h"
#include "app/sound_output.h"
#include "engine/sound_preview.h"
#include <QFutureWatcher>
#include <QTimer>
#include <QtConcurrent>
#include <QtEndian>
#include <algorithm>

namespace lordly {
EffectPlaybackController::EffectPlaybackController(QObject *parent)
    : QObject(parent), timer_(new QTimer(this)), soundOutput_(new SoundOutput(this)) {
    timer_->setInterval(33);
    connect(timer_, &QTimer::timeout, this, &EffectPlaybackController::advance);
}
EffectPlaybackController::~EffectPlaybackController() {
    if (canceled_)
        canceled_->store(true);
    soundOutput_->stop();
}
void EffectPlaybackController::clear() {
    pause();
    if (canceled_)
        canceled_->store(true);
    ++generation_;
    clip_ = {};
    soundTrack_.clear();
    soundReady_ = soundPreparing_ = restartOnPlay_ = false;
    pausedMs_ = 0;
    warning_.clear();
    emit soundStatus({});
    emit changed();
}
void EffectPlaybackController::render(const Rom &rom, const AttackVisual &visual, int inherited,
                                      const EffectPlayer::Scene &scene) {
    clear();
    rom_ = rom;
    canceled_ = std::make_shared<std::atomic_bool>(false);
    auto watcher = new QFutureWatcher<EffectClip>(this);
    connect(watcher, &QFutureWatcherBase::finished, this,
            [this, watcher, generation = generation_] {
                watcher->deleteLater();
                if (generation != generation_)
                    return;
                clip_ = watcher->result();
                if (!clip_.error.isEmpty()) {
                    const auto message = clip_.error;
                    clip_ = {};
                    clip_.error = message;
                }
                emit clipReady();
                emit changed();
            });
    watcher->setFuture(QtConcurrent::run([rom, visual, inherited, scene, cancel = canceled_] {
        return renderEffectClip(rom, visual, inherited, scene, cancel);
    }));
}
int EffectPlaybackController::frameAt(int tick) const {
    int index = 0;
    while (index + 1 < clip_.holds.size() && tick >= clip_.holds[index])
        tick -= clip_.holds[index++];
    return index;
}
QImage EffectPlaybackController::frame() const {
    return clip_.images.value(frameAt(currentTick()));
}
void EffectPlaybackController::selectPoster() {
    auto visibleSamples = [](const QImage &img) {
        if (img.isNull())
            return 0;
        const QImage rgba = img.format() == QImage::Format_RGBA8888
                                ? img
                                : img.convertToFormat(QImage::Format_RGBA8888);
        int count = 0;
        const int sx = std::max(1, rgba.width() / 64);
        const int sy = std::max(1, rgba.height() / 64);
        for (int y = 0; y < rgba.height(); y += sy) {
            const uchar *line = rgba.constScanLine(y);
            for (int x = 0; x < rgba.width(); x += sx)
                if (line[x * 4 + 3] >= 16)
                    ++count;
        }
        return count;
    };
    int previewTick = 0;
    if (!clip_.images.isEmpty() && clip_.ticks > 0 && visibleSamples(clip_.images[0]) <= 8) {
        bool found = false;
        for (const auto &hit : clip_.contacts) {
            if (hit.tick >= 0 && hit.tick < clip_.ticks &&
                visibleSamples(clip_.images[frameAt(hit.tick)]) > 8) {
                previewTick = hit.tick;
                found = true;
                break;
            }
        }
        if (!found) {
            int bestScore = 0, accumTick = 0;
            for (int i = 0; i < clip_.images.size(); ++i) {
                const int score = visibleSamples(clip_.images[i]);
                const int hold = i < clip_.holds.size() ? clip_.holds[i] : 1;
                if (score > bestScore) {
                    bestScore = score;
                    previewTick = std::clamp(accumTick + hold / 2, 0, clip_.ticks - 1);
                }
                accumTick += hold;
            }
        }
    }
    pausedMs_ = (qint64(previewTick) * 1000 + 29) / 30;
    restartOnPlay_ = previewTick > 0;
}
void EffectPlaybackController::advance() {
    if (playbackPosition() >= playbackDuration()) {
        pause();
        restartOnPlay_ = true;
        if (loop)
            start();
    }
    emit changed();
}
void EffectPlaybackController::seek(int tick) {
    pause();
    restartOnPlay_ = false;
    pausedMs_ = (qint64(qBound(0, tick, qMax(0, clip_.ticks - 1))) * 1000 + 29) / 30;
    emit changed();
}
void EffectPlaybackController::step() {
    if (!clip_.ticks)
        return;
    const int next = currentTick() + 1;
    seek(loop ? next % clip_.ticks : next);
    restartOnPlay_ = currentTick() == clip_.ticks - 1;
}
void EffectPlaybackController::setSound(bool enabled) {
    const bool resume = playing_ || playRequested_;
    pause();
    soundEnabled_ = enabled;
    if (resume)
        start();
}
QString EffectPlaybackController::soundWarning(const SoundPreview &sound) {
    QStringList warnings;
    if (sound.unresolved)
        warnings << QString("%1 unresolved sound(s) need a battle actor.").arg(sound.unresolved);
    if (sound.limited)
        warnings << "Looping sounds are limited to 15 seconds in this preview.";
    return warnings.join(" ");
}
int EffectPlaybackController::currentTick() const {
    if (clip_.ticks <= 0)
        return 0;
    return int(qMin<qint64>(playbackPosition() * 30 / 1000, clip_.ticks - 1));
}
qint64 EffectPlaybackController::playbackPosition() const {
    return playing_ ? soundPlaying_ ? soundOffsetMs_ + soundOutput_->positionMs()
                                    : pausedMs_ + clock_.elapsed()
                    : pausedMs_;
}
qint64 EffectPlaybackController::playbackDuration() const {
    const qint64 visual = qint64(clip_.ticks) * 1000 / 30;
    return soundEnabled_ ? qMax(visual, qint64(soundTrack_.size() / 128)) : visual;
}
void EffectPlaybackController::pause() {
    pausedMs_ = playbackPosition();
    playing_ = playRequested_ = soundPlaying_ = false;
    soundOutput_->stop();
    timer_->stop();
    emit changed();
}
void EffectPlaybackController::start() {
    if (clip_.ticks <= 0)
        return;
    if (restartOnPlay_) {
        pausedMs_ = 0;
        restartOnPlay_ = false;
    }
    emit starting();
    playRequested_ = true;
    if (soundEnabled_ && !clip_.audio.isEmpty() && !soundReady_) {
        emit changed();
        if (soundPreparing_)
            return;
        soundPreparing_ = true;
        emit soundStatus("Preparing synchronized sound…");
        struct Result {
            SoundPreview sound;
            QString error;
        };
        auto watcher = new QFutureWatcher<Result>(this);
        const int generation = generation_;
        connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, generation] {
            const auto result = watcher->result();
            watcher->deleteLater();
            if (generation != generation_)
                return;
            soundPreparing_ = false;
            soundReady_ = true;
            soundTrack_ = result.sound.pcm;
            warning_ = result.error.isEmpty() ? soundWarning(result.sound)
                                              : "Sound preview unavailable: " + result.error;
            emit soundStatus(warning_);
            if (playRequested_)
                start();
        });
        watcher->setFuture(QtConcurrent::run(
            [rom = *rom_, cues = clip_.audio, ticks = clip_.ticks, cancel = canceled_] {
                Result result;
                try {
                    result.sound = renderSoundTimeline(rom, cues, ticks, cancel);
                } catch (const std::exception &e) {
                    result.error = QString::fromUtf8(e.what());
                }
                return result;
            }));
        return;
    }
    if (pausedMs_ >= playbackDuration() - 1)
        pausedMs_ = 0;
    soundPlaying_ = false;
    if (soundEnabled_ && !soundTrack_.isEmpty()) {
        const auto offset = qBound<qint64>(0, pausedMs_ * 32 * 4, soundTrack_.size());
        auto pcm = soundTrack_.mid(offset);
        for (qsizetype i = 0; i < pcm.size(); i += 2)
            qToLittleEndian<qint16>(qFromLittleEndian<qint16>(pcm.constData() + i) * volume / 100,
                                    pcm.data() + i);
        if (!pcm.isEmpty())
            try {
                soundOutput_->play(std::move(pcm));
                soundPlaying_ = true;
                soundOffsetMs_ = pausedMs_;
            } catch (const std::exception &e) {
                emit soundStatus((warning_ + " " + QString::fromUtf8(e.what())).trimmed());
            }
    }
    playing_ = true;
    playRequested_ = false;
    clock_.restart();
    timer_->start();
    emit changed();
}
} // namespace lordly
