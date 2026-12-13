#include "app/effect_preview_widget.h"
#include "app/attack_targeting_presenter.h"
#include "engine/project.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
namespace lordly {
EffectPreviewWidget::EffectPreviewWidget(Project *project, Mode mode)
    : project_(project), mode_(mode), controller_(new EffectPlaybackController(this)) {
    const bool compact = mode == Inline, library = mode == Library;
    auto root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    formation_ = new QLabel;
    formation_->setObjectName("effectSampleFormation");
    formation_->setWordWrap(true);
    root->addWidget(formation_);
    image_ = new QLabel;
    image_->setObjectName(library   ? "effectLibraryPreview"
                          : compact ? "attackInlineEffectPreview"
                                    : "attackEffectPreview");
    image_->setAlignment(Qt::AlignCenter);
    image_->setWordWrap(true);
    image_->setMinimumSize(280, compact ? 220 : 180);
    image_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    image_->setStyleSheet(
        "background:#242932;color:#f5e8cc;border:1px solid #8c6c3b;border-radius:4px;");
    root->addWidget(image_, 1);
    auto bar = new QHBoxLayout;
    root->addLayout(bar);
    play_ = new QPushButton("Play");
    play_->setObjectName(library   ? "effectLibraryPlay"
                         : compact ? "attackEffectPlay"
                                   : "effectPlay");
    step_ = new QPushButton(compact ? "Step" : "Step frame");
    step_->setObjectName(compact   ? "attackEffectStep"
                         : library ? "effectLibraryStep"
                                   : "effectStep");
    step_->setToolTip("Pause and advance one game tick (1/30 second).");
    auto loop = new QCheckBox("Loop");
    loop->setObjectName(library   ? "effectLibraryLoop"
                        : compact ? "attackEffectLoop"
                                  : "effectLoop");
    auto sound = new QCheckBox("Sound");
    sound->setObjectName(compact   ? "attackEffectSound"
                         : library ? "effectLibrarySound"
                                   : "effectSoundEnabled");
    sound->setChecked(!library);
    controller_->setSound(!library);
    bar->addWidget(play_);
    bar->addWidget(step_);
    bar->addWidget(loop);
    bar->addWidget(sound);
    connect(loop, &QCheckBox::toggled, this, [this](bool value) { controller_->loop = value; });
    connect(sound, &QCheckBox::toggled, controller_, &EffectPlaybackController::setSound);
    connect(play_, &QPushButton::clicked, this, [this] {
        if (controller_->playing() || controller_->loading())
            controller_->pause();
        else
            controller_->start();
    });
    connect(step_, &QPushButton::clicked, controller_, &EffectPlaybackController::step);
    auto view = new QHBoxLayout;
    root->addLayout(view);
    position_ = new QLabel;
    position_->setWordWrap(true);
    position_->setObjectName(compact   ? "attackEffectFramePos"
                             : library ? "effectLibraryPosition"
                                       : "effectFramePosition");
    view->addWidget(position_, 1);
    if (!library) {
        auto sides = new QButtonGroup(this);
        for (int side = 0; side < 2; ++side) {
            auto button = new QPushButton(side ? "Enemy" : "Player");
            button->setObjectName(compact
                                      ? (side ? "attackEffectViewEnemy" : "attackEffectViewPlayer")
                                      : (side ? "effectPreviewEnemy" : "effectPreviewPlayer"));
            button->setCheckable(true);
            button->setChecked(!side);
            sides->addButton(button, side);
            view->addWidget(button);
        }
        connect(sides, &QButtonGroup::idClicked, this, [this](int side) {
            enemy_ = bool(side);
            if (key_.id > 0)
                setAttack(key_.id, key_.caster, key_.visual, key_.cell);
        });
    }
    auto status = new QLabel;
    status->setObjectName("effectSoundStatus");
    status->setWordWrap(true);
    status->hide();
    root->addWidget(status);
    connect(controller_, &EffectPlaybackController::soundStatus, status,
            [status](const QString &message) {
                status->setText(message);
                status->setVisible(!message.isEmpty());
            });
    connect(controller_, &EffectPlaybackController::changed, this, &EffectPreviewWidget::showFrame);
    connect(controller_, &EffectPlaybackController::clipReady, this, [this] {
        if (!controller_->clip().error.isEmpty()) {
            image_->setText(controller_->clip().error);
            key_.id = -1;
        } else if (mode_ == Inline)
            controller_->selectPoster();
        else if (mode_ == Library && isVisible())
            controller_->start();
    });
    showFrame();
}
void EffectPreviewWidget::setAttack(int id, int caster, const AttackVisual &visual, int cell) {
    const auto &a = project_->attacks()->entry(id);
    EffectStageKey next{id,
                        caster,
                        a.animation,
                        a.targetPattern,
                        a.targetSide,
                        a.targetMask,
                        a.strikeCount,
                        cell,
                        a.data,
                        enemy_,
                        AttackData::isTemplate(a.behavior),
                        visual};
    if (next == key_)
        return;
    key_ = next;
    const int inherited = u8(a.data, 0) < 2 ? -1 : EffectPlayer::retailEffect(a.animation);
    const auto sample = AttackTargetingPresenter::sample(project_->rom(), a, caster, cell);
    formation_->setText(next.array ? QString() : sample.description());
    if (next.array || (inherited < 0 && visual.nativeEffect < 0 && !visual.frames)) {
        controller_->clear();
        image_->setText(next.array
                            ? "Spell array. Select a linked spell to preview its visual effect."
                            : "Physical strike. This attack uses its class motion. Choose Replace "
                              "effect to add a visual effect.");
        emit stageChanged();
        return;
    }
    load(visual, qMax(0, inherited), sample.scene(a, enemy_));
}
void EffectPreviewWidget::setSource(const AttackVisual &visual, int inherited) {
    key_ = {};
    formation_->clear();
    EffectPlayer::Scene scene;
    scene.enemyCaster = false;
    scene.allies = (inherited >= 32 && inherited <= 35) || inherited == 103;
    load(visual, inherited, scene);
}
void EffectPreviewWidget::load(const AttackVisual &visual, int inherited,
                               const EffectPlayer::Scene &scene) {
    auto input = scene;
    input.bodyAnimations = project_->bodyAnimationData();
    controller_->render(project_->rom(), visual, inherited, input);
    image_->setText("Preparing effect preview…");
    emit stageChanged();
}
void EffectPreviewWidget::showFrame() {
    const auto &clip = controller_->clip();
    play_->setText(controller_->loading()   ? "Cancel loading"
                   : controller_->playing() ? "Pause"
                                            : "Play");
    play_->setEnabled(clip.ticks > 0);
    step_->setEnabled(clip.ticks > 0);
    if (!clip.ticks) {
        position_->clear();
        return;
    }
    auto text =
        QString("Frame %1 / %2 · 30 fps").arg(controller_->currentTick() + 1).arg(clip.ticks);
    if (mode_ == Inline)
        text += clip.audio.isEmpty() ? QString(" · no sound cues")
                                     : QString(" · %1 sound %2")
                                           .arg(clip.audio.size())
                                           .arg(clip.audio.size() == 1 ? "cue" : "cues");
    position_->setText(text);
    image_->setPixmap(
        QPixmap::fromImage(effectChecker(controller_->frame()))
            .scaled(image_->contentsRect().size(), Qt::KeepAspectRatio, Qt::FastTransformation));
}
void EffectPreviewWidget::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    showFrame();
}
void EffectPreviewWidget::hideEvent(QHideEvent *event) {
    controller_->pause();
    QWidget::hideEvent(event);
}
} // namespace lordly
