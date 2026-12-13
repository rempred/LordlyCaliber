#include "app/event_rule_card.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace lordly {

namespace {
QLabel *pill(const QString &text, const QString &bg, const QString &fg, QWidget *parent = nullptr) {
    auto *l = new QLabel(text, parent);
    l->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    l->setStyleSheet(QString("QLabel { background:%1; color:%2; border-radius:4px; "
                             "padding:2px 6px; font-size:11px; font-weight:600; border:none; }")
                         .arg(bg, fg));
    return l;
}
} // namespace

EventRuleCard::EventRuleCard(const Info &info, QWidget *parent)
    : QFrame(parent), info_(info) {
    setObjectName("eventRuleCard");
    setFrameShape(QFrame::StyledPanel);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 7, 8, 7);
    root->setSpacing(5);

    // Header row: #order, origin pill, target pill, title, sim badge, quick buttons
    auto *hdr = new QHBoxLayout;
    hdr->setSpacing(5);
    if (info.ruleIndex >= 0) {
        hdr->addWidget(pill(QString("#%1").arg(info.ruleIndex + 1), "#e5d7b8", "#3b2816", this));
    }
    if (!info.isRetail) {
        hdr->addWidget(pill("Custom", "#7a2222", "#fffaf0", this));
    } else if (info.disabled) {
        hdr->addWidget(pill("Disabled", "#c9bfa8", "#5c5040", this));
    } else {
        hdr->addWidget(pill("Retail", "#ded0b0", "#4a3721", this));
    }
    if (!info.targetLabel.isEmpty()) {
        hdr->addWidget(pill(info.targetLabel, "#2f6b57", "#ffffff", this));
    }

    auto *titleLbl = new QLabel(info.title, this);
    titleLbl->setWordWrap(true);
    titleLbl->setTextFormat(Qt::PlainText);
    titleLbl->setStyleSheet(info.disabled
                                ? "QLabel { font-weight:600; color:#7c6d58; text-decoration:line-through; border:none; background:transparent; }"
                                : "QLabel { font-weight:700; color:#2c1d10; border:none; background:transparent; }");
    hdr->addWidget(titleLbl, 1);

    simBadge_ = new QLabel(this);
    simBadge_->hide();
    hdr->addWidget(simBadge_);

    auto mkMiniBtn = [&](const QString &txt, const QString &tip) {
        auto *b = new QPushButton(txt, this);
        b->setToolTip(tip);
        b->setStyleSheet("QPushButton { padding:2px 7px; font-size:11px; }");
        return b;
    };

    if (!info.isRetail) {
        auto *upBtn = mkMiniBtn("↑", "Move rule earlier in this trigger");
        connect(upBtn, &QPushButton::clicked, this, [this] { emit moveRequested(info_.eventIndex, -1); });
        hdr->addWidget(upBtn);

        auto *downBtn = mkMiniBtn("↓", "Move rule later in this trigger");
        connect(downBtn, &QPushButton::clicked, this, [this] { emit moveRequested(info_.eventIndex, 1); });
        hdr->addWidget(downBtn);

        auto *editBtn = mkMiniBtn("Edit", "Edit structured blocks");
        connect(editBtn, &QPushButton::clicked, this, [this] { emit editRequested(info_.eventIndex); });
        hdr->addWidget(editBtn);
    } else {
        if (info.liftable && !info.disabled) {
            auto *convBtn = mkMiniBtn("Convert", "Convert this retail rule into an editable block rule (non-destructive, undoable)");
            connect(convBtn, &QPushButton::clicked, this, [this] { emit convertRequested(info_.eventIndex); });
            hdr->addWidget(convBtn);
        }
        auto *togBtn = mkMiniBtn(info.disabled ? "Enable" : "Disable", "Enable or disable this retail rule");
        connect(togBtn, &QPushButton::clicked, this, [this] { emit toggleDisabledRequested(info_.eventIndex); });
        hdr->addWidget(togBtn);
    }

    auto *testBtn = mkMiniBtn("Test", "Simulate this rule in the Rule Tester");
    testBtn->setObjectName("eventRuleTest");
    connect(testBtn, &QPushButton::clicked, this, [this] { emit testRequested(info_.eventIndex); });
    hdr->addWidget(testBtn);
    root->addLayout(hdr);

    // WHEN -> DO readable summary
    if (!info.whenSummary.isEmpty() || !info.doSummary.isEmpty()) {
        QString summary;
        if (!info.whenSummary.isEmpty()) summary += "WHEN: " + info.whenSummary;
        if (!info.doSummary.isEmpty()) {
            if (!summary.isEmpty()) summary += "\n";
            summary += "DO: " + info.doSummary;
        }
        auto *sumLbl = new QLabel(summary, this);
        sumLbl->setWordWrap(true);
        sumLbl->setTextFormat(Qt::PlainText);
        sumLbl->setStyleSheet("QLabel { font-size:11px; color:#5a4631; border:none; background:transparent; }");
        root->addWidget(sumLbl);
    }

    if (!info.branchSummary.isEmpty() || info.details.size() > 4) {
        auto *expand = mkMiniBtn(info.branchSummary.isEmpty() ? "Inspect all steps" : "Inspect · " + info.branchSummary,
                                 "Show all nested branches and steps");
        expand->setObjectName("eventRuleBranches");
        expand->setCheckable(true);
        auto *details = new QLabel(info.details.join("\n"), this);
        details->setTextFormat(Qt::PlainText);
        details->setWordWrap(true);
        details->hide();
        connect(expand, &QPushButton::toggled, details, &QWidget::setVisible);
        root->addWidget(expand, 0, Qt::AlignLeft);
        root->addWidget(details);
    }

    // Clickable Flag & Scene chips (capped to keep cards clean without horizontal scrolling)
    if (!info.flagsRead.isEmpty() || !info.flagsWritten.isEmpty() || !info.scenes.isEmpty()) {
        auto *chips = new QHBoxLayout;
        chips->setSpacing(4);
        int shown = 0;
        const int totalChips = info.flagsRead.size() + info.flagsWritten.size() + info.scenes.size();
        for (const auto &f : info.flagsRead) {
            if (shown >= 5) break;
            ++shown;
            auto *btn = new QPushButton(QString("R: F%1").arg(f.first), this);
            btn->setToolTip("Reads " + f.second + " (click to inspect uses)");
            btn->setStyleSheet("QPushButton { background:#e3ecf7; color:#1e40af; border:1px solid #93b4d8; border-radius:3px; padding:1px 6px; font-size:10px; }");
            connect(btn, &QPushButton::clicked, this, [this, id = f.first] { emit flagClicked(id); });
            chips->addWidget(btn);
        }
        for (const auto &f : info.flagsWritten) {
            if (shown >= 5) break;
            ++shown;
            auto *btn = new QPushButton(QString("W: F%1").arg(f.first), this);
            btn->setToolTip("Writes " + f.second + " (click to inspect uses)");
            btn->setStyleSheet("QPushButton { background:#f5e1e6; color:#881337; border:1px solid #d49ba8; border-radius:3px; padding:1px 6px; font-size:10px; }");
            connect(btn, &QPushButton::clicked, this, [this, id = f.first] { emit flagClicked(id); });
            chips->addWidget(btn);
        }
        for (const auto &sc : info.scenes) {
            if (shown >= 5) break;
            ++shown;
            auto *btn = new QPushButton(QString("Scene %1").arg(sc.first), this);
            btn->setToolTip(QString("Open Cutscene %1 in Cutscene Editor").arg(sc.first));
            btn->setStyleSheet("QPushButton { background:#dff0e6; color:#166534; border:1px solid #8fc4a5; border-radius:3px; padding:1px 6px; font-size:10px; }");
            connect(btn, &QPushButton::clicked, this, [this, sel = sc.first, off = sc.second] { emit sceneClicked(sel, off); });
            chips->addWidget(btn);
        }
        if (totalChips > shown) {
            auto *more = new QLabel(QString("+%1 more").arg(totalChips - shown), this);
            more->setStyleSheet("QLabel { color:#6b553b; font-size:10px; border:none; background:transparent; }");
            chips->addWidget(more);
        }
        chips->addStretch(1);
        root->addLayout(chips);
    }

    updateStyle();
}

void EventRuleCard::setSelected(bool selected) {
    if (selected_ == selected) return;
    selected_ = selected;
    updateStyle();
}

void EventRuleCard::setSimulationState(int state, const QString &badgeText) {
    simState_ = state;
    if (state == 0) {
        simBadge_->hide();
    } else if (state == 1) {
        simBadge_->setText(badgeText.isEmpty() ? "Matched" : badgeText);
        simBadge_->setStyleSheet("QLabel { background:#15803d; color:#ffffff; border-radius:4px; padding:2px 6px; font-size:11px; font-weight:600; border:none; }");
        simBadge_->show();
    } else {
        simBadge_->setText(badgeText.isEmpty() ? "Skipped" : badgeText);
        simBadge_->setStyleSheet("QLabel { background:#d6cbb2; color:#5a4a35; border-radius:4px; padding:2px 6px; font-size:11px; border:none; }");
        simBadge_->show();
    }
    updateStyle();
}

void EventRuleCard::mousePressEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton)
        emit clicked(info_.eventIndex);
    QFrame::mousePressEvent(event);
}

void EventRuleCard::updateStyle() {
    QString border = selected_ ? "2px solid #7a2222" : "1px solid #cbb994";
    QString bg = selected_ ? "#f7e7c8" : "#fffaf0";
    if (simState_ == 1) {
        border = selected_ ? "2px solid #15803d" : "2px solid #22c55e";
        bg = "#e6f6ec";
    } else if (simState_ == 2) {
        bg = "#f2ead9";
    }
    setStyleSheet(QString("QFrame#eventRuleCard { background:%1; border:%2; border-radius:6px; }").arg(bg, border));
}

} // namespace lordly
