#include "app/attack_effect_editor.h"
#include "app/attack_audio_editor.h"
#include "app/attack_controls.h"
#include "app/attack_effect_assignment.h"
#include "app/audio_cue_view.h"
#include "app/effect_artwork.h"
#include "app/effect_composer.h"
#include "app/effect_preview_widget.h"
#include "app/recovery_draft.h"
#include "engine/attack_data.h"
#include "engine/attack_visual.h"
#include "engine/effect_player.h"
#include "engine/effect_resources.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedLayout>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>
namespace lordly {
using namespace attack_controls;
AttackEffectEditor::AttackEffectEditor(Project *p, int attack, int classId, QWidget *parent)
    : QDialog(parent), project_(p), attack_(attack), classId_(classId) {
    setObjectName("attackEffectEditor");

    setWindowTitle("Attack Presentation");
    resize(1160, 680);
    if (!canAssignAttackEffect(*p, attack))
        throw Error("Choose an existing attack or a resolved spell to edit its effect");
    const auto &a = p->attacks()->entry(attack);
    visual_ = a.visual;
    history_ << visual_;
    inherited_ = u8(a.data, 0) < 2 ? -1 : EffectPlayer::retailEffect(a.animation);

    pages_ = new QStackedLayout(this);
    auto workspace = new QWidget;
    pages_->addWidget(workspace);
    auto root = new QVBoxLayout(workspace);
    auto heading = new QHBoxLayout;
    root->addLayout(heading);
    auto headingLabel = note("Attack Presentation · " + AttackData::displayName(a), heading);
    headingLabel->setTextFormat(Qt::PlainText);
    heading->setStretch(0, 1);
    auto font = headingLabel->font();
    font.setBold(true);
    headingLabel->setFont(font);
    undo_ = new QPushButton("Undo");
    redo_ = new QPushButton("Redo");
    undo_->setObjectName("effectUndo");
    redo_->setObjectName("effectRedo");
    heading->addWidget(undo_);
    heading->addWidget(redo_);
    connect(undo_, &QPushButton::clicked, this, [this] { history(-1); });
    connect(redo_, &QPushButton::clicked, this, [this] { history(1); });

    auto split = new QSplitter;
    split->setChildrenCollapsible(false);
    root->addWidget(split, 1);
    auto left = new QWidget;
    auto scene = new QVBoxLayout(left);
    scene->setContentsMargins(0, 0, 0, 0);
    split->addWidget(left);
    stage_ = new EffectPreviewWidget(project_, EffectPreviewWidget::Presentation);
    scene->addWidget(stage_, 1);
    auto playback = stage_->controller();
    auto tabs = new QTabWidget;
    tabs->setObjectName("attackPresentationTabs");
    tabs->setUsesScrollButtons(false);
    split->addWidget(tabs);
    split->setSizes({490, 640});
    auto page = [tabs](QString name) {
        auto scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        auto contents = new QWidget;
        auto layout = new QVBoxLayout(contents);
        scroll->setWidget(contents);
        tabs->addTab(scroll, name);
        return layout;
    };
    auto sourcePane = new QWidget;
    auto source = new QVBoxLayout(sourcePane);
    tabs->insertTab(0, sourcePane, "Visual source");
    auto artwork = page("Artwork && movement");
    auto sound = page("Sound cues");
    auto timingPage = page("Timing && contacts");
    note("Changes apply to every class using this attack.", source);
    auto commands = new QHBoxLayout;
    source->addLayout(commands);
    auto replace = new QPushButton("Replace effect…");
    replace->setObjectName("replaceAttackEffect");
    auto menu = new QMenu(replace);
    menu->addAction("From ROM effects…", this, [this] { guarded([this] { chooseRom(); }); });
    menu->addAction("From Art Library…", this, [this] { guarded([this] { chooseLibrary(); }); });
    menu->addAction("From files…", this, [this] {
        guarded([this] {
            const auto paths = QFileDialog::getOpenFileNames(
                this, "Import effect frames", {}, "Animation frames (*.png *.zip *.json)");
            if (!paths.isEmpty())
                importFiles(paths);
        });
    });
    replace->setMenu(menu);
    commands->addWidget(replace);
    menu->addAction("Copy from another attack…", this,
                    [this] { guarded([this] { chooseAttack(); }); });
    compose_ = new QPushButton("Create effect…");
    compose_->setObjectName("composeAttackEffect");
    commands->addWidget(compose_);
    connect(compose_, &QPushButton::clicked, this, [this] {
        guarded([this] {
            EffectComposition model;
            const bool existing = visual_.frames && EffectComposition::contains(*visual_.frames);
            if (existing)
                model = EffectComposition::fromAsset(*visual_.frames);

            auto composer = std::make_unique<EffectComposer>(project_, model, this);
            if (!existing && visual_.frames && !composer->addPiece(*visual_.frames))
                return;
            auto tool = composer.release();
            showTool(tool, [this, tool] { record(replaceVisualSource(visual_, tool->asset())); });
        });
    });
    auto restore = new QPushButton("Restore original effect");
    restore->setObjectName("restoreAttackEffect");
    commands->addWidget(restore);
    connect(restore, &QPushButton::clicked, this, [this] { record({}); });
    commands->addStretch();
    source_ = note({}, source);
    source_->setObjectName("effectSource");
    replace->setToolTip("119 independent effects. Imports support up to 300 frames, 256 × 256 "
                        "pixels and 30 seconds.");

    auto exportRow = new QHBoxLayout;
    source->addLayout(exportRow);
    exportFrame_ = new QPushButton("Export…");
    exportFrame_->setObjectName("effectExportFrame");
    exportRow->addWidget(exportFrame_);

    auto editSounds = new QPushButton("Edit sounds / timing");
    editSounds->setObjectName("editAttackSounds");
    exportRow->addWidget(editSounds);
    connect(editSounds, &QPushButton::clicked, this, [tabs] { tabs->setCurrentIndex(2); });
    audio_ = new AudioCueView([playback](int tick) { playback->seek(tick); });
    audio_->setRom(project_->rom());
    audio_->auditionStarted = [playback] { playback->pause(); };
    source->addWidget(audio_, 1);
    connect(tabs, &QTabWidget::currentChanged, this, [this, playback, sound](int index) {
        audio_->stopAudition();
        if (sounds_)
            sounds_->stopAudition();
        if (index != 2 || sounds_)
            return;
        sounds_ = new AttackAudioEditor(project_, attack_, visual_);
        sound->addWidget(sounds_);
        connect(sounds_, &AttackAudioEditor::auditionStarted, playback,
                &EffectPlaybackController::pause);
        connect(sounds_, &AttackAudioEditor::audioEdited, this, [this] {
            auto v = visual_;
            v.audio = sounds_->audio();
            record(v);
        });
    });
    connect(playback, &EffectPlaybackController::starting, this, [this, playback] {
        audio_->stopAudition();
        if (sounds_)
            sounds_->stopAudition();
        playback->volume = audio_->previewVolume();
    });
    connect(playback, &EffectPlaybackController::changed, this,
            [this, playback] { audio_->setTick(playback->currentTick()); });
    auto contactSetup = new QWidget;
    auto contactRow = new QHBoxLayout(contactSetup);
    contactRow->setContentsMargins(0, 0, 0, 0);
    contactRow->addWidget(new QLabel("Sample targets"));
    sampleTargets_ = new QComboBox;
    sampleTargets_->setObjectName("effectSampleTargets");
    sampleTargets_->setToolTip(
        "Supply targets for visual playback. A battle chooses targets from its live formation.");
    sampleTargets_->addItem(a.targetSide == 3 ? "Caster" : "Cycle five slots", -1);
    if (a.targetSide != 3)
        for (int cell = 0; cell < 9; ++cell)
            sampleTargets_->addItem(QString("One actor in slot %1").arg(cell + 1), cell);
    contactRow->addWidget(sampleTargets_);
    contactRow->addWidget(new QLabel("Go to contact"));
    contacts_ = new QComboBox;
    contacts_->setObjectName("effectContacts");
    contactRow->addWidget(contacts_, 1);

    sampleTargets_->setEnabled(a.targetPattern == 11 ||
                               usesRetailSixStrikes(a, retailTargetPattern(p->rom(), a)));
    if (!sampleTargets_->isEnabled())
        sampleTargets_->setItemText(0, "Use sample formation");
    timingPage->addWidget(contactSetup);
    connect(sampleTargets_, &QComboBox::currentIndexChanged, this, [this] { render(); });
    connect(contacts_, &QComboBox::activated, this,
            [this, playback](int index) { playback->seek(contacts_->itemData(index).toInt()); });
    connect(stage_, &EffectPreviewWidget::stageChanged, this, [this] {
        contacts_->clear();
        contacts_->setEnabled(false);
        exportFrame_->setEnabled(false);
        audio_->setMessage(
            inherited_ < 0 && visual_.nativeEffect < 0 && !visual_.frames
                ? "No separate visual effect. Preview class motion for animation sounds."
                : "Preparing effect sound cues…");
    });
    connect(playback, &EffectPlaybackController::clipReady, this, [this, playback] {
        const auto &result = playback->clip();
        if (!result.error.isEmpty()) {
            audio_->setMessage("Sound trace unavailable: " + result.error);
            notice_->setText(
                "The preview could not finish. Your existing effect is preserved until Apply.");
            return;
        }
        for (const auto &hit : result.contacts) {
            const QString side = hit.target < 9 ? "enemy" : "player";
            contacts_->addItem(QString("%1 · %2 slot %3 · tick %4")
                                   .arg(contacts_->count() + 1)
                                   .arg(side)
                                   .arg(hit.target % 9 + 1)
                                   .arg(hit.tick),
                               hit.tick);
        }
        contacts_->setEnabled(!result.contacts.isEmpty());
        if (result.contacts.isEmpty())
            contacts_->addItem("No visual contacts recorded");
        const int effect = visual_.nativeEffect < 0 ? inherited_ : visual_.nativeEffect;
        audio_->setCues(result.audio, effectNames(project_->rom()).value(effect, "Imported effect"),
                        true);

        exportFrame_->setEnabled(result.ticks > 0);
        sourceArtwork_ = result.artwork;
        refreshArtwork();
    });
    auto exports = new QMenu(exportFrame_);
    exportFrame_->setMenu(exports);
    exports->addAction("Current frame · PNG…", this, [this] {
        stage_->controller()->pause();
        guarded([this] {
            const auto path = QFileDialog::getSaveFileName(this, "Export displayed effect frame",
                                                           "effect-frame.png", "PNG image (*.png)");
            if (!path.isEmpty())
                exportRenderedFrame(path);
        });
    });
    for (const auto format :
         {EffectExport::AnimatedPng, EffectExport::FramesZip, EffectExport::Webm}) {
        const QString title = format == EffectExport::AnimatedPng ? "Full sequence · Animated PNG…"
                              : format == EffectExport::FramesZip ? "Full sequence · PNG frame ZIP…"
                                                                  : "Full sequence · WebM…";
        exports->addAction(title, this, [this, format] {
            guarded([this, format] {
                const QString filter = format == EffectExport::AnimatedPng ? "Animated PNG (*.png)"
                                       : format == EffectExport::FramesZip
                                           ? "PNG frame sequence (*.zip)"
                                           : "WebM video (*.webm)";
                const auto path = QFileDialog::getSaveFileName(this, "Export full effect sequence",
                                                               "effect-sequence", filter);
                if (!path.isEmpty() && exportRenderedSequence(path, format))
                    notice_->setText("Full effect sequence exported at 30 ticks per second.");
            });
        });
    }
    stage_->setToolTip(
        "Play previews the effect and its sounds. Character motion sounds are separate.");
    // A splitter cannot propagate the wrapped cue summary's height-for-width.
    connect(playback, &EffectPlaybackController::clipReady, sourcePane, [sourcePane, source] {
        sourcePane->setMinimumHeight(source->minimumHeightForWidth(source->minimumSize().width()));
    });
    auto timing = new QFormLayout;
    timingPage->addLayout(timing);
    delay_ = spin("effectDelay", 0, 300);
    delay_->setSuffix(" ticks");
    timing->addRow("Delay before effect", delay_);
    note("30 ticks = 1 second. This delays the visual effect; it does not change damage, healing, "
         "targets or attack counts.",
         timingPage);
    connect(delay_, &QSpinBox::valueChanged, this, [this](int n) {
        if (!refreshing_) {
            auto v = visual_;
            v.delay = n;
            record(v);
        }
    });

    timingPage->addStretch();
    buildArtwork(artwork);
    notice_ = note({}, root);
    notice_->setObjectName("effectNotice");
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->setObjectName("effectButtons");
    buttons->button(QDialogButtonBox::Ok)->setText("Apply to attack");
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        guarded([this] {
            visual_.validate();
            accept();
        });
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    new RecoveryDraft(this, "Unconfirmed attack effect edit", [this] {
        auto data = *project_->attacks();
        auto a = data.entry(attack_);
        a.visual = visual_;
        data.set(attack_, a);
        return QJsonObject{{"attacks", data.json()}};
    });
    refresh();
    render();
}

void AttackEffectEditor::showTool(QDialog *tool, std::function<void()> apply) {
    stage_->controller()->pause();
    auto previous = pages_->currentWidget();
    tool->setWindowFlags(Qt::Widget);
    pages_->addWidget(tool);
    pages_->setCurrentWidget(tool);
    connect(tool, &QDialog::finished, this,
            [this, tool, previous, apply = std::move(apply)](int result) {
                pages_->setCurrentWidget(previous);
                pages_->removeWidget(tool);
                tool->deleteLater();
                if (result == QDialog::Accepted)
                    guarded(apply);
            });
}
void AttackEffectEditor::guarded(const std::function<void()> &fn) {
    notice_->clear();
    try {
        fn();
    } catch (const std::exception &e) {
        notice_->setText(QString::fromUtf8(e.what()));
    }
}
void AttackEffectEditor::setVisual(const AttackVisual &v) {
    record(v);
}
void AttackEffectEditor::record(const AttackVisual &v) {
    notice_->clear();
    try {
        v.validate();
        validateEffectArtwork(project_->rom(), v);
        if (v == visual_)
            return;
        auto candidate = *project_->attacks();
        auto attack = candidate.entry(attack_);
        attack.visual = v;
        candidate.set(attack_, attack); // Check capacity before accepting an unfinished draft.
        if (v.frames && visual_.nativeEdited())
            notice_->setText(visualReplacementNotice);
        if (v.frames || v.nativeEffect != visual_.nativeEffect)
            sourceArtwork_.clear();
        visual_ = v;
        history_.resize(historyIndex_ + 1);
        history_ << v;
        ++historyIndex_;
        refresh();
        render();
    } catch (const std::exception &e) {
        refresh();
        notice_->setText(QString::fromUtf8(e.what()));
    }
}
void AttackEffectEditor::history(int n) {
    const int at = historyIndex_ + n;
    if (at < 0 || at >= history_.size())
        return;
    notice_->clear();
    if (history_[at].frames && visual_.nativeEdited())
        notice_->setText(visualReplacementNotice);
    historyIndex_ = at;
    if (visual_.nativeEffect != history_[at].nativeEffect || history_[at].frames)
        sourceArtwork_.clear();
    visual_ = history_[at];
    refresh();
    render();
}
void AttackEffectEditor::refresh() {
    QScopedValueRollback guard(refreshing_, true);
    if (sounds_)
        sounds_->syncVisual(visual_);
    delay_->setValue(visual_.delay);
    delay_->setEnabled(inherited_ >= 0 || visual_.nativeEffect >= 0 || visual_.frames.has_value());
    const int selected = frames_->currentRow();
    frames_->clear();
    const bool composed = visual_.frames && EffectComposition::contains(*visual_.frames);
    frameControls_->setVisible(visual_.frames.has_value() && !composed);
    compositionHelp_->setVisible(composed);
    compose_->setText(composed ? "Edit pieces…" : "Create effect…");
    nativeControls_->setVisible(!visual_.frames && (inherited_ >= 0 || visual_.nativeEffect >= 0));
    effectSize_->setValue(visual_.sizePercent);
    effectX_->setValue(visual_.offsetX);
    effectY_->setValue(visual_.offsetY);
    motionMode_->setCurrentIndex(visual_.motionTicks ? 1 : 0);
    motionControls_->setVisible(visual_.motionTicks != 0);
    motionX_->setValue(visual_.motionX);
    motionY_->setValue(visual_.motionY);
    motionStart_->setValue(visual_.motionStart);
    motionTicks_->setValue(std::max(1, visual_.motionTicks));
    motionEasing_->setCurrentIndex(visual_.motionEasing);
    legacyColour_->setVisible(visual_.hue != 0 || visual_.color >= 0);
    refreshArtwork();
    if (visual_.frames) {
        const auto &asset = *visual_.frames;
        source_->setText(QString(composed ? "Composed effect · %1 frames · %2 × %3"
                                          : "Independent imported sequence · %1 frames · %2 × %3")
                             .arg(asset.frames.size())
                             .arg(asset.size.width())
                             .arg(asset.size.height()));
        originX_->setValue(asset.anchor.x());
        originY_->setValue(asset.anchor.y());
        for (int i = 0; i < asset.frames.size(); ++i) {
            auto item = new QListWidgetItem(
                QIcon(QPixmap::fromImage(
                    effectChecker(asset.composite(i))
                        .scaled(48, 48, Qt::KeepAspectRatio, Qt::FastTransformation))),
                QString("Frame %1 · %2 ticks").arg(i + 1).arg(asset.frames[i].ticks));
            frames_->addItem(item);
        }
        frames_->setCurrentRow(std::clamp(selected, 0, int(asset.frames.size()) - 1));
    } else {
        const int id = visual_.nativeEffect < 0 ? inherited_ : visual_.nativeEffect;
        source_->setText(id < 0 ? "Body animation only · choose a ROM effect or import frames to "
                                  "add a visual effect."
                                : QString("ROM effect: %1 · ID %2%3")
                                      .arg(effectNames(project_->rom()).value(id))
                                      .arg(id)
                                      .arg(visual_.modified() ? " · independent settings" : ""));
    }
    undo_->setEnabled(historyIndex_ > 0);
    redo_->setEnabled(historyIndex_ + 1 < history_.size());
}

void AttackEffectEditor::render() {
    stage_->setAttack(attack_, classId_, visual_, sampleTargets_->currentData().toInt());
}
SpriteAsset AttackEffectEditor::renderedSequence() const {
    const auto &clip = stage_->controller()->clip();
    return effectSequence(clip.images, clip.holds, "Rendered attack effect");
}
bool AttackEffectEditor::exportRenderedSequence(const QString &path, EffectExport format) {
    if (QFileInfo(path).exists() && QFileInfo(path).canonicalFilePath() ==
                                        QFileInfo(project_->rom().sourcePath()).canonicalFilePath())
        throw Error("Cannot overwrite the source ROM");
    return exportEffectSequence(renderedSequence(), path, format, this);
}
QImage AttackEffectEditor::renderedFrame() const {
    return stage_->controller()->frame();
}
void AttackEffectEditor::exportRenderedFrame(const QString &path) const {
    const auto image = renderedFrame();
    if (image.isNull())
        throw Error("Wait for the effect preview to finish loading");
    if (QFileInfo(path).exists() && QFileInfo(path).canonicalFilePath() ==
                                        QFileInfo(project_->rom().sourcePath()).canonicalFilePath())
        throw Error("Cannot overwrite the source ROM");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || !image.save(&file, "PNG") || !file.commit())
        throw Error("Cannot export frame: " + file.errorString());
}
void AttackEffectEditor::chooseRom() {
    QDialog dialog(this);
    dialog.setWindowTitle("Choose effect from this ROM");
    dialog.resize(460, 620);
    auto layout = new QVBoxLayout(&dialog);
    auto search = new QLineEdit;
    search->setPlaceholderText("Search effects or IDs…");
    layout->addWidget(search);
    auto list = new QListWidget;
    layout->addWidget(list, 1);
    const auto names = effectNames(project_->rom());
    for (auto i = names.begin(); i != names.end(); ++i) {
        auto item = new QListWidgetItem(QString("%1 · ID %2").arg(i.value()).arg(i.key()));
        item->setData(Qt::UserRole, i.key());
        list->addItem(item);
    }
    list->setCurrentRow(visual_.nativeEffect < 0 ? std::max(0, inherited_) : visual_.nativeEffect);
    connect(search, &QLineEdit::textChanged, &dialog, [list](const QString &query) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setHidden(!list->item(i)->text().contains(query, Qt::CaseInsensitive));
    });
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(list, &QListWidget::itemDoubleClicked, &dialog, &QDialog::accept);
    if (dialog.exec() == QDialog::Accepted && list->currentItem()) {
        AttackVisual v;
        v.delay = visual_.delay;
        v.audio = visual_.audio;
        v.nativeEffect = list->currentItem()->data(Qt::UserRole).toInt();
        record(v);
    }
}
void AttackEffectEditor::chooseLibrary() {
    QDialog dialog(this);
    dialog.setWindowTitle("Choose from Art Library");
    dialog.resize(460, 560);
    auto layout = new QVBoxLayout(&dialog);
    auto list = new QListWidget;
    layout->addWidget(list, 1);
    for (const auto &asset : project_->sprites().assets()) {
        auto item = new QListWidgetItem(QString("%1 · %2 frames · %3 × %4")
                                            .arg(asset.name)
                                            .arg(asset.frames.size())
                                            .arg(asset.size.width())
                                            .arg(asset.size.height()));
        item->setData(Qt::UserRole, asset.id);
        list->addItem(item);
    }
    if (!list->count())
        note("The Art Library is empty. Add artwork there or choose From files.", layout);
    else
        list->setCurrentRow(0);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    buttons->button(QDialogButtonBox::Ok)->setEnabled(list->count() > 0);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted && list->currentItem())
        importLibrary(list->currentItem()->data(Qt::UserRole).toString());
}
} // namespace lordly
