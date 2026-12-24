#include "app/world_arrival_board.h"
#include "engine/campaign_map.h"
#include "engine/event_script.h"
#include "engine/scene_events.h"
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QCompleter>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QVariant>
#include <optional>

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
    root->addLayout(top);

    auto *hint = new QLabel("Rules are checked top-to-bottom. The first matching rule wins. If none matches, the existing arrival logic runs.", this);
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
    if(row!=row_ || location!=location_)selectedRule_=-1;
    row_ = row;
    location_ = location;
    rebuild();
}

void WorldArrivalBoard::selectRule(int index) {
    selectedRule_=index;
    for(int i=0;i<ranks_.size();++i)ranks_[i]->setChecked(i==index);
}

void WorldArrivalBoard::rebuild() {
    ranks_.clear();
    while (auto *item = stackLayout_->takeAt(0)) {
        if (auto *w = item->widget()) { w->hide(); w->deleteLater(); }
        delete item;
    }
    if (!project_ || !project_->sceneEvents()) return;

    project_->loadCampaignMap();
    const QString locName = project_->campaignMap()
                                ? project_->campaignMap()->displayName(location_)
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
        const int chaosMin = rule.value("chaosMin").toInt(0);
        const int chaosMax = rule.value("chaosMax").toInt(100);
        if (chaosMin > 0 || chaosMax < 100)
            condTexts << QString("Chaos Frame %1–%2").arg(chaosMin).arg(chaosMax);

        auto *card = new QFrame(container_);
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        card->setProperty("arrivalRule", i);
        card->setStyleSheet("QFrame { background:#fffaf0; border:1px solid #cbb994; border-radius:6px; }");
        auto *cl = new QVBoxLayout(card);
        cl->setContentsMargins(10, 8, 10, 8);
        cl->setSpacing(4);

        auto *hdr = new QHBoxLayout;
        auto *rank = new QPushButton(QString("Rule #%1").arg(i + 1), card);
        rank->setCheckable(true);
        rank->setChecked(i==selectedRule_);
        rank->setToolTip("Inspect this arrival rule");
        rank->setStyleSheet("QPushButton:checked { background:#7a2222; color:#fffaf0; }");
        connect(rank,&QPushButton::clicked,this,[this,i]{emit ruleSelected(i);});
        ranks_.append(rank);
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
            next.insert(i - 1, next.takeAt(i));
            emit rulesChanged(location_, next);
        });
        hdr->addWidget(upBtn);

        auto *dnBtn = new QPushButton("↓", card);
        dnBtn->setObjectName(QString("worldArrivalDown_%1").arg(i));
        dnBtn->setFixedSize(22, 22);
        dnBtn->setEnabled(i + 1 < rules.size());
        connect(dnBtn, &QPushButton::clicked, this, [this, rules, i] {
            auto next = rules;
            next.insert(i + 1, next.takeAt(i));
            emit rulesChanged(location_, next);
        });
        hdr->addWidget(dnBtn);

        auto *edBtn = new QPushButton("Edit", card);
        edBtn->setObjectName(QString("worldArrivalEdit_%1").arg(i));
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
    const bool replaced = events.flagEdits()[QString::number(row_)].toObject()["replace"].toBool() ||
                          (row_ == 0 && events.worldNodeReplaced(location_));
    const QString fbText = replaced ? "If no rule matches, stay on the World Map."
                           : row_ == 70 ? "Use the original Area Investigation routing table."
                                        : "If no rule matches, use the original World Map arrival rules.";
    auto *fLbl = new QLabel(fbText, fallback);
    fLbl->setWordWrap(true);
    fLbl->setStyleSheet("QLabel { color:#4a3721; font-size:11px; border:none; background:transparent; }");
    fl->addWidget(fLbl);
    stackLayout_->addWidget(fallback);
    stackLayout_->addStretch(1);
}

std::optional<QJsonArray> editArrivalRules(QWidget *parent, const SceneEvents &events, int node,
                                           int row, QComboBox *event,
                                           const QVector<int> &suggestedFlags) {
    QDialog dialog(parent);
    event->setParent(&dialog);
    const auto original = events.flagEdits()["0"].toObject()[QString::number(node)].toArray();
    auto rules = original;
    if (node < 1 || row >= rules.size())
        return {};
    const auto current =
        row >= 0
            ? rules[row].toObject()
            : QJsonObject{
                  {"event", 4}, {"clearFrom", 200}, {"clearTo", 255}, {"conditions", QJsonArray{}}};
    dialog.setWindowTitle(row < 0 ? "Add story branch" : "Edit story branch");
    auto layout = new QVBoxLayout(&dialog);
    auto form = new QFormLayout;
    if (event->findData(current["event"].toInt()) < 0)
        event->addItem(EventScript::rowName(current["event"].toInt()), current["event"].toInt());
    event->setObjectName("storyBranchDestination");
    event->setCurrentIndex(event->findData(current["event"].toInt()));
    form->addRow("Enter", event);
    layout->addLayout(form);
    auto priority = new QSpinBox;
    priority->setObjectName("storyBranchPriority");
    priority->setRange(1, rules.size() + (row < 0 ? 1 : 0));
    priority->setValue(row < 0 ? 1 : row + 1);
    form->addRow("Priority (first match wins)", priority);
    auto table = new QTableWidget(0, 2);
    table->setObjectName("storyBranchConditions");
    table->setHorizontalHeaderLabels({"Flag", "Required value"});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    layout->addWidget(table);
    const auto choices = events.flagChoices(0);
    auto addCondition = [table, &choices, &suggestedFlags](const QJsonObject &condition) {
        const int id = condition["flag"].toInt();
        int r = table->rowCount();
        table->insertRow(r);
        auto flag = new QComboBox;
        flag->setEditable(true);
        flag->setInsertPolicy(QComboBox::NoInsert);
        flag->setMaxVisibleItems(18);
        flag->setMinimumContentsLength(16);
        flag->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        if (flag->view()) {
            flag->view()->setMinimumWidth(560);
            flag->view()->setTextElideMode(Qt::ElideNone);
        }
        QSet<int> addedSuggested;
        for (int sid : suggestedFlags) {
            if (choices.contains(sid) && !addedSuggested.contains(sid)) {
                flag->addItem(choices.value(sid), sid);
                addedSuggested.insert(sid);
            }
        }
        if (!addedSuggested.isEmpty())
            flag->insertSeparator(flag->count());
        for (auto [f, label] : choices.asKeyValueRange())
            if (!addedSuggested.contains(f))
                flag->addItem(label, f);
        if (flag->findData(id) < 0)
            flag->addItem(QString("Flag %1").arg(id), id);
        flag->setProperty("condition", condition);
        flag->setCurrentIndex(flag->findData(id));
        if (flag->lineEdit())
            flag->lineEdit()->setCursorPosition(0);
        if (flag->completer()) {
            flag->completer()->setFilterMode(Qt::MatchContains);
            flag->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        }
        flag->setToolTip(flag->currentText());
        QObject::connect(flag, &QComboBox::currentTextChanged, flag,
                         [flag](const QString &t) { flag->setToolTip(t); });
        table->setCellWidget(r, 0, flag);
        auto value = new QComboBox;
        value->addItems({"OFF", "ON"});
        value->setCurrentIndex(condition["value"].toBool());
        table->setCellWidget(r, 1, value);
    };
    for (const auto &value : current["conditions"].toArray())
        addCondition(value.toObject());
    auto actions = new QHBoxLayout;
    auto add = new QPushButton("Add condition");
    add->setObjectName("storyBranchAddCondition");
    auto remove = new QPushButton("Remove condition");
    remove->setObjectName("storyBranchRemoveCondition");
    actions->addWidget(add);
    actions->addWidget(remove);
    layout->addLayout(actions);
    const int defaultNewFlag = suggestedFlags.isEmpty() ? 0 : suggestedFlags.first();
    QObject::connect(add, &QPushButton::clicked, &dialog, [=] {
        if (table->rowCount() < 16)
            addCondition({{"flag", defaultNewFlag}, {"value", false}});
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [=] {
        if (table->currentRow() >= 0)
            table->removeRow(table->currentRow());
    });
    const int initChaosMin = current.value("chaosMin").toInt(0);
    const int initChaosMax = current.value("chaosMax").toInt(100);
    const bool initChaos = initChaosMin > 0 || initChaosMax < 100;
    auto *chaosRow = new QHBoxLayout;
    auto *chaosEnabled = new QCheckBox("Require Chaos Frame range:");
    chaosEnabled->setObjectName("storyBranchChaosEnabled");
    chaosEnabled->setChecked(initChaos);
    auto *chaosMinSpin = new QSpinBox;
    chaosMinSpin->setObjectName("storyBranchChaosMin");
    chaosMinSpin->setRange(0, 100);
    chaosMinSpin->setValue(initChaosMin);
    chaosMinSpin->setEnabled(initChaos);
    auto *chaosMaxSpin = new QSpinBox;
    chaosMaxSpin->setObjectName("storyBranchChaosMax");
    chaosMaxSpin->setRange(0, 100);
    chaosMaxSpin->setValue(initChaosMax);
    chaosMaxSpin->setEnabled(initChaos);
    chaosRow->addWidget(chaosEnabled);
    chaosRow->addWidget(new QLabel("Min"));
    chaosRow->addWidget(chaosMinSpin);
    chaosRow->addWidget(new QLabel("Max"));
    chaosRow->addWidget(chaosMaxSpin);
    chaosRow->addStretch(1);
    layout->addLayout(chaosRow);
    QObject::connect(chaosEnabled, &QCheckBox::toggled, &dialog, [=](bool on) {
        chaosMinSpin->setEnabled(on);
        chaosMaxSpin->setEnabled(on);
    });
    auto info = new QLabel("All listed conditions (and optional Chaos Frame range) must match. With no conditions this branch always runs. "
                           "Unless 'Replace built-in game rules' is enabled on this location, unmatched arrivals fall through to the original game rules.");
    info->setWordWrap(true);
    layout->addWidget(info);
    auto clearFrom = new QSpinBox, clearTo = new QSpinBox;
    clearFrom->setRange(0, 255);
    clearTo->setRange(0, 255);
    clearFrom->setValue(current["clearFrom"].toInt());
    clearTo->setValue(current["clearTo"].toInt());
    auto advanced = new QFormLayout;
    advanced->addRow("Clear temporary flags from ID", clearFrom);
    advanced->addRow("Stop before ID", clearTo);
    layout->addLayout(advanced);
    auto error = new QLabel;
    error->setWordWrap(true);
    layout->addWidget(error);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            QJsonArray tests;
            for (int r = 0; r < table->rowCount(); ++r) {
                auto flag = qobject_cast<QComboBox *>(table->cellWidget(r, 0));
                auto value = qobject_cast<QComboBox *>(table->cellWidget(r, 1));
                const int chosenIdx = flag->currentIndex();
                int chosenFlag = flag->currentData().toInt();
                if (chosenIdx < 0 || flag->itemText(chosenIdx) != flag->currentText()) {
                    const int matchIdx = flag->findText(flag->currentText(), Qt::MatchFixedString);
                    if (matchIdx >= 0) chosenFlag = flag->itemData(matchIdx).toInt();
                }
                auto condition = flag->property("condition").toJsonObject();
                condition["flag"] = chosenFlag;
                condition["value"] = value->currentIndex() == 1;
                tests.append(condition);
            }
            auto rule = current;
            rule["event"] = event->currentData().toInt();
            rule["clearFrom"] = clearFrom->value();
            rule["clearTo"] = clearTo->value();
            rule["conditions"] = tests;
            if (chaosEnabled->isChecked() && (chaosMinSpin->value() > 0 || chaosMaxSpin->value() < 100)) {
                if (chaosMinSpin->value() > chaosMaxSpin->value())
                    throw Error("Chaos Frame minimum must not exceed maximum");
                rule["chaosMin"] = chaosMinSpin->value();
                rule["chaosMax"] = chaosMaxSpin->value();
            } else {
                rule.remove("chaosMin");
                rule.remove("chaosMax");
            }
            auto candidate = rules;
            if (row >= 0)
                candidate.removeAt(row);
            candidate.insert(priority->value() - 1, rule);
            auto next = events;
            next.setWorldRules(node, candidate);
            rules = candidate;
            dialog.accept();
        } catch (const Error &e) {
            error->setText(QString::fromUtf8(e.what()));
        }
    });
    dialog.resize(700, 490);
    if (dialog.exec() != QDialog::Accepted || rules == original)
        return {};
    return rules;
}

void WorldArrivalBoard::editRule(int ruleIndex) {
    if (!project_ || !project_->sceneEvents() || row_ != 0)
        return;
    const auto &events = *project_->sceneEvents();
    auto target = new QComboBox;
    for (int r = 1; r < SceneEvents::rowCapacity; ++r) {
        const auto name = events.missionName(r);
        if (r < SceneEvents::retailRowCount || !name.isEmpty())
            target->addItem(name.isEmpty() ? EventScript::rowName(r)
                                           : QString("Row %1 · %2").arg(r).arg(name), r);
    }
    if (auto rules = editArrivalRules(this, events, location_, ruleIndex, target))
        emit rulesChanged(location_, *rules);
}

} // namespace lordly
