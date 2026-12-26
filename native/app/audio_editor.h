#pragma once
#include "engine/midi_to_libmus.h"
#include "engine/project.h"
#include <QDialog>
#include <QUndoStack>
#include <QWidget>
#include <functional>
#include <memory>

class QCheckBox;
class QComboBox;
class QDialogButtonBox;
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

class MidiMixStudioDialog final : public QDialog {
    Q_OBJECT
  public:
    MidiMixStudioDialog(Project *project, int targetSlot, const QByteArray &midiBytes,
                        const QString &defaultName, const CustomTrackEntry *existing = nullptr,
                        QWidget *parent = nullptr);
    ~MidiMixStudioDialog() override;

    int chosenSlot() const;
    QString trackName() const;
    int trackVolume() const;
    MidiCompileOptions compileOptions() const;
    const MidiCompileResult &lastCompiled() const { return lastCompiled_; }
    bool compileValid() const { return compileValid_; }
    void stopPreview();

  private:
    struct ChannelRowWidgets {
        int midiChannel = 0;
        bool isPercussion = false;
        QComboBox *instBox = nullptr;
        QCheckBox *autoZoneBox = nullptr;
        QSpinBox *volSpin = nullptr;
        QSpinBox *shiftSpin = nullptr;
        QComboBox *panBox = nullptr;
        QCheckBox *muteBox = nullptr;
        QCheckBox *soloBox = nullptr;
    };

    MidiCompileOptions buildOptions(bool applySoloForPreview) const;
    void applyOptionsToUi(const MidiCompileOptions &opts);
    void recompileStatus(bool scheduleAudioRestart);
    void startPreview();
    void togglePreview();
    void updatePreviewUi();

    Project *project_ = nullptr;
    QByteArray midiBytes_;
    QVector<MidiChannelSummary> inspected_;
    QVector<ChannelRowWidgets> rows_;
    MidiCompileResult lastCompiled_;
    bool compileValid_ = false;
    bool updatingUi_ = false;

    QComboBox *slotBox_ = nullptr;
    QLineEdit *nameEdit_ = nullptr;
    QSpinBox *trackVolSpin_ = nullptr;
    QCheckBox *loopCheck_ = nullptr;
    QSpinBox *tempoSpin_ = nullptr;
    QLabel *effectiveBpmLabel_ = nullptr;
    QSpinBox *globalTransposeSpin_ = nullptr;
    QCheckBox *normalizeCheck_ = nullptr;
    QPushButton *resetBtn_ = nullptr;

    QPushButton *playStopBtn_ = nullptr;
    QLabel *elapsedLabel_ = nullptr;
    QSlider *previewVolSlider_ = nullptr;
    QCheckBox *autoAuditionCheck_ = nullptr;
    QLabel *statusLabel_ = nullptr;
    QTableWidget *channelTable_ = nullptr;
    QDialogButtonBox *buttons_ = nullptr;

    std::unique_ptr<SoundOutput> previewOutput_;
    std::shared_ptr<LibmusAudioSession> previewSession_;
    QTimer *elapsedTimer_ = nullptr;
    QTimer *restartDebounce_ = nullptr;
    qint64 previewStartMs_ = 0;
    bool previewPlaying_ = false;
};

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
    void openTweakMidiDialog(int slot);
    void openMidiStudioDialog(int targetSlot, const QByteArray &midiBytes,
                              const QString &defaultName, const CustomTrackEntry *existing = nullptr);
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
    QPushButton *trackTweakMidiBtn_ = nullptr;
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
