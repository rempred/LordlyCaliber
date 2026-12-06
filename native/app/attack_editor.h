#pragma once
#include "app/effect_artwork.h"
#include "engine/project.h"
#include <QElapsedTimer>
#include <QWidget>
#include <atomic>
#include <functional>
#include <memory>
class QUndoStack;
class QListWidget;
class QLineEdit;
class QComboBox;
class QSpinBox;
class QLabel;
class QTableWidget;
class QCheckBox;
class QPushButton;
class QShowEvent;
class QHideEvent;
class QResizeEvent;
class QTimer;
namespace lordly {
class DescriptionPanel;
class SoundOutput;
class AttackEditor : public QWidget {
    Q_OBJECT
  public:
    AttackEditor(Project *, QUndoStack *, std::function<void()>, QWidget *parent = nullptr);
    ~AttackEditor() override;
    void selectAttack(int);
  signals:
    void editCaption(int attackId);
    void editAnimation(int classId, int attackId);

  protected:
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;
    void resizeEvent(QResizeEvent *) override;

  private:
    struct EffectStageKey {
        int id = -1, classId = -1, animation = -1;
        int targetPattern = 0, targetSide = 0, strikeCount = 0;
        quint8 d0 = 0, d3 = 0;
        bool enemy = false, templ = false;
        AttackVisual visual;
        bool operator==(const EffectStageKey &) const = default;
    };
    void refresh();
    void filter();
    void showAttack();
    void updateEffectStage();
    void updateMotionSummary();
    void showEffectFrame();
    void startEffectPlayback();
    void pauseEffectPlayback();
    int currentEffectTick() const;
    qint64 effectPlaybackPosition() const;
    qint64 effectPlaybackDuration() const;
    void edit(const QString &, const std::function<void(Attack &)> &);
    void publish(const AttackData &, const QString &);
    void rename();
    void create(bool copy);
    void showUsers();
    void assignClass();
    void preview();
    void editEffect();
    void composeEffect();
    int selected() const;
    Project *project_;
    QUndoStack *undo_;
    std::function<void()> changed_;
    bool refreshing_ = false;
    QListWidget *list_;
    QLineEdit *search_;
    QComboBox *categoryFilter_ = nullptr;
    QLabel *capacity_, *name_, *shared_, *relationship_, *elementHelp_, *targetHelp_,
        *nativeStatus_, *nativeAfter_, *advanced_, *notice_, *playback_;
    QLabel *bannerPreview_ = nullptr, *bannerStatus_ = nullptr, *effectSummary_ = nullptr;
    DescriptionPanel *descriptionPanel_ = nullptr;
    QLabel *effectPreview_ = nullptr, *effectFramePos_ = nullptr, *motionSummary_ = nullptr;
    QPushButton *resetCaption_ = nullptr, *resetEffect_ = nullptr, *composeEffect_ = nullptr;
    QPushButton *editEffectButton_ = nullptr, *effectPlay_ = nullptr, *effectStep_ = nullptr;
    QCheckBox *effectLoop_ = nullptr, *effectSound_ = nullptr;
    SoundOutput *effectSoundOutput_ = nullptr;
    QTimer *effectTimer_ = nullptr;
    QElapsedTimer effectClock_;
    QVector<QImage> effectClip_;
    QVector<int> effectHolds_;
    QVector<AudioCue> effectCues_;
    QByteArray effectSoundTrack_;
    int effectClipTicks_ = 0, effectGeneration_ = 0;
    qint64 effectPausedMs_ = 0, effectSoundOffsetMs_ = 0;
    bool effectPlaying_ = false, effectEnemyView_ = false, effectSoundReady_ = false;
    bool effectSoundPreparing_ = false, effectPlayRequested_ = false;
    bool effectSoundPlaying_ = false, effectRestartOnPlay_ = false;
    EffectStageKey effectStageKey_;
    std::shared_ptr<std::atomic_bool> effectCancel_;
    QWidget *details_, *effectPanel_, *amountPanel_, *conditionPanel_, *afterPanel_, *strikePanel_;
    QComboBox *element_, *effect_, *calculation_, *side_, *pattern_, *status_, *condition_, *after_,
        *basis_, *previewClass_, *playbackMode_;
    QSpinBox *power_, *chance_, *afterPercent_, *strikeCount_;
    QVector<QCheckBox *> cells_;
    QTableWidget *users_, *spellLinks_;
    QWidget *spellPanel_;
};
} // namespace lordly
