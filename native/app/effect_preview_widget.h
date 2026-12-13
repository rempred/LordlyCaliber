#pragma once
#include "app/effect_playback_controller.h"
#include <QWidget>
class QPushButton;
class QLabel;
namespace lordly {
class Project;
class EffectPreviewWidget final : public QWidget {
    Q_OBJECT
  public:
    enum Mode { Inline, Presentation, Library };
    EffectPreviewWidget(Project *, Mode);
    EffectPlaybackController *controller() const {
        return controller_;
    }
    void setAttack(int id, int caster, const AttackVisual &, int cell = -1);
    void setSource(const AttackVisual &, int inherited);
  signals:
    void stageChanged();

  protected:
    void resizeEvent(QResizeEvent *) override;
    void hideEvent(QHideEvent *) override;

  private:
    struct EffectStageKey {
        int id = -1, caster = 0, animation = 0, pattern = 0, side = 0;
        int targetMask = 0, strikes = 0, cell = -1;
        QByteArray rules;
        bool enemy = false, array = false;
        AttackVisual visual;
        bool operator==(const EffectStageKey &) const = default;
    };
    void showFrame();
    void load(const AttackVisual &, int inherited, const EffectPlayer::Scene &);
    Project *project_;
    Mode mode_;
    EffectStageKey key_;
    bool enemy_ = false;
    EffectPlaybackController *controller_;
    QLabel *image_, *position_, *formation_;
    QPushButton *play_, *step_;
};
} // namespace lordly
