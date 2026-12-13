#include "app/event_trigger_board.h"
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {

namespace {
struct LaneMeta {
    int group;
    const char *title;
    const char *accent;
};

const QVector<LaneMeta> &laneCatalog() {
    static const QVector<LaneMeta> lanes{
        {0, "0. Scenario Entry & Setup", "#2563eb"}, {1, "1. Town Liberation", "#059669"},
        {2, "2. Town Visits & Shops", "#0d9488"},    {3, "3. Unit Encounters", "#b45309"},
        {4, "4. Unit Defeats", "#b91c1c"},           {5, "5. Scenario Victory", "#7c3aed"},
        {-1, "Shared / System Handlers", "#6b5a45"},
    };
    return lanes;
}
} // namespace

EventTriggerBoard::EventTriggerBoard(QWidget *parent) : QWidget(parent) {
    setObjectName("eventTriggerBoard");
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(6);

    auto *bar = new QHBoxLayout;
    bar->setSpacing(6);
    originFilter_ = new QComboBox(this);
    originFilter_->setObjectName("triggerBoardOriginFilter");
    originFilter_->addItem("All rules", "all");
    originFilter_->addItem("Custom & modified", "custom");
    originFilter_->addItem("Retail only", "retail");
    bar->addWidget(originFilter_);

    searchEdit_ = new QLineEdit(this);
    searchEdit_->setObjectName("triggerBoardSearch");
    searchEdit_->setPlaceholderText("Filter rules by title, target, flag, or action...");
    searchEdit_->setClearButtonEnabled(true);
    bar->addWidget(searchEdit_, 1);
    root->addLayout(bar);

    scroll_ = new QScrollArea(this);
    scroll_->setWidgetResizable(true);
    scroll_->setFrameShape(QFrame::NoFrame);
    container_ = new QWidget(scroll_);
    container_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    lanesLayout_ = new QVBoxLayout(container_);
    lanesLayout_->setSizeConstraint(QLayout::SetMinAndMaxSize);
    lanesLayout_->setContentsMargins(2, 2, 4, 8);
    lanesLayout_->setSpacing(8);
    scroll_->setWidget(container_);
    root->addWidget(scroll_, 1);

    connect(originFilter_, &QComboBox::currentIndexChanged, this, [this] { rebuild(); });
    connect(searchEdit_, &QLineEdit::textChanged, this, [this] { rebuild(); });
}

void EventTriggerBoard::setRules(int row, bool authoringSupported, bool singleGroup,
                                 const QVector<EventRuleCard::Info> &cards) {
    if (row_ != row) badges_.clear();
    row_ = row;
    authoringSupported_ = authoringSupported;
    singleGroup_ = singleGroup;
    cards_ = cards;
    rebuild();
}

void EventTriggerBoard::setTriggerFilter(QString trigger) {
    if (triggerFilter_ == trigger) return;
    triggerFilter_ = std::move(trigger);
    rebuild();
}

void EventTriggerBoard::selectEventIndex(int eventIndex) {
    selectedIndex_ = eventIndex;
    if (eventIndex >= 0 && std::none_of(cardWidgets_.cbegin(), cardWidgets_.cend(), [eventIndex](auto *card) {
            return card->eventIndex() == eventIndex;
        })) {
        const QSignalBlocker origin(originFilter_), search(searchEdit_);
        originFilter_->setCurrentIndex(0);
        searchEdit_->clear();
        for (const auto &card : cards_)
            if (card.eventIndex == eventIndex) collapsedGroups_.remove(card.group);
        rebuild();
    }
    for (auto *w : cardWidgets_) {
        w->setSelected(w->eventIndex() == selectedIndex_);
        if (w->isSelected())
            QTimer::singleShot(0, w, [this, w] {
                if (w->isSelected() && w->isVisible()) scroll_->ensureWidgetVisible(w, 8, 8);
            });
    }
}

void EventTriggerBoard::applySimulation(const EventSimulationResult &result) {
    QMap<int, const SimulatedHandler *> byEntry;
    if (result.row == row_)
        for (const auto &h : result.handlers)
            byEntry.insert(h.entry, &h);
    badges_.clear();
    for (const auto &card : cards_) {
        if (result.row != row_ || card.group != result.group) continue;
        const auto *h = byEntry.value(card.entry, nullptr);
        if (h && h->authoredId == card.authoredId) {
            const bool hit = h->matched && !h->unsupported;
            badges_[card.eventIndex] = {hit ? 1 : 2, hit ? QString("Matched (%1 steps)").arg(h->stepsExecuted)
                                                         : h->outcome()};
        } else if (result.notReached.contains(card.entry))
            badges_[card.eventIndex] = {2, "Not reached"};
    }
    for (auto card : cardWidgets_) {
        const auto badge = badges_.value(card->eventIndex());
        card->setSimulationState(badge.first, badge.second);
    }
}

void EventTriggerBoard::clearSimulation() {
    badges_.clear();
    for (auto *w : cardWidgets_)
        w->setSimulationState(0);
}

void EventTriggerBoard::rebuild() {
    cardWidgets_.clear();
    while (auto *item = lanesLayout_->takeAt(0)) {
        if (auto *w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete item;
    }

    const QString origin = originFilter_->currentData().toString();
    const QString q = searchEdit_->text().trimmed();

    QMap<int, QVector<EventRuleCard::Info>> byGroup;
    for (const auto &c : cards_) {
        if (!triggerFilter_.isEmpty() && c.trigger != triggerFilter_) continue;
        if (origin == "custom" && c.isRetail && !c.disabled) continue;
        if (origin == "retail" && !c.isRetail) continue;
        if (!q.isEmpty()) {
            const QString hay = c.title + " " + c.targetLabel + " " + c.whenSummary + " " + c.doSummary +
                                " " + c.details.join(" ");
            if (!hay.contains(q, Qt::CaseInsensitive)) continue;
        }
        const int g = (c.group >= 0 && c.group <= 5) ? c.group : -1;
        byGroup[g] << c;
    }

    for (const auto &lane : laneCatalog()) {
        if (singleGroup_ && lane.group > 0) continue;
        if (!triggerFilter_.isEmpty() && byGroup[lane.group].isEmpty()) continue;
        if (lane.group == -1 && byGroup[-1].isEmpty()) continue;

        const auto &laneCards = byGroup[lane.group];
        int customCount = 0, retailCount = 0;
        for (const auto &c : laneCards) {
            if (c.isRetail)
                ++retailCount;
            else
                ++customCount;
        }

        auto *section = new QFrame(container_);
        section->setObjectName("triggerSwimlane");
        section->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        section->setStyleSheet(
            QString("QFrame#triggerSwimlane { background:#efe4cc; border:1px solid #c9b58c; "
                    "border-left:4px solid %1; border-radius:6px; }")
                .arg(lane.accent));
        auto *secLayout = new QVBoxLayout(section);
        secLayout->setContentsMargins(8, 6, 8, 8);
        secLayout->setSpacing(6);

        auto *hdr = new QHBoxLayout;
        const bool collapsed = collapsedGroups_.contains(lane.group);
        auto *toggle = new QPushButton(collapsed ? "▸" : "▾", section);
        toggle->setFixedSize(22, 22);
        toggle->setFlat(true);
        connect(toggle, &QPushButton::clicked, this, [this, g = lane.group] {
            if (collapsedGroups_.contains(g))
                collapsedGroups_.remove(g);
            else
                collapsedGroups_.insert(g);
            rebuild();
        });
        hdr->addWidget(toggle);

        QString laneTitle = lane.title;
        if (row_ == 1 && lane.group == 0)
            laneTitle = "0. New Game Opening & Setup";
        else if (row_ == 62 && lane.group == 0)
            laneTitle = "0. Endings, Remobilization & Epilogues";
        else if (row_ >= 110 && row_ <= 114 && lane.group == 0)
            laneTitle = "0. Chapter Introduction";

        auto *titleLbl = new QLabel(laneTitle, section);
        titleLbl->setStyleSheet("QLabel { font-weight:700; font-size:12px; color:#2c1d10; border:none; "
                                "background:transparent; }");
        hdr->addWidget(titleLbl);

        auto *countLbl =
            new QLabel(QString("%1 retail, %2 custom").arg(retailCount).arg(customCount), section);
        countLbl->setStyleSheet(
            "QLabel { color:#6b553b; font-size:11px; border:none; background:transparent; }");
        hdr->addWidget(countLbl);
        hdr->addStretch(1);

        if (authoringSupported_ && lane.group >= 0) {
            auto *addBtn = new QPushButton("+ Add Rule", section);
            addBtn->setStyleSheet("QPushButton { padding:2px 8px; font-size:11px; }");
            connect(addBtn, &QPushButton::clicked, this,
                    [this, g = lane.group] { emit addRuleRequested(g); });
            hdr->addWidget(addBtn);
        }
        secLayout->addLayout(hdr);

        if (!collapsed) {
            if (laneCards.isEmpty()) {
                auto *empty = new QLabel("No rules in this trigger.", section);
                empty->setStyleSheet("QLabel { color:#7a6750; font-style:italic; font-size:11px; "
                                     "border:none; background:transparent; padding:2px 6px; }");
                secLayout->addWidget(empty);
            } else {
                for (const auto &info : laneCards) {
                    auto *card = new EventRuleCard(info, section);
                    card->setSelected(info.eventIndex == selectedIndex_);
                    const auto badge = badges_.value(info.eventIndex);
                    if (badge.first) card->setSimulationState(badge.first, badge.second);
                    connect(card, &EventRuleCard::clicked, this, &EventTriggerBoard::ruleSelected);
                    connect(card, &EventRuleCard::editRequested, this, &EventTriggerBoard::editRuleRequested);
                    connect(card, &EventRuleCard::convertRequested, this,
                            &EventTriggerBoard::convertRuleRequested);
                    connect(card, &EventRuleCard::toggleDisabledRequested, this,
                            &EventTriggerBoard::toggleDisabledRequested);
                    connect(card, &EventRuleCard::moveRequested, this, &EventTriggerBoard::moveRuleRequested);
                    connect(card, &EventRuleCard::testRequested, this, &EventTriggerBoard::testRuleRequested);
                    connect(card, &EventRuleCard::flagClicked, this, &EventTriggerBoard::flagClicked);
                    connect(card, &EventRuleCard::sceneClicked, this, &EventTriggerBoard::sceneClicked);
                    cardWidgets_ << card;
                    secLayout->addWidget(card);
                }
            }
        }
        lanesLayout_->addWidget(section);
    }

    lanesLayout_->addStretch(1);
}

} // namespace lordly
