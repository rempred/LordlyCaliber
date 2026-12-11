#pragma once
#include "engine/actor_renderer.h"
#include "engine/scene_images.h"
namespace lordly {
struct SceneBackgroundRecord {
    QPoint origin;
    QImage image;
    QSize extent;
    int colorFormat = 2;
};
struct SceneBackgroundChannel {
    QString imageId;
    QVector<SceneBackgroundRecord> records;
};
class SceneBackgroundRenderer {
  public:
    static SceneBackgroundRenderer group(const Rom &, int selector);
    // Independent selectors; channels zero/one are the base/foreground passes.
    static SceneBackgroundRenderer world(const Rom &, int environment, int foreground);
    int channelCount() const {
        return channels_.size();
    }
    const SceneBackgroundChannel &channel(int index) const;
    QVector<ActorRasterLayer> project(int channel, const SceneCamera &, const QByteArray &parent,
                                      RenderColor primitive = {255, 255, 255, 255}) const;
    static QVector<ActorRasterLayer> project(const SceneBackgroundChannel &, int channel,
                                             const SceneCamera &, const QByteArray &parent,
                                             RenderColor primitive = {255, 255, 255, 255});
    QString description() const;
    // ROM 2B0E8C (opcode 0x5E): replaces or clears one background channel from group table 0x016B3D18.
    void replaceChannel(const Rom &, int slot, int memberIndex, int groupSelector, bool sepia = false);
    // Mutates only this snapshot's retained images, as the native installer does.
    void convertToSepia();
    static void convertToSepia(SceneBackgroundChannel &);

  private:
    QVector<SceneBackgroundChannel> channels_;
};
} // namespace lordly
