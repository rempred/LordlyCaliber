#pragma once
#include "app/effect_artwork.h"
#include <QElapsedTimer>
#include <QObject>
#include <optional>
class QTimer;
namespace lordly {
class SoundOutput;
struct SoundPreview;
class EffectPlaybackController final : public QObject {
    Q_OBJECT
  public:
    explicit EffectPlaybackController(QObject *);
    ~EffectPlaybackController() override;
    void render(const Rom &, const AttackVisual &, int inherited, const EffectPlayer::Scene &);
    void clear();
    void start();
    void pause();
    void seek(int tick);
    void step();
    void setSound(bool);
    bool loop = false;
    int volume = 100;
    bool playing() const {
        return playing_;
    }
    bool loading() const {
        return playRequested_;
    }
    int currentTick() const;
    const EffectClip &clip() const {
        return clip_;
    }
    QImage frame() const;
    void selectPoster();
    static QString soundWarning(const SoundPreview &);
  signals:
    void clipReady();
    void changed();
    void soundStatus(const QString &);
    void starting();

  private:
    int frameAt(int tick) const;
    qint64 playbackPosition() const;
    qint64 playbackDuration() const;
    void advance();
    std::optional<Rom> rom_;
    EffectClip clip_;
    QTimer *timer_;
    QElapsedTimer clock_;
    SoundOutput *soundOutput_;
    QByteArray soundTrack_;
    QString warning_;
    bool soundEnabled_ = true, playing_ = false, soundReady_ = false, soundPreparing_ = false;
    bool playRequested_ = false, soundPlaying_ = false, restartOnPlay_ = false;
    int generation_ = 0;
    qint64 pausedMs_ = 0, soundOffsetMs_ = 0;
    std::shared_ptr<std::atomic_bool> canceled_;
};
} // namespace lordly
