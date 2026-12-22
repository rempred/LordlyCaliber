#include "app/scene_transport_bar.h"
#include "engine/scene_actions.h"
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lordly {
void SceneTransportBar::build(QVBoxLayout *layout) {
    auto *bar = new QWidget;
    bar->setObjectName("sceneTransportBar");
    auto controls = new QHBoxLayout(bar);
    controls->setContentsMargins(0, 0, 0, 0);
    play = new QPushButton("Play");
    play->setCheckable(true);
    play->setObjectName("scenePlay");
    step = new QPushButton("Step");
    step->setObjectName("sceneStep");
    auto fit = new QPushButton("Fit stage");
    fit->setObjectName("sceneFitStage");
    loop = new QCheckBox("Loop");
    loop->setObjectName("sceneLoop");
    position = new QSpinBox;
    position->setObjectName("scenePosition");
    position->setRange(0, 30000);
    position->setKeyboardTracking(false);
    rate = new QSpinBox;
    rate->setRange(1, 120);
    rate->setValue(30);
    rate->setSuffix(" steps/s");
    auto beginning = new QPushButton("Restart");
    beginning->setToolTip("Return to the first update of this scene");
    connect(beginning, &QPushButton::clicked, this, &SceneTransportBar::restartRequested);
    connect(fit, &QPushButton::clicked, this, &SceneTransportBar::fitRequested);
    controls->addWidget(beginning);
    controls->addWidget(play);
    controls->addWidget(step);
    skip = new QPushButton("Skip scene (Enter)");
    skip->setObjectName("sceneSkip");
    controls->addWidget(skip);
    controls->addWidget(loop);
    sound = new QCheckBox("Sound");
    sound->setObjectName("sceneSoundEnabled");
    sound->setToolTip("Play cutscene BGM and sound effects live using the built-in libmus engine.");
    sound->setChecked(qEnvironmentVariable("QT_QPA_PLATFORM") != "offscreen");
    controls->addWidget(sound);
    volume = new QSlider(Qt::Horizontal);
    volume->setObjectName("sceneSoundVolume");
    volume->setRange(0, 100);
    volume->setValue(80);
    volume->setFixedWidth(72);
    volume->setToolTip("Cutscene preview audio volume");
    controls->addWidget(volume);
    controls->addWidget(new QLabel("Update"));
    controls->addWidget(position);
    rate->setObjectName("scenePlaybackRate");
    controls->addWidget(rate);
    choicePath = new QComboBox;
    choicePath->setObjectName("sceneChoicePath");
    choicePath->setToolTip(
        "Select which player choice branch to follow during preview and scrubbing.");
    choicePath->hide();
    controls->addWidget(choicePath);
    connect(choicePath, &QComboBox::currentIndexChanged, this, [this] {
        if (choicePath->currentIndex() < 0)
            return;
        emit choiceChanged(choicePath->currentData().toInt());
    });
    transportState = new QLabel;
    transportState->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    controls->addWidget(transportState, 1);
    controls->addStretch();
    controls->addWidget(fit);

    layout->addWidget(bar);
    warning_ = new QLabel;
    warning_->setObjectName("scenePlaybackWarning");
    warning_->setTextFormat(Qt::PlainText);
    warning_->setWordWrap(true);
    warning_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
    warning_->setStyleSheet("QLabel { color: #48200b; background: #ffe5b4; border-left: 3px solid "
                            "#98430c; padding: 2px 6px; }");
    warning_->hide();
    layout->addWidget(warning_);
    imageControlsUi = new QWidget;
    imageControlsUi->setObjectName("sceneImageControls");
    auto imageButtons = new QHBoxLayout(imageControlsUi);
    imageButtons->setContentsMargins(0, 0, 0, 0);
    imageButtons->addWidget(new QLabel("Image controls"));
    const struct {
        const char *label;
        const char *name;
        quint16 bit;
    } buttons[]{{"Left", "imagePanLeft", 0x200}, {"Right", "imagePanRight", 0x100},
                {"Up", "imagePanUp", 0x800},     {"Down", "imagePanDown", 0x400},
                {"Zoom in", "imageZoomIn", 8},   {"Zoom out", "imageZoomOut", 4}};
    for (const auto &spec : buttons) {
        auto button = new QPushButton(QString::fromLatin1(spec.label));
        button->setObjectName(QString::fromLatin1(spec.name));
        imageButtons->addWidget(button);
        connect(button, &QPushButton::pressed, this,
                [this, bit = spec.bit] { imageButton(bit, true); });
        connect(button, &QPushButton::released, this,
                [this, bit = spec.bit] { imageButton(bit, false); });
    }
    imageButtons->addWidget(new QLabel("Arrow keys · + / − to zoom"));
    imageButtons->addStretch();
    imageControlsUi->hide();
    layout->addWidget(imageControlsUi);
    panelControlsUi = new QWidget;
    auto panelButtons = new QHBoxLayout(panelControlsUi);
    panelButtons->setContentsMargins(0, 0, 0, 0);
    panelButtons->addWidget(new QLabel("Scene / dialogue controls"));
    const struct {
        const char *label;
        const char *name;
        quint16 bit;
    } panelSpecs[]{{"Up", "panelUp", 0x800},
                   {"Down", "panelDown", 0x400},
                   {"Confirm (A)", "panelConfirm", 0x8000},
                   {"Cancel (B)", "panelCancel", 0x4000}};
    for (const auto &spec : panelSpecs) {
        auto button = new QPushButton(QString::fromLatin1(spec.label));
        button->setObjectName(QString::fromLatin1(spec.name));
        panelButtons->addWidget(button);
        connect(button, &QPushButton::clicked, this, [this, bit = spec.bit] { panelButton(bit); });
    }
    panelButtons->addWidget(new QLabel("Arrow keys · A / B"));
    panelButtons->addStretch();
    panelControlsUi->hide();
    layout->addWidget(panelControlsUi);
}
void SceneTransportBar::populateChoices(const ScenePreviewSession &session) {
    const auto &program = session.currentProgram;
    const auto &dialogues = session.dialogues;

    const QSignalBlocker block(choicePath);
    const int prevOption = session.preferredChoiceOption;
    choicePath->clear();
    const auto choices = SceneActions::choices(program);
    if (!choices.isEmpty()) {
        QString opt1 = tr("Option 1"), opt2 = tr("Option 2");
        const auto &cc = program.commands[choices.first().command];
        if (dialogues && cc.operands.size() >= 3 && (cc.operands[1] & 0xffffff00U) != 0x08880000U &&
            (cc.operands[2] & 0xffffff00U) != 0x08880000U) {
            const quint16 arc = quint16(cc.operands[1]), raw = quint16(cc.operands[2]);
            const int group = raw & 0xc000;
            if (group == 0 || group == 0x8000) {
                const auto tbl = group ? Dialogues::Table::Alternate : Dialogues::Table::Primary;
                try {
                    if ((raw & 0x3fff) < dialogues->entryCount(tbl, arc)) {
                        const auto sum =
                            Dialogues::summarize(dialogues->entry(tbl, arc, raw & 0x3fff));
                        if (sum.isChoice && !sum.option1.isEmpty() && !sum.option2.isEmpty()) {
                            opt1 = sum.option1;
                            opt2 = sum.option2;
                        }
                    }
                } catch (const std::exception &) {
                }
            }
        }
        choicePath->addItem(tr("Choice: 1. %1").arg(opt1), 1);
        choicePath->addItem(tr("Choice: 2. %1").arg(opt2), 2);
        const int found = choicePath->findData(prevOption);
        choicePath->setCurrentIndex(qMax(0, found));
    }
    choicePath->setVisible(!choices.isEmpty());
}

void SceneTransportBar::syncChoice(int option) {
    const QSignalBlocker block(choicePath);
    const int idx = choicePath->findData(option);
    if (idx >= 0)
        choicePath->setCurrentIndex(idx);
}

void SceneTransportBar::playing(bool enabled, bool preparing) {
    const QSignalBlocker block(play);
    play->setChecked(enabled);
    play->setText(enabled ? (preparing ? tr("Pause setup") : tr("Pause")) : tr("Play"));
}

void SceneTransportBar::present(ScenePreviewSession &session) {
    const auto summary = session.preparing           ? tr("Preparing scene…")
                         : !session.current          ? tr("No active scene")
                         : session.current->finished ? tr("Scene ended")
                         : session.current->stopped  ? session.current->reason
                                                     : QString{};
    transportState->setText(transportState->fontMetrics().elidedText(
        summary, Qt::ElideRight, qMax(64, transportState->width())));
    transportState->setToolTip(summary);
    const QSignalBlocker block(position);
    position->setValue(session.tick);
    const bool canAdvance = session.current && !session.current->stopped && session.tick < 30000;
    if (session.current && session.resources) {
        const auto &active = session.current->playback.director();
        const auto key = qMakePair(active.resourceKey(), active.isContinuation());
        if (key != session.inputResource) {
            session.inputResource = key;
            const auto &bank =
                key.second ? session.resources->continuations() : session.resources->entries();
            const auto it = bank.constFind(key.first);
            session.scriptInputControls =
                it != bank.cend() &&
                std::any_of(it->program.commands.cbegin(), it->program.commands.cend(),
                            [](const auto &command) { return command.opcode == 0x57; });
        }
    }
    play->setEnabled(session.current.has_value());
    step->setEnabled(canAdvance && !session.preparing);
    position->setEnabled(!session.preparing);
    skip->setVisible(session.current && session.current->playback.skipArmed());
    skip->setEnabled(canAdvance);
    imageControlsUi->setVisible(session.current &&
                                session.current->playback.imageControlsEnabled());
    imageControlsUi->setEnabled(canAdvance);
    panelControlsUi->setVisible(session.current &&
                                (!session.current->playback.panels().empty() ||
                                 session.hasDialogue() || session.scriptInputControls));
    panelControlsUi->setEnabled(canAdvance);

    syncChoice(session.preferredChoiceOption);
}
void SceneTransportBar::showWarning(const QString &text) {
    warning_->setText(text);
    warning_->setVisible(!text.isEmpty());
}
void SceneTransportBar::showPrompt(bool waiting) {
    if (panelControlsUi) {
        if (auto *confirmBtn = panelControlsUi->findChild<QPushButton *>("panelConfirm")) {
            confirmBtn->setStyleSheet(waiting
                                          ? "QPushButton { border: 2px solid #b5541b; background: "
                                            "#f8e5be; color: #3a1f04; font-weight: bold; }"
                                          : QString{});
        }
    }
}

QString SceneStatusPresenter::warning(const ScenePreviewSession &session,
                                      const SceneSeekController::Result &result, bool waiting) {
    using Failure = SceneSeekController::Failure;
    switch (result.failure) {
    case Failure::Predecessor:
        return "The event predecessor did not reach this scene's entry. " + result.reason;
    case Failure::UpdateLimit:
        return "That action was not reached on this playback branch within 30000 updates.";
    case Failure::BranchMiss:
        return "That action was not reached on this playback branch.";
    case Failure::PlaybackStopped:
        return QString("Playback stopped at update %1. %2").arg(result.tick).arg(result.reason);
    case Failure::None:
        break;
    }
    const auto &state = session.current;
    if (state && state->stopped && !state->finished)
        return state->reason.isEmpty() ? QString("Playback stopped at update %1.").arg(session.tick)
                                       : state->reason;
    (void)waiting;
    return {};
}

QString SceneStatusPresenter::details(const ScenePreviewSession &session,
                                      const QMap<int, QString> &flagNames, int menuChoice,
                                      const QString &notice, const QComboBox &reward) {
    const auto &current = session.current;
    if (!current)
        return "No active scene.";
    const auto &director = current->playback.director();
    const QString approxNote =
        current->approximatedServiceCount > 0
            ? QString("\nPreview approximated %1 non-stage service step(s) (last: %2).")
                  .arg(current->approximatedServiceCount)
                  .arg(current->lastApproximatedService)
            : QString{};
    QString text = QString("Step %1 · selector %2 · word %3%4%5%6")
                       .arg(session.tick)
                       .arg(director.selector())
                       .arg(director.state().cursor)
                       .arg(current->reason.isEmpty() ? QString{} : " · " + current->reason)
                       .arg(current->backgroundName.isEmpty()
                                ? QString{}
                                : "\nBackground channels: " + current->backgroundName)
                       .arg(approxNote);
    if (current->dialogue && current->playback.dialogue()) {
        const auto sources =
            current->dialogue->sourceLabels(current->playback.dialogue()->resources);
        if (!sources.isEmpty())
            text += "\n" + sources.join("\n");
    }
    for (const auto &panel : current->playback.panels().entities()) {
        if (!panel.reward)
            continue;
        const int item = reward.findData(int(*panel.reward));
        const auto name =
            item >= 0 ? reward.itemText(item) : ScenePanels::rewardName(session.rom, *panel.reward);
        const auto source = reward.currentData().toInt() >= 0 ? "Sample reward" : "Launch reward";
        text += QString("\n%1 · %2").arg(source, name);
    }
    if (menuChoice >= 0)
        text += QString("\nBriefing menu · Option %1 selected. Use Up or Down, then A.")
                    .arg(menuChoice + 1);
    if (current->playback.hasAnswerOutcome() && !director.isContinuation()) {
        const auto reaction = session.resources->entries().constFind(director.resourceKey());
        if (reaction != session.resources->entries().cend())
            text += "\nReaction · " + reaction->name;
    }
    if (current->playback.display().black())
        text += "\nDisplay blacked out by scene command.";
    for (const auto &[id, set] : current->playback.writtenStoryFlags().asKeyValueRange()) {
        const auto name = flagNames.value(id, QString("Flag %1").arg(id));
        text += QString("\n%1 %2").arg(name, set ? "set" : "cleared");
    }
    if (session.preparing)
        text.prepend("Preparing inherited scene…\n");
    if (!notice.isEmpty() && notice != current->reason)
        text += "\n" + notice;
    if (!current->playback.ribbons().empty())
        text += "\nPath ribbons: native curve and timing; approximate strip texture and edge "
                "drawing.";
    if (current->playback.iris() && !current->playback.iris()->record().isEmpty())
        text += "\nIris: native layers, timing and mesh; desktop "
                "capture and approximate edge blending.";
    if (!current->playback.panels().empty())
        text += "\nPanels: native timing and layout; approximate frame and glyph rendering.";
    const auto &audio = *current->playback.audio();
    if (audio.requestCount() || audio.hasEntryState()) {
        int entryVoices = 0;
        for (const auto count : audio.inputs().voices)
            entryVoices += int(count);
        text += QString("\nSilent audio preview. %1 service requests. %2")
                    .arg(audio.requestCount())
                    .arg(audio.hasEntryState()
                             ? QObject::tr("%1 active voices at scene entry.").arg(entryVoices)
                             : QObject::tr("Using preview channel state."));
    }
    if (audio.state().envelope_present && !audio.state().unknown_level)
        text += QObject::tr("\nVolume envelope %1. %2 updates remaining.")
                    .arg(audio.state().level)
                    .arg(audio.state().remaining);
    for (const auto &request : audio.requests()) {
        if (request.kind == LORDLY_AUDIO_CONTROL)
            text += QObject::tr("\nChannel %1 received controller %2.")
                        .arg(request.context)
                        .arg(request.value);
    }
    if (const auto &request = audio.lastDelivery()) {
        using D = SceneAudioDelivery;
        QString detail;
        switch (request->destination) {
        case D::Registered:
            detail = QString("Audio register %1 holds request %2.")
                         .arg(request->registerSlot)
                         .arg(request->stored);
            break;
        case D::Queue:
            detail = QString("Queued sound %1 from request %2.")
                         .arg(request->stored)
                         .arg(request->argument);
            break;
        case D::DefaultGain:
        case D::IndexedGain:
            detail = QString("Gain %1 sent to channel 0x%2.")
                         .arg(qint32(request->stored))
                         .arg(request->channel, 8, 16, QChar('0'));
            break;
        case D::Suppressed:
            detail = "Game mode 12 suppressed the null-channel request.";
            break;
        case D::Pending:
            detail = QString("Pending channel request %1.").arg(request->argument);
            break;
        }
        text += "\n" + detail;
    }
    if (const auto index = audio.missingGain())
        text += QString("\nSound gain %1 uses a starting volume from game memory. "
                        "The preview omits that volume.")
                    .arg(*index);

    return text;
}

} // namespace lordly
