#pragma once
#include "engine/project.h"
#include <QUndoStack>
#include <QWidget>
#include <functional>
#include <memory>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSlider;
class QSpinBox;
class QTabWidget;
class QTableWidget;
class QTimer;

namespace lordly {

class GameRulesEditor;
class LibmusAudioSession;
class SoundOutput;

class AudioEditor final : public QWidget {
    Q_OBJECT
  public:
    AudioEditor(Project *project, QUndoStack *undo, std::function<void()> changed,
                std::function<void(const EditLocation &)> navigate = {},
                QWidget *parent = nullptr);
    ~AudioEditor() override;

    QWidget *ruleField(const QString &key) const;
    void selectTrack(int songId);
    void stopAudition();

  protected:
    void hideEvent(QHideEvent *event) override;

  private:
    void refresh();
    void refreshTrackTable();
    void refreshTrackDetails();
    void refreshUsageList(int songId);
    void refreshSituations();
    void refreshScenarios();
    void populateTrackCombo(QComboBox *box, int selectedTrack) const;

    void startAudition(int songId);
    void toggleTrackAudition(int songId);
    void updateTransportUi();

    void setBattleBgm(const BattleBgmSettings &next);
    void setSituationBgm(const SituationBgmSettings &next);
    void setCustomMusic(const CustomMusicLibrary &next, const QString &label);
    void setScenarioBgm(int key, int track, const QString &label);

    void openExportSingleDialog(int songId);
    void openExportAllDialog();
    void openUploadWavDialog(int targetSlot = -1);
    void openUploadMidiDialog(int targetSlot = -1);
    void removeCustomTrack(int slot);

    int selectedTrackId() const;

    Project *project_ = nullptr;
    QUndoStack *undo_ = nullptr;
    std::function<void()> changed_;
    std::function<void(const EditLocation &)> navigate_;
    bool loading_ = false;

    GameRulesEditor *bgmVolumeRules_ = nullptr;
    QTabWidget *tabs_ = nullptr;

    // Live transport strip
    QLabel *nowPlayingLabel_ = nullptr;
    QLabel *elapsedLabel_ = nullptr;
    QLabel *romBudgetLabel_ = nullptr;
    QPushButton *transportPlayStop_ = nullptr;
    QSlider *auditionVolume_ = nullptr;
    QTimer *elapsedTimer_ = nullptr;

    // Tab 1: Track Library & Export
    QLineEdit *trackSearch_ = nullptr;
    QTableWidget *trackTable_ = nullptr;
    QLabel *trackTitle_ = nullptr;
    QLabel *trackMeta_ = nullptr;
    QPushButton *trackPlayBtn_ = nullptr;
    QPushButton *trackExportBtn_ = nullptr;
    QPushButton *trackReplaceWavBtn_ = nullptr;
    QPushButton *trackReplaceMidiBtn_ = nullptr;
    QPushButton *trackRemoveCustomBtn_ = nullptr;
    QLineEdit *customNameEdit_ = nullptr;
    QSpinBox *customVolumeSpin_ = nullptr;
    QPushButton *customApplyBtn_ = nullptr;
    QWidget *customPropsBox_ = nullptr;
    QListWidget *usageList_ = nullptr;

    // Tab 2: Music by Situation (6 battle + 14 global = 20 situations)
    QComboBox *battleBoxes_[6]{};
    QPushButton *battlePlayBtns_[6]{};
    QComboBox *situationBoxes_[14]{};
    QPushButton *situationPlayBtns_[14]{};
    QPushButton *situationsRestoreBtn_ = nullptr;
    QPushButton *situationsRetailBtn_ = nullptr;
    QLabel *situationsNotice_ = nullptr;
    QLabel *battleBugfixNote_ = nullptr;

    // Tab 3: Scenario Stage Music
    QLineEdit *scenarioSearch_ = nullptr;
    QTableWidget *scenarioTable_ = nullptr;

    // Audio playback state
    std::unique_ptr<SoundOutput> soundOutput_;
    std::shared_ptr<LibmusAudioSession> audioSession_;
    int playingSongId_ = -1;
    qint64 playStartMs_ = 0;
};

} // namespace lordly
