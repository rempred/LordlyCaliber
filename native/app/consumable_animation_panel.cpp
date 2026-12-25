#include "app/consumable_animation_panel.h"
#include "app/consumable_edit_session.h"
#include "app/consumable_assignment.h"
#include "app/consumable_visual_dialog.h"
#include "engine/consumable_tree.h"
#include "engine/consumable_visual.h"
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace lordly {
ConsumableAnimationPanel::ConsumableAnimationPanel(ConsumableEditSession &session, QLabel *notice)
    : session_(session), notice_(notice) {
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto quickActions = new QHBoxLayout;
    assignUse_ = new QPushButton("Quick preset && animation…");
    assignUse_->setObjectName("assignConsumableUse");
    assignUse_->setToolTip("Replace with a single common effect preset or choose a use animation.");
    editVisual_ = new QPushButton("Edit use animation…");
    editVisual_->setObjectName("editConsumableVisual");
    restoreVisual_ = new QPushButton("Reset animation");
    restoreVisual_->setObjectName("restoreConsumableVisual");
    quickActions->addWidget(assignUse_);
    quickActions->addWidget(editVisual_);
    quickActions->addWidget(restoreVisual_);
    quickActions->addStretch();
    layout->addLayout(quickActions);
    visualName_ = new QLabel;
    visualName_->setWordWrap(true);
    layout->addWidget(visualName_);

    connect(assignUse_, &QPushButton::clicked, this, [this] {
        try {
            auto next = session_.project();
            if (!assignConsumableUse(this, next, selected_))
                return;
            session_.commit(std::move(next));
            select(selected_);
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(editVisual_, &QPushButton::clicked, this, [this] {
        try {
            auto effects = *session_.project().consumableEffects();
            const auto key = QString::number(selected_);
            const auto before =
                effects.visuals().contains(key)
                    ? effects.visuals()[key].toObject()
                    : ConsumableVisual::retail(session_.project().runtimeRom(), selected_).json();
            if (const auto visual = editConsumableVisual(this, session_.project(), selected_);
                visual && *visual != before) {
                effects.setVisual(selected_, *visual);
                auto next = session_.project();
                next.setConsumableEffects(effects.json());
                session_.commit(std::move(next));
                select(selected_);
            }
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
    connect(restoreVisual_, &QPushButton::clicked, this, [this] {
        try {
            auto effects = *session_.project().consumableEffects();
            const auto key = QString::number(selected_);
            const auto loaded = ConsumableEffects::load(session_.project().rom());
            if (loaded.visuals().contains(key))
                effects.setVisual(selected_, loaded.visuals()[key].toObject());
            else
                effects.restoreVisual(selected_);
            auto next = session_.project();
            next.setConsumableEffects(effects.json());
            session_.commit(std::move(next));
            select(selected_);
        } catch (const std::exception &e) {
            notice_->setText(QString::fromUtf8(e.what()));
        }
    });
}

void ConsumableAnimationPanel::select(int item) {
    selected_ = item;
    const bool visualSupported = ConsumableTree::supported(item) || selected_ == 20;
    assignUse_->setVisible(visualSupported);
    assignUse_->setText(selected_ == 20 ? "Assign use animation…" : "Quick preset && animation…");
    editVisual_->setVisible(visualSupported);
    restoreVisual_->setVisible(visualSupported);
    const auto visuals = session_.project().consumableEffects()->visuals();
    restoreVisual_->setEnabled(visuals.contains(QString::number(selected_)));
    visualName_->setText(
        visualSupported
            ? "Use animation: " +
                  (visuals.contains(QString::number(selected_))
                       ? visuals[QString::number(selected_)].toObject()["name"].toString()
                       : (selected_ == 6 || selected_ == 7 ? "Pink sparkle" : "Gold sparkle"))
            : (selected_ >= 39 && selected_ <= 44) ? "Combat visuals use the assigned Pedra attack effect."
                                                   : QString());
    visualName_->setVisible(!visualName_->text().isEmpty());
}
} // namespace lordly
