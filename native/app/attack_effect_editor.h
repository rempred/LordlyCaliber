#pragma once
#include "app/effect_artwork.h"
#include "engine/project.h"
#include <QDialog>
class QLabel;
class QSpinBox;
class QListWidget;
class QPushButton;
class QComboBox;
class QFormLayout;
class QVBoxLayout;
class QStackedLayout;
namespace lordly {
class AudioCueView;
class EffectPreviewWidget;
class AttackAudioEditor;
class AttackEffectEditor : public QDialog {
    Q_OBJECT
  public:
    AttackEffectEditor(Project *, int attack, int classId, QWidget *parent = nullptr);
    AttackVisual visual() const {
        return visual_;
    }
    void setVisual(const AttackVisual &);
    void importFiles(const QStringList &);
    void importLibrary(const QString &);
    void copyFromAttack(int attack);
    void replaceArtwork(quint32 key, const QImage &);
    void exportRenderedFrame(const QString &) const;
    QImage renderedFrame() const;
    SpriteAsset renderedSequence() const;
    bool exportRenderedSequence(const QString &, EffectExport);

  private:
    void refresh();
    void render();

    void buildArtwork(QVBoxLayout *);
    void showTool(QDialog *, std::function<void()> apply);
    void chooseColor(QColor, std::function<void(QColor)>);
    void chooseRom();
    void chooseLibrary();
    void chooseAttack();
    void refreshArtwork();
    void refreshArtworkColour();
    void editArtworkColour(const std::function<void(EffectArtwork &)> &);
    void chooseArtworkFile();
    void chooseArtworkLibrary();
    void paintFrame();
    void resizeFrames();
    void record(const AttackVisual &);
    void history(int);
    void guarded(const std::function<void()> &);
    Project *project_;
    int attack_, classId_, inherited_;
    AttackVisual visual_;
    QVector<AttackVisual> history_;
    int historyIndex_ = 0;
    bool refreshing_ = false;
    QLabel *source_, *notice_, *comparison_;
    QStackedLayout *pages_;
    EffectPreviewWidget *stage_;
    AttackAudioEditor *sounds_ = nullptr;
    QComboBox *sampleTargets_, *contacts_;
    AudioCueView *audio_;
    QPushButton *exportFrame_, *compose_;
    QLabel *compositionHelp_;
    QListWidget *frames_;
    QSpinBox *delay_, *ticks_, *originX_, *originY_;
    QPushButton *undo_, *redo_, *paint_, *resize_;
    QWidget *frameControls_;
    QWidget *nativeControls_;
    QFormLayout *nativeForm_, *artworkColourForm_;
    QComboBox *colourMode_;
    QSpinBox *hue_, *effectSize_, *effectX_, *effectY_;
    QComboBox *motionMode_, *motionEasing_;
    QSpinBox *motionTicks_, *motionStart_, *motionX_, *motionY_;
    QWidget *motionControls_;
    QPushButton *effectColour_, *replaceArtwork_, *restoreArtwork_;
    QWidget *legacyColour_;
    QListWidget *artworkList_;
    QMap<quint32, EffectArtwork> sourceArtwork_;
};
} // namespace lordly
