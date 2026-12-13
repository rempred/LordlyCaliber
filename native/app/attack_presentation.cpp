#include "app/attack_caption_codec.h"
#include "app/attack_catalog_model.h"
#include "app/attack_controls.h"
#include "app/attack_editor.h"
#include "app/attack_usage_model.h"
#include "app/effect_preview_widget.h"
#include "app/text_workspace.h"
#include "engine/combat_animation_edit.h"
#include <QFileDialog>
#include <QGroupBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStackedLayout>
#include <QVBoxLayout>
namespace lordly {
using namespace attack_controls;
void AttackEditor::buildPresentation(QSplitter *inspectorSplit) {
    auto presentationScroll = new QScrollArea;
    presentationScroll->setWidgetResizable(true);
    presentationScroll->setFrameShape(QFrame::NoFrame);
    presentationScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto presentationPane = new QWidget;
    presentationPane->setObjectName("attackPresentationPane");
    auto presLayout = new QVBoxLayout(presentationPane);

    auto bannerBox = new QGroupBox("Battle name banner (90 × 15)");
    bannerBox->setObjectName("attackBannerBox");
    auto bannerLayout = new QVBoxLayout(bannerBox);
    bannerPreview_ = new QLabel;
    bannerPreview_->setObjectName("attackInlineBanner");
    bannerPreview_->setAlignment(Qt::AlignCenter);
    bannerPreview_->setMinimumHeight(52);
    bannerPreview_->setStyleSheet(
        "background: #1b241d; border: 1px solid #8c6c3b; border-radius: 4px; padding: 6px;");
    bannerLayout->addWidget(bannerPreview_);
    bannerStatus_ = note({}, bannerLayout);
    bannerStatus_->setObjectName("attackBannerStatus");
    auto bannerBtns = new QHBoxLayout;
    auto genCaption = new QPushButton("Auto-generate");
    genCaption->setObjectName("attackGenerateCaption");
    genCaption->setToolTip("Generate 90 × 15 battle lettering from the current attack name.");
    auto importCaption = new QPushButton("Import PNG…");
    importCaption->setObjectName("attackImportCaption");
    auto captionButton = new QPushButton("Paint pixels…");
    captionButton->setObjectName("editAttackCaption");
    resetCaption_ = new QPushButton("Reset");
    resetCaption_->setObjectName("attackResetCaption");
    bannerBtns->addWidget(genCaption);
    bannerBtns->addWidget(importCaption);
    bannerBtns->addWidget(captionButton);
    bannerBtns->addWidget(resetCaption_);
    bannerLayout->addLayout(bannerBtns);
    connect(captionButton, &QPushButton::clicked, this, [this] { emit editCaption(selected()); });
    connect(genCaption, &QPushButton::clicked, this, [this] {
        if (selected() < 1)
            return;
        try {
            auto data = *project_->attacks();
            auto a = data.entry(selected());
            a.caption = data.generateCaption(a.name);
            data.set(selected(), a);
            publish(data, "Generate attack caption");
        } catch (const std::exception &e) {
            notice_->setText(e.what());
        }
    });
    connect(importCaption, &QPushButton::clicked, this, [this] {
        if (selected() < 1)
            return;
        const auto path =
            QFileDialog::getOpenFileName(this, "Import 90 × 15 caption", {}, "PNG (*.png)");
        if (path.isEmpty())
            return;
        try {
            auto data = *project_->attacks();
            AttackCaptionCodec::importImage(data, selected(), QImage(path));
            publish(data, "Import attack caption");
        } catch (const std::exception &e) {
            notice_->setText(e.what());
        }
    });
    connect(resetCaption_, &QPushButton::clicked, this, [this] {
        if (selected() < 1)
            return;
        try {
            auto data = *project_->attacks();
            data.restoreCaption(selected());
            publish(data, "Restore attack caption");
        } catch (const std::exception &e) {
            notice_->setText(e.what());
        }
    });
    presLayout->addWidget(bannerBox);

    auto descBox = new QGroupBox("In-game help description");
    descBox->setObjectName("attackDescriptionBox");
    auto descLayout = new QVBoxLayout(descBox);
    descriptionPanel_ = new DescriptionPanel(project_, undo_, [this] {
        if (changed_)
            changed_();
    });
    descriptionPanel_->setObjectName("attackDescriptionPanel");
    descLayout->addWidget(descriptionPanel_);
    presLayout->addWidget(descBox);

    auto visualBox = new QGroupBox("Visual effect && sound");
    visualBox->setObjectName("attackVisualBox");
    auto visualLayout = new QVBoxLayout(visualBox);
    effectSummary_ = note({}, visualLayout);
    effectSummary_->setObjectName("attackEffectSummary");

    stage_ = new EffectPreviewWidget(project_, EffectPreviewWidget::Inline);
    visualLayout->addWidget(stage_, 1);
    editEffectButton_ = new QPushButton("Open Attack Presentation");
    editEffectButton_->setObjectName("attackEditEffect");
    visualLayout->addWidget(editEffectButton_);
    auto effectSecondaryBtns = new QHBoxLayout;
    composeEffect_ = new QPushButton("Compose multi-part effect…");
    composeEffect_->setObjectName("attackComposeEffect");
    resetEffect_ = new QPushButton("Reset to original");
    resetEffect_->setObjectName("attackResetEffect");
    effectSecondaryBtns->addWidget(composeEffect_);
    effectSecondaryBtns->addWidget(resetEffect_);
    visualLayout->addLayout(effectSecondaryBtns);
    connect(editEffectButton_, &QPushButton::clicked, this, [this] { openPresentation(false); });
    connect(composeEffect_, &QPushButton::clicked, this, [this] { openPresentation(true); });
    connect(resetEffect_, &QPushButton::clicked, this,
            [this] { edit("Restore original attack effect", [](Attack &a) { a.visual = {}; }); });
    presLayout->addWidget(visualBox, 1);

    auto animation = new QGroupBox("Class motion");
    animation->setObjectName("attackMotionBox");
    auto animationLayout = new QVBoxLayout(animation);
    auto classRow = new QHBoxLayout;
    classRow->addWidget(new QLabel("Assigned / caster class"));
    previewClass_ = new QComboBox;
    previewClass_->setObjectName("attackPreviewClass");
    previewClass_->setMinimumContentsLength(14);
    previewClass_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    classRow->addWidget(previewClass_, 1);
    animationLayout->addLayout(classRow);
    motionSummary_ = note({}, animationLayout);
    motionSummary_->setObjectName("attackMotionSummary");
    auto animationRow = new QHBoxLayout;
    auto previewButton = new QPushButton("Pop-out motion preview…"),
         animationButton = new QPushButton("Edit in Combat Animations…");
    previewButton->setObjectName("attackPreview");
    animationButton->setObjectName("attackEditAnimation");
    animationRow->addWidget(previewButton);
    animationRow->addWidget(animationButton);
    animationLayout->addLayout(animationRow);
    presLayout->addWidget(animation);

    presentationScroll->setWidget(presentationPane);
    inspectorSplit->addWidget(presentationScroll);
    inspectorSplit->setStretchFactor(0, 5);
    inspectorSplit->setStretchFactor(1, 4);
    inspectorSplit->setSizes({520, 480});
    connect(previewClass_, &QComboBox::currentIndexChanged, this, [this] {
        if (!refreshing_) {
            updateMotionSummary();
            updateEffectStage();
        }
    });
    connect(previewButton, &QPushButton::clicked, this, &AttackEditor::preview);
    connect(animationButton, &QPushButton::clicked, this,
            [this] { emit editAnimation(previewClass_->currentData().toInt(), selected()); });
}
void AttackEditor::showPresentation(int id) {
    const auto &attacks = *project_->attacks();
    const auto &a = attacks.entry(id);
    const bool templ =
        !AttackCatalogModel(*project_).accepts(id, AttackCatalogModel::EditableCaptions);
    for (auto name : {"editAttackCaption", "attackGenerateCaption", "attackImportCaption"})
        findChild<QPushButton *>(name)->setEnabled(!templ);
    if (descriptionPanel_)
        descriptionPanel_->selectDescription("actions", id);
    if (bannerPreview_) {
        const auto pixels = attacks.captionPixels(id);
        bannerPreview_->setPixmap(
            QPixmap::fromImage(AttackCaptionCodec::render(pixels))
                .scaled(270, 45, Qt::KeepAspectRatio, Qt::FastTransformation));
        bannerStatus_->setText(templ ? "Spell arrays show the resolved spell's banner in battle."
                                     : (a.caption.isEmpty() ? "Original ROM banner · 4 shades"
                                                            : "Custom project banner · 4 shades"));
        if (resetCaption_)
            resetCaption_->setEnabled(!templ && !a.caption.isEmpty());
    }
    if (effectSummary_) {
        const int retailEff = u8(a.data, 0) < 2 ? -1 : EffectPlayer::retailEffect(a.animation);
        const auto effNames = effectNames(project_->rom());
        QStringList summaryParts;
        if (templ) {
            summaryParts << "Uses the resolved spell's visual effect and sound cues.";
        } else {
            if (a.visual.frames) {
                summaryParts
                    << QString("<b>Custom frame sequence:</b> %1 frames · start delay %2 ticks")
                           .arg(a.visual.frames->frames.size())
                           .arg(a.visual.delay);
            } else if (a.visual.nativeEffect >= 0) {
                const auto label = effNames.value(a.visual.nativeEffect);
                summaryParts << QString("<b>ROM effect #%1</b>%2 (override)")
                                    .arg(a.visual.nativeEffect)
                                    .arg(label.isEmpty() ? QString()
                                                         : " · " + label.toHtmlEscaped());
            } else if (retailEff >= 0) {
                const auto label = effNames.value(retailEff);
                summaryParts << QString("<b>Original ROM effect #%1</b>%2")
                                    .arg(retailEff)
                                    .arg(label.isEmpty() ? QString()
                                                         : " · " + label.toHtmlEscaped());
            } else {
                summaryParts << "<b>Physical strike</b> (no separate visual overlay assigned)";
            }
            if (a.visual.nativeEdited())
                summaryParts << "Tint / size / offset customized";
            if (a.visual.audio.enabled)
                summaryParts << QString("Custom sound cues (%1)").arg(a.visual.audio.sounds.size());
        }
        effectSummary_->setText(summaryParts.join("<br>"));
        const bool hasCustomVisual = a.visual.modified();
        if (editEffectButton_)
            editEffectButton_->setEnabled(!templ);
        if (resetEffect_)
            resetEffect_->setEnabled(!templ && hasCustomVisual);
        if (composeEffect_)
            composeEffect_->setEnabled(!templ);
    }
    updateMotionSummary();
    updateEffectStage();
}
void AttackEditor::updateMotionSummary() {
    if (!motionSummary_ || selected() < 1)
        return;
    const int id = selected();
    const auto &a = project_->attacks()->entry(id);
    if (AttackData::isTemplate(a.behavior)) {
        motionSummary_->setText("Spell arrays use the resolved spell's character motion. Select a "
                                "linked spell above to inspect or edit it.");
        return;
    }
    const int cls = previewClass_->currentIndex() >= 0 ? previewClass_->currentData().toInt() : 1;
    const QString clsText = previewClass_->currentText();

    const int row = usage_->rowFor(cls);
    const bool assigned = row >= 0, indirect = usage_->indirect(row);
    QString poseText;
    try {
        const int pose = combatAnimationPose(*project_, {cls, 0, id, false});
        poseText = QString(" · Pose state %1").arg(pose);
    } catch (...) {
    }
    const QString assignment =
        assigned ? (indirect ? QString("Assigned to <b>%1</b> (via spell array)")
                             : QString("Assigned to <b>%1</b>"))
                       .arg(clsText.toHtmlEscaped())
                 : QString("Previewing caster <b>%1</b> (not assigned to this attack)")
                       .arg(clsText.toHtmlEscaped());
    motionSummary_->setText(assignment + poseText +
                            ". Character movement frames are edited in Combat Animations.");
}

void AttackEditor::updateEffectStage() {
    if (!isVisible() || selected() < 1 || pages_->currentIndex() != 0)
        return;
    const int cls = previewClass_->currentIndex() >= 0 ? previewClass_->currentData().toInt() : 1;
    stage_->setAttack(selected(), cls, project_->attacks()->entry(selected()).visual);
}
} // namespace lordly
