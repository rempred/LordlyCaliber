#include "app/scene_preview.h"
#include "app/scene_selection_controller.h"
#include "engine/class_data.h"
#include "engine/consumable_data.h"
#include "engine/save_document.h"
#include "engine/scene_actions.h"
#include "engine/scene_images.h"
#include "engine/text.h"
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>
namespace lordly {
ScenePreview::ScenePreview(const Rom &rom, QWidget *parent)
    : QWidget(parent), session_(rom), launch_(session_), settings_(launch_), renderer_(session_),
      seek_(session_, renderer_), interaction_(session_, renderer_) {
    auto layout = new QVBoxLayout(this);
    context_ = new QLabel("Select a scene to preview its current commands.");
    context_->setObjectName("scenePreviewContext");
    context_->setWordWrap(true);
    layout->addWidget(context_);
    auto inputRow = new QHBoxLayout;
    auto importInputs = new QPushButton("Import playback inputs…");
    importInputs->setObjectName("sceneImportPlaybackInputs");
    clearInputs_ = new QPushButton("Clear playback inputs");
    clearInputs_->setObjectName("sceneClearPlaybackInputs");
    inputRow->addWidget(importInputs);
    inputRow->addWidget(clearInputs_);
    inputRow->addStretch();
    layout->addLayout(inputRow);
    inputsStatus_ = new QLabel;
    inputsStatus_->setObjectName("scenePlaybackInputsStatus");
    inputsStatus_->setWordWrap(true);
    layout->addWidget(inputsStatus_);
    connect(importInputs, &QPushButton::clicked, this, [this] {
        const auto path = QFileDialog::getOpenFileName(this, "Import playback inputs", {},
                                                       "Playback inputs (*.json)");
        if (path.isEmpty())
            return;
        try {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
                throw Error(file.errorString());
            importPlaybackInputs(file.read(128 * 1024 + 1));
        } catch (const std::exception &e) {
            QMessageBox::warning(this, "Playback inputs", QString::fromUtf8(e.what()));
        }
    });
    connect(clearInputs_, &QPushButton::clicked, this, &ScenePreview::clearPlaybackInputs);

    buildLaunchSettings(layout);
    transport_.build(layout);
    soundOutput_ = std::make_unique<SoundOutput>(this);
    soundOutput_->setVolume(transport_.volume->value() / 100.0);
    session_.onAudioRequests = [this](const QVector<SceneAudioRequest> &reqs) {
        handleAudioRequests(reqs);
    };
    session_.liveAudioVoices = [this]() -> int {
        return (transport_.sound && transport_.sound->isChecked() && libmusAudio_)
                   ? libmusAudio_->activeVoiceCount()
                   : 0;
    };
    connect(transport_.sound, &QCheckBox::toggled, this, [this](bool enabled) {
        if (!enabled) {
            stopAudioStream();
        } else if (timer_->isActive() && !session_.preparing) {
            startAudioStream();
        }
    });
    connect(transport_.volume, &QSlider::valueChanged, this, [this](int pct) {
        if (soundOutput_)
            soundOutput_->setVolume(pct / 100.0);
    });
    interaction_.build(layout);
    status_ = new QLabel;
    status_->setObjectName("scenePlaybackStatus");
    status_->setWordWrap(true);
    layout->addWidget(status_);
    answerPath_ = new QPushButton("View event outcome…");
    answerPath_->setObjectName("sceneAnswerOutcome");
    layout->addWidget(answerPath_, 0, Qt::AlignLeft);
    answerPath_->hide();
    connect(answerPath_, &QPushButton::clicked, this, [this] {
        if (!session_.current)
            return;
        QMessageBox dialog(QMessageBox::Information, "Event path for this answer", {},
                           QMessageBox::Ok, this);
        dialog.setTextFormat(Qt::PlainText);
        dialog.setText(session_.current->playback.answerPath().join("\n"));
        dialog.exec();
    });
    timer_ = new QTimer(this);
    timer_->setTimerType(Qt::PreciseTimer);
    connect(timer_, &QTimer::timeout, this, [this] {
        if (session_.waitingOnInteractivePrompt()) {
            setWaitingForPrompt(true);
            return;
        }
        setWaitingForPrompt(false);
        step();
        if (timer_->isActive() && session_.waitingOnInteractivePrompt())
            setWaitingForPrompt(true);
        if (session_.current && session_.current->finished && transport_.loop->isChecked() &&
            !session_.preparing)
            startPlayback();
    });
    connect(transport_.play, &QPushButton::toggled, this, [this](bool checked) {
        if (checked)
            startPlayback();
        else
            stop();
    });
    connect(transport_.step, &QPushButton::clicked, this, [this] {
        stop();
        step();
    });
    connect(transport_.rate, &QSpinBox::valueChanged, this, [this] {
        if (timer_->isActive())
            timer_->start(qMax(1, qRound(1000. / transport_.rate->value())));
    });

    connect(transport_.position, &QSpinBox::valueChanged, this, &ScenePreview::seekToUpdate);
    connect(transport_.skip, &QPushButton::clicked, this, &ScenePreview::skipScene);
    connect(&transport_, &SceneTransportBar::restartRequested, this, [this] { seekToUpdate(0); });
    connect(&transport_, &SceneTransportBar::choiceChanged, this,
            &ScenePreview::setPreferredChoiceOption);
    connect(&transport_, &SceneTransportBar::fitRequested, &interaction_,
            &SceneInteractionController::fitStage);
    connect(&transport_, &SceneTransportBar::imageButton, this, &ScenePreview::imageButton);
    connect(&transport_, &SceneTransportBar::panelButton, this, &ScenePreview::panelButton);
    connect(&interaction_, &SceneInteractionController::findActorAction, this,
            &ScenePreview::findActorAction);
    connect(&interaction_, &SceneInteractionController::findSpriteAction, this,
            &ScenePreview::findSpriteAction);
    connect(&interaction_, &SceneInteractionController::positionPicked, this,
            &ScenePreview::positionPicked);
    connect(&interaction_, &SceneInteractionController::actorPlacedAtPlayhead, this,
            &ScenePreview::actorPlacedAtPlayhead);
    connect(&interaction_, &SceneInteractionController::spritePlacedAtPlayhead, this,
            &ScenePreview::spritePlacedAtPlayhead);
    connect(&interaction_, &SceneInteractionController::assetPlaced, this,
            &ScenePreview::assetPlaced);
    connect(&interaction_, &SceneInteractionController::castDestination, this,
            &ScenePreview::castDestination);
    connect(&interaction_, &SceneInteractionController::castEditable, this,
            &ScenePreview::castEditable);
    connect(&interaction_, &SceneInteractionController::imageInput, this,
            &ScenePreview::imageInput);
    connect(&interaction_, &SceneInteractionController::imageButton, this,
            &ScenePreview::imageButton);
    connect(&interaction_, &SceneInteractionController::panelButton, this,
            &ScenePreview::panelButton);
    connect(&interaction_, &SceneInteractionController::pauseRequested, this, &ScenePreview::stop);
    connect(&interaction_, &SceneInteractionController::stepRequested, this, &ScenePreview::step);
    connect(&interaction_, &SceneInteractionController::redrawRequested, this,
            &ScenePreview::present);
    connect(&interaction_, &SceneInteractionController::skipRequested, this,
            &ScenePreview::skipScene);

    // A seek can advance in very short slices. Refresh the timeline and preview
    // at most ten times per second during the seek, then show the final frame.
    connect(&seek_, &SceneSeekController::progress, this, [this, last = QElapsedTimer{}]() mutable {
        if (last.isValid() && last.elapsed() < 100)
            return;
        last.start();
        present();
    });
    connect(&seek_, &SceneSeekController::finished, this, [this](bool resume) {
        if (resume)
            startPlayback();
        else
            transport_.playing(false);
        present();
    });
    present();
}

void ScenePreview::buildLaunchSettings(QVBoxLayout *layout) {
    launchImageUi_ = new QWidget;
    launchImageUi_->setObjectName("sceneLaunchImageSetup");
    auto launchRow = new QHBoxLayout(launchImageUi_);
    launchRow->setContentsMargins(0, 0, 0, 0);
    launchRow->addWidget(new QLabel("Launch image"));
    launchImage_ = new QComboBox;
    launchImage_->setObjectName("sceneLaunchImage");
    launchImage_->setToolTip(
        "Preview the image supplied by the launch event. This choice does not edit the scene.");
    launchRow->addWidget(launchImage_, 1);
    launchImageUi_->hide();
    layout->addWidget(launchImageUi_);
    visitingUnit_ = new QComboBox;
    visitingUnit_->setObjectName("sceneVisitingUnit");
    visitingUnit_->setToolTip(
        "Choose the visiting squad from the save open in the Save workspace.");
    visitingUnit_->hide();
    layout->addWidget(visitingUnit_);
    connect(visitingUnit_, &QComboBox::activated, this, [this] { restart(); });
    chapterChoice_ = new QComboBox;
    chapterChoice_->setObjectName("sceneChapterCard");
    chapterChoice_->addItems(
        {"Prologue", "Chapter One", "Chapter Two", "Chapter Three", "Final Chapter"});
    chapterChoice_->hide();
    layout->addWidget(chapterChoice_);
    connect(chapterChoice_, &QComboBox::activated, this, [this] { restart(); });
    missionTitleUi_ = new QWidget;
    auto missionRow = new QHBoxLayout(missionTitleUi_);
    missionRow->setContentsMargins(0, 0, 0, 0);
    missionRow->addWidget(new QLabel("Mission title scenario"));
    missionScenario_ = new QSpinBox;
    missionScenario_->setObjectName("missionTitleScenario");
    missionScenario_->setRange(0, 61);
    missionRow->addWidget(missionScenario_);
    missionRow->addWidget(new QLabel("Mission number"));
    missionNumber_ = new QSpinBox;
    missionNumber_->setRange(1, 99);
    missionNumber_->setObjectName("missionTitleNumber");
    missionRow->addWidget(missionNumber_);
    missionRow->addStretch();
    missionTitleUi_->hide();
    layout->addWidget(missionTitleUi_);
    for (auto input : {missionScenario_, missionNumber_})
        connect(input, &QSpinBox::valueChanged, this, [this] {
            if (session_.selector == 1078)
                restart();
        });

    settings_.build(layout, session_.rom);
    connect(&settings_, &SceneLaunchSettings::changed, this, [this] {
        session_.clearHistory();
        restart();
    });
    dialogueNamesUi_ = new QWidget;
    dialogueNamesUi_->setObjectName("sceneNamesSetup");
    auto names = new QHBoxLayout(dialogueNamesUi_);
    names->setContentsMargins(0, 0, 0, 0);
    names->addWidget(new QLabel("Preview names"));
    const QString labels[]{"Protagonist", "Speaker", "Army", "Unit leader"};
    const QString defaults[]{"Magnus", "Magnus", "Ogre", "Magnus"};
    for (int i = 0; i < 4; ++i) {
        names->addWidget(new QLabel(labels[i]));
        auto field = dialogueNames_[i] = new QLineEdit(defaults[i]);
        field->setObjectName(QString("sceneDialogueName%1").arg(i));
        field->setAccessibleName("Preview " + labels[i]);
        field->setMaxLength(63);
        names->addWidget(field, 1);
        connect(field, &QLineEdit::editingFinished, this, [this] {
            session_.clearHistory();
            restart();
        });
    }
    dialogueNamesUi_->hide();
    layout->addWidget(dialogueNamesUi_);
    daytimeUi_ = new QWidget;
    daytimeUi_->setObjectName("sceneDaytimeSetup");
    auto daytimeRow = new QHBoxLayout(daytimeUi_);
    daytimeRow->setContentsMargins(0, 0, 0, 0);
    daytimeRow->addWidget(new QLabel("Preview time of day"));
    daytime_ = new QComboBox;
    daytime_->setObjectName("scenePreviewDaytime");
    daytime_->addItem("Daytime (06:00 to 17:59)", 1);
    daytime_->addItem("Night (18:00 to 05:59)", 0);
    daytimeRow->addWidget(daytime_);
    daytimeRow->addStretch();
    daytimeUi_->hide();
    layout->addWidget(daytimeUi_);
    connect(daytime_, &QComboBox::currentIndexChanged, this, [this] {
        session_.previewDaytime = daytime_->currentData().toInt() != 0;
        session_.clearHistory();
        restart();
    });
    rewardUi_ = new QWidget;
    rewardUi_->setObjectName("sceneRewardSetup");
    auto rewardDetails = new QVBoxLayout(rewardUi_);
    rewardDetails->setContentsMargins(0, 0, 0, 0);
    auto rewardRow = new QHBoxLayout;
    rewardDetails->addLayout(rewardRow);
    rewardRow->setContentsMargins(0, 0, 0, 0);
    rewardRow->addWidget(new QLabel("Preview reward"));
    reward_ = new QComboBox;
    reward_->setObjectName("sceneReward");
    reward_->setToolTip("Use the event's item, or choose a sample for this preview.");
    reward_->addItem("Use event reward", -1);
    const auto rewardItems = ItemData::load(session_.rom);
    for (int i = 1; i < rewardItems.entries().size(); ++i)
        reward_->addItem(decodeText(rewardItems.entries()[i].name).replace('\n', ' '), i);
    const auto rewardConsumables = ConsumableData::load(session_.rom);
    for (int i = 1; i < rewardConsumables.entries().size(); ++i)
        reward_->addItem(ScenePanels::rewardName(session_.rom, quint16(0x200 | i)), 0x200 | i);
    rewardRow->addWidget(reward_, 1);
    rewardEffects_ = new QLabel;
    rewardEffects_->setWordWrap(true);
    rewardEffects_->setObjectName("sceneGiftEffects");
    rewardDetails->addWidget(rewardEffects_);
    rewardUi_->hide();
    layout->addWidget(rewardUi_);
    connect(reward_, &QComboBox::currentIndexChanged, this, [this] {
        session_.clearHistory();
        restart();
    });
    connect(launchImage_, &QComboBox::currentIndexChanged, this, [this] {
        session_.clearHistory();
        restart();
    });
    connect(&settings_, &SceneLaunchSettings::contextChanged, this, [this] {
        const QSignalBlocker block(reward_);
        reward_->setCurrentIndex(0);
        session_.clearHistory();
        restart();
    });
}

void ScenePreview::startPlayback() {
    interaction_.cancelPositionPick();
    if (!session_.preparing && session_.current &&
        (session_.current->stopped || session_.tick >= 30000))
        restart();
    if (session_.preparing) {
        seek_.prepare(true);
        transport_.playing(true, true);
        return;
    }
    if (!session_.current || session_.current->stopped) {
        stop();
        return;
    }
    seek_.cancel();
    seek_.clearFailure();
    transport_.playing(true);
    startAudioStream();
    timer_->start(qMax(1, qRound(1000. / transport_.rate->value())));
}
void ScenePreview::stop() {
    seek_.cancel();
    timer_->stop();
    stopAudioStream();
    setWaitingForPrompt(false);
    transport_.playing(false);
}
void ScenePreview::ensureAudioEngine() {
    if (!libmusAudio_ && session_.rom.revision() == 0) {
        try {
            const auto *cm = customMusicProvider_ ? customMusicProvider_() : nullptr;
            libmusAudio_ = std::make_unique<LibmusAudioSession>(session_.rom, cm);
            libmusAudio_->setChannelGain(audioSongGain_, audioSfxGain_);
        } catch (const std::exception &) {
            libmusAudio_.reset();
        }
    }
}
void ScenePreview::handleAudioRequests(const QVector<SceneAudioRequest> &requests) {
    if (session_.rom.revision() != 0)
        return;
    if (!transport_.sound || !transport_.sound->isChecked())
        return;
    ensureAudioEngine();
    if (!libmusAudio_)
        return;
    for (const auto &req : requests) {
        switch (req.kind) {
        case LORDLY_AUDIO_REGISTER:
        case LORDLY_AUDIO_PENDING:
        case LORDLY_AUDIO_DIRECT:
            if (req.context == 0 || req.context == 1) {
                if (req.value >= 1 && req.value <= 128)
                    libmusAudio_->playSong(int(req.value));
            } else if (req.context >= 2 && req.context <= 6) {
                if (req.value >= 1 && req.value <= 740)
                    libmusAudio_->playSfx(int(req.value));
            }
            break;
        case LORDLY_AUDIO_RELEASE:
            if (req.context == 0 || req.context == 1)
                libmusAudio_->stopSong(8);
            break;
        case LORDLY_AUDIO_RESET:
            libmusAudio_->stopAll();
            break;
        case LORDLY_AUDIO_GAIN:
        case LORDLY_AUDIO_BUS_GAIN_PENDING: {
            const double g = std::clamp(double(req.value) / 32767.0, 0.0, 1.0);
            if (req.context < 2)
                audioSongGain_ = g;
            else
                audioSfxGain_ = g;
            libmusAudio_->setChannelGain(audioSongGain_, audioSfxGain_);
            break;
        }
        case LORDLY_AUDIO_BUS_GAIN: {
            const double g = std::clamp(double(req.value) / 32767.0, 0.0, 1.0);
            if (req.context & 2)
                audioSongGain_ = g;
            if (req.context & 1)
                audioSfxGain_ = g;
            libmusAudio_->setChannelGain(audioSongGain_, audioSfxGain_);
            break;
        }
        default:
            break;
        }
    }
    if (timer_->isActive() && !session_.preparing && soundOutput_ && !soundOutput_->isPlaying())
        startAudioStream();
}
void ScenePreview::startAudioStream() {
    if (!soundOutput_ || !transport_.sound || !transport_.sound->isChecked() ||
        session_.rom.revision() != 0)
        return;
    ensureAudioEngine();
    if (!libmusAudio_)
        return;
    if (soundOutput_->isPlaying())
        return;
    soundOutput_->setVolume(transport_.volume ? transport_.volume->value() / 100.0 : 0.8);
    try {
        soundOutput_->startStream(
            [this](int ticks) -> QByteArray {
                if (!libmusAudio_)
                    return {};
                return libmusAudio_->stepTicks(ticks);
            },
            1);
    } catch (const std::exception &) {
        // Silent fallback in headless / device-less environments.
    }
}
void ScenePreview::stopAudioStream() {
    if (soundOutput_)
        soundOutput_->stop();
}
void ScenePreview::resetAudioEngine() {
    stopAudioStream();
    audioSongGain_ = 1.0;
    audioSfxGain_ = 1.0;
    if (customMusicProvider_) {
        libmusAudio_.reset();
    } else if (libmusAudio_) {
        libmusAudio_->stopAll();
        libmusAudio_->setChannelGain(1.0, 1.0);
    }
}
void ScenePreview::hideEvent(QHideEvent *event) {
    stop();
    interaction_.cancelPositionPick();
    imageInput({});
    QWidget::hideEvent(event);
}
void ScenePreview::imageInput(LordlyImageInput input) {
    if (input.digital == session_.liveInput.digital &&
        input.stick_x == session_.liveInput.stick_x &&
        input.stick_y == session_.liveInput.stick_y &&
        input.controller_present == session_.liveInput.controller_present)
        return;
    branchInput();
    session_.liveInput = input;
}
void ScenePreview::branchInput() {
    if (seek_.active() && !session_.preparing)
        stop();
    session_.branchInput();
}
void ScenePreview::skipScene() {
    if (!session_.current || session_.current->stopped || !session_.current->playback.skipArmed())
        return;
    branchInput();
    session_.pendingPressed |= 0x1000;
    if (!timer_->isActive())
        step();
}
void ScenePreview::panelButton(quint16 bit) {
    if (!session_.current || session_.current->stopped ||
        (session_.current->playback.panels().empty() && !session_.hasDialogue() &&
         !session_.scriptInputControls))
        return;
    branchInput();
    session_.pendingPressed |= bit;
    setWaitingForPrompt(false);
    step();
    if (timer_->isActive() && session_.waitingOnInteractivePrompt())
        setWaitingForPrompt(true);
}
ScenePreview::~ScenePreview() {
    stop();
    // QWidget closes the focused child after derived members have been destroyed.
    for (auto field : dialogueNames_)
        disconnect(field, nullptr, this, nullptr);
}

void ScenePreview::setPortraitProvider(DialogueDrawing::PortraitProvider provider) {
    renderer_.setPortraitProvider(std::move(provider));
    refreshPortraits();
}
void ScenePreview::showGift(const SceneGift *gift) {
    if (!gift) {
        rewardEffects_->setText("Event gift and consequences unknown for this launch.");
        return;
    }
    const int item = gift->shown ? reward_->findData(int(*gift->shown)) : -1;
    QStringList lines{"Shown by the event · " +
                      (item >= 0 ? reward_->itemText(item) : QString("Unknown item"))};
    lines += gift->flags;
    for (int id : gift->grants) {
        const int index = id > 0 && id <= 254 ? reward_->findData(0x200 | id) : -1;
        const auto name = index < 0 ? QString("consumable %1").arg(id) : reward_->itemText(index);
        lines << QString("Inventory · Add one %1 if there is room").arg(name);
    }
    if (gift->grants.isEmpty())
        lines << "Inventory · No grant verified in the inspected event steps";
    rewardEffects_->setText(lines.join("\n"));
}
void ScenePreview::setItems(ItemData itemData, IconArtwork icons) {
    launch_.items = std::move(itemData);
    launch_.itemIcons = std::move(icons);
    const QSignalBlocker block(reward_);
    const int selected = reward_->currentData().toInt();
    reward_->clear();
    reward_->addItem("Use event reward", -1);
    for (int id = 1; id < launch_.items->entries().size(); ++id)
        reward_->addItem(decodeText(launch_.items->entries()[id].name).replace('\n', ' '), id);
    const auto rewardConsumables = ConsumableData::load(session_.rom);
    for (int id = 1; id < rewardConsumables.entries().size(); ++id)
        reward_->addItem(ScenePanels::rewardName(session_.rom, quint16(0x200 | id)), 0x200 | id);
    reward_->setCurrentIndex(qMax(0, reward_->findData(selected)));
    if (session_.resources)
        restart();
}
void ScenePreview::setGraduationOath(std::optional<GraduationOath> oath) {
    if (oath.has_value() == launch_.graduationOath.has_value() &&
        (!oath || oath->json() == launch_.graduationOath->json()))
        return;
    launch_.graduationOath = std::move(oath);
    if (session_.resources && session_.selector == GraduationOath::ceremonySceneSelector) {
        session_.clearHistory();
        restart();
    }
}
void ScenePreview::setBodyAnimations(BodyAnimationData::Pointer animations) {
    session_.bodyAnimations = std::move(animations);
    const auto classes = session_.bodyAnimations ? session_.bodyAnimations->classes()
                                                 : ClassData::load(session_.rom);
    settings_.setClasses(classes);
    refreshPortraits();
}

void ScenePreview::setArtwork(const ActorArtworkEdits &edits) {
    renderer_.setArtwork(edits);
    refreshPortraits();
}
void ScenePreview::refreshPortraits() {
    if (session_.current) {
        const auto target = seek_.target() >= 0 ? seek_.target() : session_.tick;
        restart();
        seekToUpdate(target);
    }
}
void ScenePreview::setDialogues(std::optional<Dialogues> dialogues) {
    if (dialogues.has_value() == session_.dialogues.has_value() &&
        (!dialogues || dialogues->json() == session_.dialogues->json()))
        return;
    session_.dialogues = std::move(dialogues);
    session_.clearHistory();
    restart();
}
void ScenePreview::setWaitingForPrompt(bool waiting) {
    if (waitingForPrompt_ == waiting)
        return;
    waitingForPrompt_ = waiting;
    setProperty("sceneWaitingForInput", waitingForPrompt_);

    transport_.showPrompt(waiting);
    updateWarning();
    emit promptWaitChanged(session_.sceneId, waitingForPrompt_);
}
void ScenePreview::imageButton(quint16 bit, bool down) {
    auto input = session_.liveInput;
    input.digital = down ? quint16(input.digital | bit) : quint16(input.digital & ~bit);
    imageInput(input);
    if (down && !timer_->isActive() && session_.current && !session_.current->stopped &&
        session_.current->playback.imageControlsEnabled())
        step();
}
void ScenePreview::selectScene(const ScenePrograms &programs, SceneId id, int mode,
                               std::optional<Dialogues> dialogues,
                               std::optional<SceneEvents> events) {
    if (selectionController_ && !selectionController_->canChange())
        return;
    interaction_.cancelPositionPick();
    stop();

    seek_.clearFailure();
    launchImageUi_->hide();
    settings_.reset();
    dialogueNamesUi_->hide();
    rewardUi_->hide();
    try {
        const int previousSelector = session_.selector;
        launch_.select(programs, id, mode, std::move(dialogues), std::move(events));
        const auto resource = programs.resource(id);
        const auto &program = session_.currentProgram;
        interaction_.resetCast(previousSelector != session_.selector);
        if (previousSelector != session_.selector) {
            const QSignalBlocker block(reward_);
            reward_->setCurrentIndex(0);
        }
        chapterChoice_->setVisible(session_.selector == 1073 && resource.selectors.contains(1077));
        missionTitleUi_->setVisible(session_.selector == 1078);
        if (daytimeUi_) {
            daytimeUi_->setVisible(std::any_of(program.commands.cbegin(), program.commands.cend(),
                                               [](const auto &c) { return c.opcode == 0xbc; }));
        }

        transport_.populateChoices(session_);
        const auto launch = SceneImages::launch(program);
        settings_.populate();
        const auto &commands = program.commands;
        dialogueNamesUi_->setVisible(std::any_of(commands.cbegin(), commands.cend(),
                                                 [](const auto &c) { return c.opcode == 0xbf; }));
        rewardUi_->setVisible(std::any_of(commands.cbegin(), commands.cend(), [](const auto &c) {
            return c.opcode == 0x62 && c.operands.size() == 2 && c.operands[1] == 34;
        }));
        {
            const QSignalBlocker block(launchImage_);
            launchImage_->clear();
            launchImage_->addItem(
                launch.image_row < 0
                    ? "Choose the event's launch image…"
                    : QString("Use scene selection (row %1)").arg(launch.image_row),
                -1);
            if (launch.resource_class == 4) {
                for (int row = 0; row < 69; ++row) {
                    try {
                        const auto image = SceneImages::presentationImage(session_.rom, row);
                        launchImage_->addItem(
                            QString("%1 · %2").arg(row).arg(SceneImages::catalog()[image].name),
                            row);
                    } catch (const Error &) {
                        // Some evolution rows select no supported image resource.
                    }
                }
                launchImageUi_->show();
            }
        }
        context_->setText(
            "Preview launch: flat terrain. Missing scene context pauses playback.\n"
            "World scenes use the common fresh-launch camera and paired background selectors.\n"
            "Scattered props use a fixed preview seed. Cutscene BGM and SFX play live via libmus "
            "(toggle Sound in the transport bar).");
        if (launch_.storyCastEnabled)
            context_->setText(context_->text() +
                              "\nThis scene uses the selected preview class pairs. Its "
                              "authored positions stay unchanged; equipment uses class defaults.");
        if (launch_.classDefaultsEnabled)
            context_->setText(context_->text() +
                              "\nClass Actors preview with class-default equipment.");
        context_->setText(
            context_->text() +
            "\nDialogue uses the preview names and current Actor "
            "matrices. Desktop cadence: one resource pass per step, drawn over the scene.");
        if (session_.selector == 0)
            context_->setText(context_->text() +
                              "\nHugo's Report uses the open save's categories and play time. "
                              "Without a save it starts at 00:00:00. "
                              "For report pages, open a native RAM dump from Hugo's Report in "
                              "Save. Paper, borders and lettering come from the open ROM.");
        if (session_.selector >= 1073 && session_.selector <= 1078)
            context_->setText(
                context_->text() +
                "\nTitle textures come from the ROM. Sparkle positions use a repeatable preview "
                "seed; desktop blending approximates the console.");
        contextSummary_ = context_->text();
        restart();
    } catch (const std::exception &e) {
        session_.resources.reset();

        showLaunchError(e);
    }
}
void ScenePreview::setSaveProvider(std::function<const SaveDocument *()> provider) {
    launch_.saveProvider = std::move(provider);
    settings_.enableSave();
}
void ScenePreview::setScenariosProvider(std::function<const Scenarios *()> provider) {
    launch_.scenariosProvider = std::move(provider);
}
void ScenePreview::setCustomMusicProvider(std::function<const CustomMusicLibrary *()> provider) {
    customMusicProvider_ = std::move(provider);
    libmusAudio_.reset();
}
void ScenePreview::selectEventLaunch(int row, int requestOffset) {
    if (selectionController_ && !selectionController_->canChange())
        return;
    if (session_.activeInputs() || !session_.resources || session_.selector < 0)
        return;

    settings_.selectEvent(row, requestOffset);
}
void ScenePreview::restart() {
    interaction_.cancelPositionPick();
    stop();

    seek_.clearFailure();
    resetAudioEngine();
    session_.reset();
    updateInputControls();
    if (!session_.resources) {
        present();
        return;
    }
    try {
        const auto inputs = session_.activeInputs();
        const auto plan = settings_.selectedPlan(inputs != nullptr);
        showGift(plan.gift ? &*plan.gift : nullptr);
        {
            const QSignalBlocker block(visitingUnit_);
            const int selected =
                visitingUnit_->currentIndex() < 0 ? -1 : visitingUnit_->currentData().toInt();
            visitingUnit_->clear();
            visitingUnit_->addItem("Visiting unit · sample party", -1);

            for (const auto &[id, name] : launch_.visitingUnits())
                visitingUnit_->addItem(name, id);
            const int found = visitingUnit_->findData(selected);
            visitingUnit_->setCurrentIndex(std::max(0, found));
        }
        SceneLaunchOptions options{visitingUnit_->currentData().toInt(),
                                   missionScenario_->value(),
                                   missionNumber_->value(),
                                   chapterChoice_->currentIndex(),
                                   reward_->currentData().toInt(),
                                   launchImage_->currentData().toInt()};
        options.cast = settings_.cast();
        for (int i = 0; i < 4; ++i)
            options.names[i] = dialogueNames_[i]->text();
        const auto notes = launch_.initialize(plan, options, renderer_.portraits());
        visitingUnit_->setVisible(session_.party && visitingUnit_->count() > 1);
        const bool inherited = plan.steps.size() > 1 || plan.tailCall >= 0;
        context_->setText(
            contextSummary_ + (session_.party ? "\n" + session_.party->description() : QString{}) +
            (inherited ? "\nPreceding scenes supply shared Actors, dialogue and scenery. "
                         "Event timing and setup acknowledgement are approximated."
                       : QString{}));
        if (inputs && inputs->captured())
            context_->setText(
                "Captured preview uses the supplied Actor state and qualified update window. "
                "Artwork comes from the current ROM/project; lighting and rasterization use the "
                "desktop renderer.");
        else if (inputs)
            context_->setText("Imported launch inputs supply the scene's cast, cameras, tint and "
                              "controller state. "
                              "Dialogue names use the editable preview fields. Toggle Sound to "
                              "audition audio; rendering uses the desktop engine.");
        for (quint32 opcode : {0x8fU, 0xbdU, 0xbeU}) {
            const bool used =
                std::any_of(plan.steps.cbegin(), plan.steps.cend(), [&](const auto &step) {
                    const auto &commands =
                        session_.resources
                            ->entries()[session_.resources->selectors()[step.selector]]
                            .program.commands;
                    return std::any_of(
                        commands.cbegin(), commands.cend(),
                        [=](const auto &command) { return command.opcode == opcode; });
                });
            if (used)
                context_->setText(
                    context_->text() +
                    (opcode == 0x8f ? "\nStory flags start clear in this preview. A saved game "
                                      "may choose different dialogue."
                     : opcode == 0xbd
                         ? (inputs ? "\nAlternate presentation follows the imported launch context."
                                   : "\nAlternate presentation is inactive in this preview.")
                     : plan.tailCall >= 0
                         ? "\nThe ending branch is selected to reach this scene."
                         : "\nChaos Frame uses the middle ending band for this preview."));
        }

        if (!notes.isEmpty())
            context_->setText(context_->text() + notes);
        renderer_.render(*session_.current, false);
        session_.checkpointLaunch();
        if (session_.preparing) {
            transport_.playing(true, true);
            seek_.prepare(false);
        }
        present();
        interaction_.fitStage();
    } catch (const std::exception &e) {
        showLaunchError(e);
    }
}
void ScenePreview::showLaunchError(const std::exception &e) {
    seek_.cancel();
    session_.reset();
    present();
    status_->setText(QString::fromUtf8(e.what()));
    transport_.showWarning(status_->text());
}
void ScenePreview::updateInputControls() {
    const auto inputs = session_.activeInputs();
    inputsStatus_->setText(inputs ? inputs->description() : QString{});
    clearInputs_->setEnabled(inputs != nullptr);

    settings_.setImported(inputs != nullptr);
}
void ScenePreview::step() {
    if (selectionController_ && !selectionController_->canChange())
        return;

    if (interaction_.positioning())
        interaction_.cancelPositionPick();
    seek_.clearFailure();
    session_.advance(renderer_);
    if (!session_.canAdvance())
        stop();
    present();
}
bool ScenePreview::seekUpdate(int tick, bool scrub) {
    if (selectionController_ && !selectionController_->canChange()) {
        const QSignalBlocker block(transport_.position);
        transport_.position->setValue(session_.tick);
        return false;
    }

    if (!session_.current || tick < 0 || tick > 30000)
        return false;
    interaction_.cancelPositionPick();
    stop();
    transport_.playing(true, session_.preparing);
    seek_.seekToUpdate(tick, scrub);
    return true;
}
bool ScenePreview::seekToUpdate(int tick) {
    return seekUpdate(tick, false);
}
bool ScenePreview::scrubToUpdate(int tick) {
    return seekUpdate(tick, true);
}
void ScenePreview::waitForSeekComplete() {
    seek_.waitForSeekComplete();
}
void ScenePreview::seekToCommand(int word) {
    if (selectionController_ && !selectionController_->canChange())
        return;
    if (!session_.current || word < 0)
        return;
    interaction_.cancelPositionPick();
    stop();
    transport_.playing(true, session_.preparing);
    seek_.seekToCommand(word);
}
void ScenePreview::setPreferredChoiceOption(int option) {
    session_.preferredChoiceOption = option == 2 ? 2 : 1;
    transport_.syncChoice(session_.preferredChoiceOption);
    if (!session_.current || session_.currentProgram.commands.isEmpty())
        return;
    const auto choices = SceneActions::choices(session_.currentProgram);
    if (choices.isEmpty())
        return;
    const auto &ch = choices.first();
    const int targetCmd = session_.preferredChoiceOption == 2
                              ? (ch.secondBegin < ch.secondEnd ? ch.secondBegin : ch.end)
                              : (ch.firstBegin < ch.firstEnd ? ch.firstBegin : ch.end);
    if (targetCmd >= 0 && targetCmd < session_.currentProgram.commands.size())
        seekToCommand(session_.currentProgram.commands[targetCmd].word);
}

void ScenePreview::updateWarning() {
    const bool waiting =
        waitingForPrompt_ || (!seek_.advancesDialogue() && session_.waitingOnInteractivePrompt());
    transport_.showWarning(SceneStatusPresenter::warning(session_, seek_.result(), waiting));
}
void ScenePreview::present() {
    transport_.present(session_);
    updateWarning();
    answerPath_->setVisible(session_.current && session_.current->playback.hasAnswerOutcome());
    emit timelineChanged(session_.sceneId, session_.commandTimes,
                         session_.current ? session_.current->activeWord : -1, session_.tick);
    reportExit();
    setProperty("sceneTick", session_.tick);
    setProperty("scenePreparing", session_.preparing);
    setProperty("sceneStopped", !session_.current || session_.current->stopped);
    setProperty("sceneWaitingForInput", waitingForPrompt_);
    int menuChoice = -1;
    if (session_.current && !session_.current->playback.panels().empty()) {
        const auto &menu = session_.current->playback.panels().entities().last();
        if (!menu.payload.isEmpty() && u32(menu.payload, 0x600) == 0x21003 &&
            u8(menu.payload, 0x5f0) == 6 && u16(menu.record, 0x18) == 255 &&
            !u16(menu.record, 0x28))
            menuChoice = u8(menu.record, 0x22);
    }
    setProperty("sceneBriefingMenuChoice", menuChoice);
    setProperty("sceneFocusedDialogueState",
                session_.current && session_.current->dialogue
                    ? session_.current->dialogue->focusedState(
                          session_.current->playback.dialogue()->resources)
                    : -1);
    setProperty("sceneAudioRequests",
                session_.current && session_.current->playback.audio()
                    ? qulonglong(session_.current->playback.audio()->requestCount())
                    : qulonglong(0));
    setProperty("sceneDialogueState", session_.current && session_.current->dialogue
                                          ? session_.current->dialogue->state(
                                                0, session_.current->playback.dialogue()->resources)
                                          : -1);

    frame_ = interaction_.presentFrame();
    interaction_.presentObjects();
    if (session_.current) {
        for (const auto &panel : session_.current->playback.panels().entities()) {
            if (!panel.reward)
                continue;
            rewardUi_->show();
            if (session_.current->playback.hasAnswerOutcome())
                showGift(session_.current->playback.answerGift());
        }
        if (session_.current->reason.contains("Choose a preview reward"))
            rewardUi_->show();
    }
    const auto notice = seek_.result().failure == SceneSeekController::Failure::None
                            ? QString{}
                            : SceneStatusPresenter::warning(session_, seek_.result(), false);
    status_->setText(
        SceneStatusPresenter::details(session_, launch_.flagNames, menuChoice, notice, *reward_));
}
void ScenePreview::reportExit() {
    emit exitReached(session_.sceneId, session_.current ? session_.current->exitWord : -1,
                     session_.current ? session_.current->unfinishedActors : QSet<int>{},
                     session_.current && session_.current->unfinishedFade,
                     session_.current ? session_.current->unfinishedPan : 0,
                     session_.current && session_.current->pausedMovement);
}

void ScenePreview::importPlaybackInputs(const QByteArray &bytes) {
    const auto previous = session_;
    const auto context = context_->text();
    session_.importInputs(bytes);
    restart();
    if (!session_.current) {
        const auto reason = status_->text();
        session_ = previous;
        context_->setText(context);
        updateInputControls();
        if (session_.preparing)
            seek_.prepare(false);
        present();
        throw Error(reason);
    }
}
void ScenePreview::clearPlaybackInputs() {
    session_.removeInputs();
    restart();
}

} // namespace lordly
