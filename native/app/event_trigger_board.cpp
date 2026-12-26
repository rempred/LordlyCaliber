#include "app/event_trigger_board.h"
#include "app/bugfix_note.h"
#include "app/scenario_flowchart_model.h"
#include "engine/event_authoring.h"
#include "engine/project.h"
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <functional>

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
        {-1, "Internal Retail Helper Subroutines (read-only)", "#6b5a45"},
    };
    return lanes;
}

class AccordionHeader final : public QFrame {
  public:
    explicit AccordionHeader(std::function<void()> onToggle, QWidget *parent = nullptr)
        : QFrame(parent), onToggle_(std::move(onToggle)) {
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

  protected:
    void mousePressEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && onToggle_) {
            onToggle_();
            event->accept();
            return;
        }
        QFrame::mousePressEvent(event);
    }

  private:
    std::function<void()> onToggle_;
};

QLabel *badgePill(const QString &text, const QString &bg, const QString &fg, QWidget *parent) {
    auto *l = new QLabel(text, parent);
    l->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    l->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    l->setStyleSheet(QString("QLabel { background:%1; color:%2; border-radius:4px; "
                             "padding:2px 6px; font-size:10px; font-weight:700; border:none; }")
                         .arg(bg, fg));
    return l;
}

QWidget *buildSharedDefeatBanner(QWidget *parent, std::function<void()> onOpen) {
    auto *card = new QFrame(parent);
    card->setObjectName("triggerBoardRow65Card");
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    card->setStyleSheet(
        "QFrame#triggerBoardRow65Card { background:#f8efe0; border:1px dashed #b98a60; "
        "border-radius:5px; }");
    auto *lay = new QHBoxLayout(card);
    lay->setContentsMargins(8, 6, 8, 6);
    lay->setSpacing(6);
    lay->addWidget(badgePill("Phase 0", "#7c2d12", "#fffaf0", card));
    auto *text = new QLabel(
        "<b>Shared Defeat Pre-Rule (Row 65 · Magnus & Deneb)</b>: runs automatically before this "
        "scenario's Unit Defeat rules whenever Magnus or Deneb falls.",
        card);
    text->setWordWrap(true);
    text->setStyleSheet("QLabel { font-size:11px; color:#3b2816; border:none; background:transparent; }");
    lay->addWidget(text, 1);
    auto *btn = new QPushButton("Edit Row 65", card);
    btn->setObjectName("triggerBoardOpenRow65");
    btn->setStyleSheet("QPushButton { padding:2px 8px; font-size:11px; }");
    QObject::connect(btn, &QPushButton::clicked, card, std::move(onOpen));
    lay->addWidget(btn);
    return card;
}

QWidget *buildEngineTeardownCard(Project *project, bool &expandedState, QWidget *parent) {
    auto *card = new QFrame(parent);
    card->setObjectName("triggerBoardTeardownCard");
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    card->setStyleSheet(
        "QFrame#triggerBoardTeardownCard { background:#f6eddc; border:1px solid #bba37a; "
        "border-left:3px solid #7c3aed; border-radius:5px; }");
    auto *root = new QVBoxLayout(card);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    int zombieChance = 30;
    int angelDivisor = 400;
    bool barrierFix = false;
    bool rewardsFix = false;
    if (project && project->tools()) {
        zombieChance = project->tools()->gameRules().value("zombieChance");
        angelDivisor = project->tools()->gameRules().value("angelKnightDivisor");
        barrierFix = project->tools()->bugfixes().isEnabled("mastabas_barrier_bitmask_shift");
        rewardsFix = project->tools()->bugfixes().isEnabled("victory_rewards_and_heal_preview");
    }

    auto *body = new QWidget(card);
    body->setObjectName("triggerBoardTeardownBody");
    body->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *chevron = new QLabel(expandedState ? "▾" : "▸", card);
    chevron->setObjectName("triggerBoardTeardownChevron");
    chevron->setFixedWidth(16);
    chevron->setAlignment(Qt::AlignCenter);
    chevron->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    chevron->setStyleSheet(
        "QLabel { font-size:14px; font-weight:700; color:#4c1d95; border:none; background:transparent; padding:0; }");

    auto *hdr = new AccordionHeader(
        [&expandedState, body, chevron] {
            expandedState = !expandedState;
            chevron->setText(expandedState ? "▾" : "▸");
            body->setVisible(expandedState);
        },
        card);
    hdr->setObjectName("triggerBoardTeardownHeader");
    hdr->setStyleSheet(
        "QFrame#triggerBoardTeardownHeader { background:transparent; border:none; border-radius:4px; }"
        "QFrame#triggerBoardTeardownHeader:hover { background:rgba(124, 58, 237, 0.08); }");
    auto *hdrLay = new QHBoxLayout(hdr);
    hdrLay->setContentsMargins(8, 6, 8, 6);
    hdrLay->setSpacing(6);
    hdrLay->addWidget(chevron);
    hdrLay->addWidget(badgePill("Engine", "#5b21b6", "#fffaf0", hdr));

    const QString akSummary = angelDivisor == 0
        ? QString("Angel Knight off")
        : QString("Angel Knight (Luck / %1)").arg(angelDivisor);
    const QString zSummary = zombieChance == 0
        ? QString("Zombie off")
        : QString("Zombie (%1%)").arg(zombieChance);
    auto *title = new QLabel(
        QString("<b>Built-In Engine Teardown</b> (runs before Victory rules): "
                "Rewards -> Undead HP Recovery -> %1 & %2")
            .arg(akSummary, zSummary),
        hdr);
    title->setWordWrap(true);
    title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    title->setStyleSheet("QLabel { font-size:11px; color:#2c1d10; border:none; background:transparent; }");
    hdrLay->addWidget(title, 1);
    root->addWidget(hdr);

    auto *bodyLay = new QVBoxLayout(body);
    bodyLay->setContentsMargins(10, 4, 10, 8);
    bodyLay->setSpacing(5);

    if (project) {
        const auto flow = missionEndFlow(*project);
        if (flow.sections.isEmpty()) {
            for (const auto &s : flow.steps) {
                auto *l = new QLabel("• " + s.title, body);
                l->setWordWrap(true);
                l->setStyleSheet("QLabel { font-size:11px; color:#4a3721; border:none; background:transparent; }");
                bodyLay->addWidget(l);
            }
        } else {
            for (int part = 0; part < flow.sections.size(); ++part) {
                const int start = flow.sections[part].second;
                const int end = (part + 1 < flow.sections.size()) ? flow.sections[part + 1].second
                                                                   : flow.steps.size();
                auto *secHdr = new QLabel(QString("<b>%1. %2</b>").arg(part + 1).arg(flow.sections[part].first), body);
                secHdr->setStyleSheet("QLabel { font-size:11px; color:#3b2816; border:none; background:transparent; }");
                bodyLay->addWidget(secHdr);
                QStringList lines;
                for (int i = start; i < end; ++i) {
                    const auto &st = flow.steps[i];
                    if (st.title.startsWith("Continue ") || st.title.startsWith("Move to ") ||
                        st.title.startsWith("More roster "))
                        continue;
                    lines << ("• " + st.title);
                }
                auto *items = new QLabel(lines.join("\n"), body);
                items->setWordWrap(true);
                items->setTextFormat(Qt::PlainText);
                items->setStyleSheet(
                    "QLabel { font-size:11px; color:#5a4631; border:none; background:transparent; padding-left:8px; }");
                bodyLay->addWidget(items);
            }
        }
    }

    auto *links = new QLabel(body);
    links->setObjectName("triggerBoardTeardownLinks");
    links->setWordWrap(true);
    installBugfixLinkHandler(links);
    links->setStyleSheet("QLabel { font-size:11px; color:#4a3721; border:none; background:transparent; }");
    links->setText(
        QString("<b>Quick edit:</b> %1 · %2 · %3 · %4 (%5) · %6 (%7)")
            .arg(appRouteLink("promotion:36", "Angel Knight stat thresholds"),
                 appRouteLink("rule:zombieChance", "Zombie / Angel Knight odds"),
                 appRouteLink("tool:missionRewards", "Mission rewards"),
                 bugfixLink("mastabas_barrier_bitmask_shift", "Bugfix 1.13 Mastaba's Barrier"),
                 barrierFix ? "Active" : "Vanilla",
                 bugfixLink("victory_rewards_and_heal_preview", "Bugfix 1.15 Rewards"),
                 rewardsFix ? "Active" : "Vanilla"));
    bodyLay->addWidget(links);

    auto *closingNote = new QLabel(
        "After this engine teardown finishes, your Scenario Victory rules below run (ending with "
        "Complete Mission to set the scenario completion flag and turn the World Map icon to the Blue Flag).",
        body);
    closingNote->setWordWrap(true);
    closingNote->setStyleSheet(
        "QLabel { font-size:10px; color:#6b553b; font-style:italic; border:none; background:transparent; }");
    bodyLay->addWidget(closingNote);

    body->setVisible(expandedState);
    root->addWidget(body);
    return card;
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
    scroll_->viewport()->setAutoFillBackground(false);
    scroll_->setStyleSheet("QScrollArea { background: transparent; border: none; }");
    container_ = new QWidget(scroll_);
    container_->setAutoFillBackground(false);
    container_->setStyleSheet("background: transparent;");
    container_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    lanesLayout_ = new QVBoxLayout(container_);
    lanesLayout_->setSizeConstraint(QLayout::SetMinAndMaxSize);
    lanesLayout_->setContentsMargins(2, 2, 4, 8);
    lanesLayout_->setSpacing(8);
    scroll_->setWidget(container_);
    root->addWidget(scroll_, 1);

    connect(originFilter_, &QComboBox::currentIndexChanged, this, [this] { rebuild(true); });
    connect(searchEdit_, &QLineEdit::textChanged, this, [this] { rebuild(true); });
}

void EventTriggerBoard::setRules(int row, bool authoringSupported, bool singleGroup,
                                 const QVector<EventRuleCard::Info> &cards) {
    const bool sameRow = (row_ == row);
    if (!sameRow) collapsedGroups_ = {-1};
    row_ = row;
    authoringSupported_ = authoringSupported;
    singleGroup_ = singleGroup;
    cards_ = cards;
    rebuild(sameRow);
}

void EventTriggerBoard::setTriggerFilter(QString trigger) {
    if (triggerFilter_ == trigger) return;
    triggerFilter_ = std::move(trigger);
    rebuild(true);
}

void EventTriggerBoard::setGroupCollapsed(int group, bool collapsed) {
    if (collapsed)
        collapsedGroups_.insert(group);
    else
        collapsedGroups_.remove(group);
    if (auto *body = laneBodies_.value(group))
        body->setVisible(!collapsed);
    if (auto *chev = laneChevrons_.value(group))
        chev->setText(collapsed ? "▸" : "▾");
}

void EventTriggerBoard::selectEventIndex(int eventIndex) {
    selectedIndex_ = eventIndex;
    if (eventIndex >= 0) {
        int cardGroup = -999;
        for (const auto &card : cards_)
            if (card.eventIndex == eventIndex) {
                cardGroup = (card.group >= 0 && card.group <= 5) ? card.group : -1;
                break;
            }
        if (cardGroup != -999 && collapsedGroups_.contains(cardGroup))
            setGroupCollapsed(cardGroup, false);
        if (std::none_of(cardWidgets_.cbegin(), cardWidgets_.cend(), [eventIndex](auto *card) {
                return card->eventIndex() == eventIndex;
            })) {
            const QSignalBlocker origin(originFilter_), search(searchEdit_);
            originFilter_->setCurrentIndex(0);
            searchEdit_->clear();
            if (cardGroup != -999) collapsedGroups_.remove(cardGroup);
            rebuild(true);
        }
    }
    for (auto *w : cardWidgets_) {
        w->setSelected(w->eventIndex() == selectedIndex_);
        if (w->isSelected())
            QTimer::singleShot(0, w, [this, w] {
                if (w->isSelected() && w->isVisible()) scroll_->ensureWidgetVisible(w, 8, 8);
            });
    }
}

void EventTriggerBoard::rebuild(bool preserveScroll) {
    const int savedScroll = preserveScroll ? scroll_->verticalScrollBar()->value() : 0;
    cardWidgets_.clear();
    laneBodies_.clear();
    laneChevrons_.clear();
    while (auto *item = lanesLayout_->takeAt(0)) {
        if (auto *w = item->widget()) {
            w->hide();
            w->setParent(nullptr);
            w->deleteLater();
        }
        delete item;
    }

    const QString origin = originFilter_->currentData().toString();
    const QString q = searchEdit_->text().trimmed();
    const bool isScenarioRow =
        (row_ >= 4 && row_ <= 61) || EventAuthoring::newMissionSlot(row_);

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
        section->setObjectName(QString("triggerSwimlane_%1").arg(lane.group));
        section->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        section->setStyleSheet(
            QString("QFrame#triggerSwimlane_%2 { background:#efe4cc; border:1px solid #c9b58c; "
                    "border-left:4px solid %1; border-radius:6px; }")
                .arg(lane.accent)
                .arg(lane.group));
        auto *secLayout = new QVBoxLayout(section);
        secLayout->setContentsMargins(0, 0, 0, 0);
        secLayout->setSpacing(0);

        const bool allHelpers = lane.group < 0 && !laneCards.isEmpty() &&
            std::all_of(laneCards.cbegin(), laneCards.cend(),
                        [](const EventRuleCard::Info &c) { return c.trigger == "Shared event logic"; });
        const bool collapsed = collapsedGroups_.contains(lane.group) && (lane.group >= 0 || allHelpers);
        auto *chevron = new QLabel(collapsed ? "▸" : "▾", section);
        chevron->setObjectName(QString("triggerSwimlaneChevron_%1").arg(lane.group));
        chevron->setFixedWidth(18);
        chevron->setAlignment(Qt::AlignCenter);
        chevron->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        chevron->setStyleSheet(
            "QLabel { font-size:15px; font-weight:700; color:#4a3721; border:none; "
            "background:transparent; padding:0; }");
        laneChevrons_[lane.group] = chevron;

        auto *hdrFrame = new AccordionHeader(
            [this, g = lane.group] { setGroupCollapsed(g, !collapsedGroups_.contains(g)); },
            section);
        hdrFrame->setObjectName(QString("triggerSwimlaneHeader_%1").arg(lane.group));
        hdrFrame->setStyleSheet(
            QString("QFrame#triggerSwimlaneHeader_%1 { background:transparent; border:none; "
                    "border-radius:5px; }"
                    "QFrame#triggerSwimlaneHeader_%1:hover { background:rgba(74, 55, 33, 0.08); }")
                .arg(lane.group));
        auto *hdr = new QHBoxLayout(hdrFrame);
        hdr->setContentsMargins(8, 6, 8, 6);
        hdr->setSpacing(6);
        hdr->addWidget(chevron);

        QString laneTitle = lane.title;
        if (row_ == 1 && lane.group == 0)
            laneTitle = "0. New Game Opening & Setup";
        else if (row_ == 62 && lane.group == 0)
            laneTitle = "0. Endings, Remobilization & Epilogues";
        else if (row_ >= 110 && row_ <= 114 && lane.group == 0)
            laneTitle = "0. Chapter Introduction";
        else if (lane.group < 0 && !allHelpers)
            laneTitle = row_ == 70 ? "Area Investigation Routes" : "Shared / System Handlers";

        auto *titleLbl = new QLabel(laneTitle, hdrFrame);
        titleLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        titleLbl->setStyleSheet("QLabel { font-weight:700; font-size:12px; color:#2c1d10; border:none; "
                                "background:transparent; }");
        hdr->addWidget(titleLbl);

        const QString countText = allHelpers
            ? QString("%1 read-only helpers").arg(retailCount)
            : QString("%1 retail, %2 custom").arg(retailCount).arg(customCount);
        auto *countLbl = new QLabel(countText, hdrFrame);
        countLbl->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        countLbl->setStyleSheet(
            "QLabel { color:#6b553b; font-size:11px; border:none; background:transparent; }");
        hdr->addWidget(countLbl);
        hdr->addStretch(1);

        if (authoringSupported_ && lane.group >= 0) {
            auto *addBtn = new QPushButton("+ Add Rule", hdrFrame);
            addBtn->setStyleSheet("QPushButton { padding:2px 8px; font-size:11px; }");
            connect(addBtn, &QPushButton::clicked, this,
                    [this, g = lane.group] { emit addRuleRequested(g); });
            hdr->addWidget(addBtn);
        }
        secLayout->addWidget(hdrFrame);

        auto *body = new QWidget(section);
        body->setObjectName(QString("triggerSwimlaneBody_%1").arg(lane.group));
        body->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        auto *bodyLayout = new QVBoxLayout(body);
        bodyLayout->setContentsMargins(8, 2, 8, 8);
        bodyLayout->setSpacing(6);
        laneBodies_[lane.group] = body;

        if (isScenarioRow && lane.group == 0) {
            bool sawCustomStart = false;
            bool shadowsRetail = false;
            for (const auto &info : laneCards) {
                if (info.disabled) continue;
                if (!info.isRetail && info.startsBattle)
                    sawCustomStart = true;
                else if (info.isRetail && sawCustomStart) {
                    shadowsRetail = true;
                    break;
                }
            }
            if (shadowsRetail) {
                auto *warnCard = new QFrame(body);
                warnCard->setObjectName("triggerBoardOpeningShadowWarning");
                warnCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
                warnCard->setStyleSheet(
                    "QFrame#triggerBoardOpeningShadowWarning { background:#fdf1d6; "
                    "border:1px solid #d97706; border-left:3px solid #d97706; border-radius:5px; }");
                auto *wLay = new QHBoxLayout(warnCard);
                wLay->setContentsMargins(8, 6, 8, 6);
                wLay->setSpacing(6);
                wLay->addWidget(badgePill("Warning", "#b45309", "#fffaf0", warnCard));
                auto *wLbl = new QLabel(
                    "<b>Custom opening starts battle before retail opening:</b> because the custom rule above "
                    "ends with <i>Start battle</i>, the retail opening rule below it will never run. "
                    "Disable the retail rule if replacing it, or remove <i>Start battle</i> if you only want "
                    "setup actions to run before the retail opening.",
                    warnCard);
                wLbl->setWordWrap(true);
                wLbl->setStyleSheet("QLabel { font-size:11px; color:#5c3409; border:none; background:transparent; }");
                wLay->addWidget(wLbl, 1);
                bodyLayout->addWidget(warnCard);
            }
        }
        if (isScenarioRow && lane.group == 4) {
            bodyLayout->addWidget(
                buildSharedDefeatBanner(body, [this] { emit openSharedDefeatRequested(); }));
        }
        if (isScenarioRow && lane.group == 5) {
            bodyLayout->addWidget(buildEngineTeardownCard(project_, teardownExpanded_, body));
        }

        if (laneCards.isEmpty()) {
            auto *empty = new QLabel("No rules in this trigger.", body);
            empty->setStyleSheet("QLabel { color:#7a6750; font-style:italic; font-size:11px; "
                                 "border:none; background:transparent; padding:2px 6px; }");
            bodyLayout->addWidget(empty);
        } else {
            for (const auto &info : laneCards) {
                auto *card = new EventRuleCard(info, body);
                card->setSelected(info.eventIndex == selectedIndex_);
                connect(card, &EventRuleCard::clicked, this, &EventTriggerBoard::ruleSelected);
                connect(card, &EventRuleCard::editRequested, this, &EventTriggerBoard::editRuleRequested);
                connect(card, &EventRuleCard::copyRequested, this, &EventTriggerBoard::copyRuleRequested);
                connect(card, &EventRuleCard::convertRequested, this,
                        &EventTriggerBoard::convertRuleRequested);
                connect(card, &EventRuleCard::toggleDisabledRequested, this,
                        &EventTriggerBoard::toggleDisabledRequested);
                connect(card, &EventRuleCard::moveRequested, this, &EventTriggerBoard::moveRuleRequested);
                connect(card, &EventRuleCard::flagClicked, this, &EventTriggerBoard::flagClicked);
                connect(card, &EventRuleCard::sceneClicked, this, &EventTriggerBoard::sceneClicked);
                cardWidgets_ << card;
                bodyLayout->addWidget(card);
            }
        }

        body->setVisible(!collapsed);
        secLayout->addWidget(body);
        lanesLayout_->addWidget(section);
    }

    lanesLayout_->addStretch(1);
    QTimer::singleShot(0, scroll_, [this, savedScroll] {
        scroll_->verticalScrollBar()->setValue(savedScroll);
    });
}

} // namespace lordly
