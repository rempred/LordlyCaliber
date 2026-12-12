#include "app/world_arrival_board.h"
#include "engine/campaign_map.h"
#include "engine/event_script.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

namespace lordly {

WorldArrivalBoard::WorldArrivalBoard(Project *project, QWidget *parent)
    : QWidget(parent), project_(project) {
    setObjectName("worldArrivalBoard");
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(6);

    auto *top = new QHBoxLayout;
    headerLabel_ = new QLabel(this);
    headerLabel_->setStyleSheet("QLabel { font-weight:700; font-size:13px; }");
    top->addWidget(headerLabel_, 1);

    addBtn_ = new QPushButton("+ Add Arrival Rule", this);
    addBtn_->setObjectName("worldArrivalAddRule");
    connect(addBtn_, &QPushButton::clicked, this, [this] { editRule(-1); });
    top->addWidget(addBtn_);

    testBtn_ = new QPushButton("Test Arrival", this);
    testBtn_->setObjectName("worldArrivalTest");
    connect(testBtn_, &QPushButton::clicked, this, [this] { emit testLocationRequested(row_, location_); });
    top->addWidget(testBtn_);
    root->addLayout(top);

    auto *hint = new QLabel("Rules are checked top-to-bottom. The first matching rule wins; otherwise the player stays on the World Map.", this);
    hint->setWordWrap(true);
    hint->setStyleSheet("QLabel { color:#6b553b; font-size:11px; }");
    root->addWidget(hint);

    scroll_ = new QScrollArea(this);
    scroll_->setWidgetResizable(true);
    scroll_->setFrameShape(QFrame::NoFrame);
    container_ = new QWidget(scroll_);
    container_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    stackLayout_ = new QVBoxLayout(container_);
    stackLayout_->setSizeConstraint(QLayout::SetMinAndMaxSize);
    stackLayout_->setContentsMargins(4, 4, 4, 10);
    stackLayout_->setSpacing(5);
    scroll_->setWidget(container_);
    root->addWidget(scroll_, 1);
}

void WorldArrivalBoard::setLocation(int row, int location) {
    row_ = row;
    location_ = location;
    matchedTargetRow_ = -1;
    rebuild();
}

void WorldArrivalBoard::applySimulation(const EventSimulationResult &result) {
    matchedTargetRow_ = result.switchedToRow;
    rebuild();
}

void WorldArrivalBoard::rebuild() {
    while (auto *item = stackLayout_->takeAt(0)) {
        if (auto *w = item->widget()) w->deleteLater();
        delete item;
    }
    if (!project_ || !project_->sceneEvents()) return;

    project_->loadCampaignMap();
    const QString locName = project_->campaignMap()
                                ? project_->campaignMap()->name(location_)
                                : QString("Location %1").arg(location_);
    headerLabel_->setText(QString("%1 · %2 (Row %3)")
                              .arg(locName, row_ == 70 ? "Area Investigation Arrival" : "Story Arrival")
                              .arg(row_));
    addBtn_->setVisible(row_ == 0);

    const auto &events = *project_->sceneEvents();
    const auto rules = row_ == 0 ? events.flagEdits()["0"].toObject()[QString::number(location_)].toArray()
                                 : QJsonArray{};

    auto programLabel = [&](int r) {
        const auto m = events.missionName(r);
        return m.isEmpty() ? QString("Row %1 · %2").arg(r).arg(EventScript::rowName(r))
                           : QString("Row %1 · %2").arg(r).arg(m);
    };

    for (int i = 0; i < rules.size(); ++i) {
        const auto rule = rules[i].toObject();
        const int targetRow = rule["event"].toInt();
        const auto conds = rule["conditions"].toArray();
        QStringList condTexts;
        for (const auto &cv : conds) {
            const auto c = cv.toObject();
            condTexts << QString("%1 is %2")
                             .arg(events.flagName(c["flag"].toInt(), 0),
                                  c["value"].toBool() ? "ON" : "OFF");
        }

        auto *card = new QFrame(container_);
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        const bool matched = (matchedTargetRow_ == targetRow && targetRow > 0);
        card->setStyleSheet(QString("QFrame { background:%1; border:%2; border-radius:6px; }")
                                .arg(matched ? "#e6f6ec" : "#fffaf0",
                                     matched ? "2px solid #15803d" : "1px solid #cbb994"));
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(10, 8, 10, 8);
        cl->setSpacing(4);

        auto *hdr = new QHBoxLayout;
        auto *rank = new QLabel(QString("Rule #%1").arg(i + 1), card);
        rank->setStyleSheet("QLabel { background:#7a2222; color:#fffaf0; border-radius:4px; padding:2px 6px; font-weight:600; font-size:11px; border:none; }");
        hdr->addWidget(rank);

        auto *destLbl = new QLabel("Load " + programLabel(targetRow), card);
        destLbl->setStyleSheet("QLabel { font-weight:700; color:#2c1d10; border:none; background:transparent; }");
        hdr->addWidget(destLbl, 1);

        auto *openBtn = new QPushButton("Open Scenario →", card);
        openBtn->setFixedHeight(22);
        connect(openBtn, &QPushButton::clicked, this, [this, targetRow] { emit openTargetMission(targetRow); });
        hdr->addWidget(openBtn);

        auto *upBtn = new QPushButton("↑", card);
        upBtn->setFixedSize(22, 22);
        upBtn->setEnabled(i > 0);
        connect(upBtn, &QPushButton::clicked, this, [this, rules, i] {
            auto next = rules;
            const auto tmp = next[i - 1];
            next[i - 1] = next[i];
            next[i] = tmp;
            emit rulesChanged(location_, next);
        });
        hdr->addWidget(upBtn);

        auto *dnBtn = new QPushButton("↓", card);
        dnBtn->setFixedSize(22, 22);
        dnBtn->setEnabled(i + 1 < rules.size());
        connect(dnBtn, &QPushButton::clicked, this, [this, rules, i] {
            auto next = rules;
            const auto tmp = next[i + 1];
            next[i + 1] = next[i];
            next[i] = tmp;
            emit rulesChanged(location_, next);
        });
        hdr->addWidget(dnBtn);

        auto *edBtn = new QPushButton("Edit", card);
        edBtn->setFixedHeight(22);
        connect(edBtn, &QPushButton::clicked, this, [this, i] { editRule(i); });
        hdr->addWidget(edBtn);

        auto *delBtn = new QPushButton("Remove", card);
        delBtn->setFixedHeight(22);
        connect(delBtn, &QPushButton::clicked, this, [this, rules, i] {
            auto next = rules;
            next.removeAt(i);
            emit rulesChanged(location_, next);
        });
        hdr->addWidget(delBtn);
        cl->addLayout(hdr);

        auto *whenLbl = new QLabel("WHEN: " + (condTexts.isEmpty() ? QString("Always (unconditional)") : condTexts.join(" AND ")), card);
        whenLbl->setWordWrap(true);
        whenLbl->setStyleSheet("QLabel { color:#1e40af; font-size:11px; border:none; background:transparent; }");
        cl->addWidget(whenLbl);

        const int cf = rule["clearFrom"].toInt(), ct = rule["clearTo"].toInt();
        if (cf < ct) {
            auto *clrLbl = new QLabel(QString("Clears temporary flags %1..%2 before loading").arg(cf).arg(ct - 1), card);
            clrLbl->setStyleSheet("QLabel { color:#6b553b; font-size:11px; border:none; background:transparent; }");
            cl->addWidget(clrLbl);
        }

        stackLayout_->addWidget(card);

        auto *arrow = new QLabel("↓  if not matched", container_);
        arrow->setAlignment(Qt::AlignCenter);
        arrow->setStyleSheet("QLabel { color:#7a6750; font-size:11px; }");
        stackLayout_->addWidget(arrow);
    }

    auto *fallback = new QFrame(container_);
    fallback->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    fallback->setStyleSheet("QFrame { background:#efe4cc; border:1px dashed #a8936e; border-radius:6px; }");
    auto *fl = new QVBoxLayout(fallback);
    fl->setContentsMargins(10, 8, 10, 8);
    const QString fbText = rules.isEmpty()
                               ? (row_ == 70
                                      ? "Uses retail Area Investigation routing table (click Test Arrival or inspect details on the right)."
                                      : "Uses retail World Map story routing (click + Add Arrival Rule above to add custom priority rules before retail routing).")
                               : "Fallback: Continue to retail arrival rules, or stay on the World Map.";
    auto *fLbl = new QLabel(fbText, fallback);
    fLbl->setWordWrap(true);
    fLbl->setStyleSheet("QLabel { color:#4a3721; font-size:11px; border:none; background:transparent; }");
    fl->addWidget(fLbl);
    stackLayout_->addWidget(fallback);
    stackLayout_->addStretch(1);
}

void WorldArrivalBoard::editRule(int ruleIndex) {
    if (!project_ || !project_->sceneEvents() || row_ != 0) return;
    const auto &events = *project_->sceneEvents();
    auto rules = events.flagEdits()["0"].toObject()[QString::number(location_)].toArray();
    QJsonObject current = (ruleIndex >= 0 && ruleIndex < rules.size())
                              ? rules[ruleIndex].toObject()
                              : QJsonObject{{"event", 4}, {"clearFrom", 200}, {"clearTo", 255}, {"conditions", QJsonArray{}}};

    QDialog dlg(this);
    dlg.setWindowTitle(ruleIndex < 0 ? "Add World Arrival Rule" : "Edit World Arrival Rule");
    auto *lay = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout;

    auto *targetCombo = new QComboBox(&dlg);
    for (int r = 1; r < SceneEvents::rowCapacity; ++r) {
        if (r < SceneEvents::retailRowCount || !events.missionName(r).isEmpty()) {
            const auto m = events.missionName(r);
            targetCombo->addItem(m.isEmpty() ? QString("Row %1").arg(EventScript::rowName(r)) : QString("Row %1 · %2").arg(r).arg(m), r);
        }
    }
    const int curIdx = targetCombo->findData(current["event"].toInt(4));
    if (curIdx >= 0) targetCombo->setCurrentIndex(curIdx);
    form->addRow("Load Event Row:", targetCombo);

    auto *useCond = new QCheckBox("Require story flag condition", &dlg);
    const auto existingConds = current["conditions"].toArray();
    useCond->setChecked(!existingConds.isEmpty());
    form->addRow(useCond);

    auto *flagCombo = new QComboBox(&dlg);
    const auto choices = events.flagChoices(0);
    for (auto it = choices.cbegin(); it != choices.cend(); ++it)
        flagCombo->addItem(QString("Flag %1 · %2").arg(it.key()).arg(it.value()), it.key());
    auto *flagState = new QComboBox(&dlg);
    flagState->addItem("OFF (0)", false);
    flagState->addItem("ON (1)", true);
    if (!existingConds.isEmpty()) {
        const auto c0 = existingConds[0].toObject();
        const int fi = flagCombo->findData(c0["flag"].toInt());
        if (fi >= 0) flagCombo->setCurrentIndex(fi);
        flagState->setCurrentIndex(c0["value"].toBool() ? 1 : 0);
    }
    flagCombo->setEnabled(useCond->isChecked());
    flagState->setEnabled(useCond->isChecked());
    connect(useCond, &QCheckBox::toggled, flagCombo, &QWidget::setEnabled);
    connect(useCond, &QCheckBox::toggled, flagState, &QWidget::setEnabled);
    form->addRow("Flag:", flagCombo);
    form->addRow("Required state:", flagState);

    auto *cfSpin = new QSpinBox(&dlg);
    cfSpin->setRange(0, 255);
    cfSpin->setValue(current["clearFrom"].toInt(200));
    auto *ctSpin = new QSpinBox(&dlg);
    ctSpin->setRange(0, 255);
    ctSpin->setValue(current["clearTo"].toInt(255));
    form->addRow("Clear flags from:", cfSpin);
    form->addRow("Clear flags before (excl.):", ctSpin);
    lay->addLayout(form);

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(bb);

    if (dlg.exec() != QDialog::Accepted) return;

    QJsonArray conds;
    if (useCond->isChecked()) {
        conds.append(QJsonObject{{"flag", flagCombo->currentData().toInt()},
                                 {"value", flagState->currentData().toBool()}});
    }
    QJsonObject updated{
        {"event", targetCombo->currentData().toInt()},
        {"clearFrom", cfSpin->value()},
        {"clearTo", ctSpin->value()},
        {"conditions", conds}};
    if (ruleIndex >= 0 && ruleIndex < rules.size()) rules[ruleIndex] = updated;
    else rules.append(updated);
    emit rulesChanged(location_, rules);
}

} // namespace lordly
