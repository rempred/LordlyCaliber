#pragma once
#include "app/scene_seek_controller.h"
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;
class QVBoxLayout;

namespace lordly {
class SceneTransportBar : public QObject {
    Q_OBJECT
  public:
    void build(QVBoxLayout *);
    void populateChoices(const ScenePreviewSession &);
    void syncChoice(int option);
    void playing(bool enabled, bool preparing = false);
    void present(ScenePreviewSession &);
    void showWarning(const QString &);
    void showPrompt(bool waiting);
    QComboBox *choicePath = nullptr;
    QSpinBox *position, *rate;
    QPushButton *play, *step, *skip;
    QCheckBox *loop;
    QCheckBox *sound = nullptr;
    QSlider *volume = nullptr;

  signals:
    void restartRequested();
    void fitRequested();
    void imageButton(quint16, bool);
    void panelButton(quint16);
    void choiceChanged(int);

  private:
    QLabel *transportState, *warning_;
    QWidget *imageControlsUi, *panelControlsUi;
};

class SceneStatusPresenter {
  public:
    static QString warning(const ScenePreviewSession &, const SceneSeekController::Result &,
                           bool waiting);
    static QString details(const ScenePreviewSession &, const QMap<int, QString> &flagNames,
                           int menuChoice, const QString &notice, const QComboBox &reward);
};
} // namespace lordly
