#pragma once
#include <QByteArray>
#include <QObject>
#include <functional>
#include <memory>
namespace lordly {
class SoundOutput : public QObject {
  public:
    explicit SoundOutput(QObject *parent = nullptr);
    ~SoundOutput();
    void play(QByteArray pcm);
    void startStream(std::function<QByteArray(int ticks)> provider, int ticksPerChunk = 3);
    void setVolume(double gain);
    double volume() const;
    bool isPlaying() const;
    void pause();
    void resume();
    void flush();
    void stop();
    qint64 positionMs() const;
    qsizetype frameCount() const;
    std::function<void()> finished;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace lordly
