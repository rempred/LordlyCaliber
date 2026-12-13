#include "app/player_decision_dialog.h"
#include "app/event_rule_edit_service.h"
#include "app/event_tree_dialog.h"
#include "engine/event_authoring.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QJsonArray>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
void showPlayerDecisions(QWidget *owner, Project *project_, EventRuleEditService &edits, int row_, int entry,
                         QVector<PlayerDecision> decisions_, QVector<StoryEvent> events_,
                         std::function<void(int, int, int)> editCutscene,
                         std::function<void(QJsonObject)> createRule) {
    if (decisions_.isEmpty()) return;
    QDialog dialog(owner);
    dialog.setWindowTitle("Player decisions");
    dialog.resize(900, 650);
    auto layout = new QVBoxLayout(&dialog);
    auto form = new QFormLayout;
    layout->addLayout(form);
    auto question = new QComboBox;
    question->setObjectName("decisionQuestion");
    form->addRow("Question", question);
    auto variant = new QComboBox;
    variant->setObjectName("decisionVersion");
    form->addRow("Scene / rule", variant);
    QMap<QString, QVector<int>> groups;
    QString initialGroup;
    int initial = -1;
    for (int i = 0; i < decisions_.size(); ++i) {
        const auto &d = decisions_[i];
        const auto key = QString("%1/%2/%3").arg(d.group).arg(d.archive).arg(d.dialogue);
        if (!groups.contains(key)) question->addItem(d.answers[0].text + " / " + d.answers[1].text, key);
        groups[key] << i;
        if (d.entry == entry) {
            initial = i;
            initialGroup = key;
        }
    }
    auto scope = new QComboBox;
    scope->setObjectName("decisionScope");
    form->addRow("Apply edit to", scope);
    auto swap = new QCheckBox("Swap the outcomes of these answers");
    swap->setObjectName("decisionSwap");
    layout->addWidget(swap);
    auto common = new QLabel;
    common->setTextFormat(Qt::PlainText);
    common->setObjectName("decisionCommonEffects");
    layout->addWidget(common);
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    layout->addWidget(scroll, 1);
    auto body = new QWidget;
    auto columns = new QHBoxLayout(body);
    scroll->setWidget(body);
    std::array<QGroupBox *, 2> cards;
    std::array<QLabel *, 2> descriptions;
    std::array<QPushButton *, 2> inspectButtons;
    int inspect = -1;
    bool create = false, play = false;
    for (int i = 0; i < 2; ++i) {
        cards[i] = new QGroupBox;
        auto col = new QVBoxLayout(cards[i]);
        descriptions[i] = new QLabel;
        descriptions[i]->setTextFormat(Qt::PlainText);
        descriptions[i]->setTextInteractionFlags(Qt::TextSelectableByMouse);
        descriptions[i]->setObjectName(QString("decisionEffects%1").arg(i));
        col->addWidget(descriptions[i]);
        col->addStretch();
        auto steps = new QPushButton("Edit outcome steps…");
        col->addWidget(steps);
        inspectButtons[i] = steps;
        QObject::connect(swap, &QCheckBox::toggled, steps, &QPushButton::setDisabled);
        QObject::connect(steps, &QPushButton::clicked, &dialog, [&, i] {
            inspect = decisions_[variant->currentData().toInt()].answers[i].destination;
            dialog.reject();
        });
        columns->addWidget(cards[i], 1);
    }
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    auto save = buttons->button(QDialogButtonBox::Save);
    save->setEnabled(false);
    auto playQuestion = buttons->addButton("Preview decision…", QDialogButtonBox::ActionRole);
    playQuestion->setObjectName("previewStoryDecision");
    playQuestion->setVisible(bool(editCutscene));
    QObject::connect(swap, &QCheckBox::toggled, playQuestion, &QPushButton::setDisabled);
    QObject::connect(playQuestion, &QPushButton::clicked, &dialog, [&] {
        play = true;
        dialog.reject();
    });
    auto newRule = buttons->addButton("Create rule using this question…", QDialogButtonBox::ActionRole);
    newRule->setObjectName("createDecisionRule");
    newRule->setVisible(EventAuthoring::supported(row_));
    QObject::connect(swap, &QCheckBox::toggled, newRule, &QPushButton::setDisabled);
    QObject::connect(newRule, &QPushButton::clicked, &dialog, [&] {
        create = true;
        dialog.reject();
    });
    auto preview = [&] {
        if (variant->currentIndex() < 0) return;
        const auto &d = decisions_[variant->currentData().toInt()];
        const auto members = groups.value(question->currentData().toString());
        const bool editable =
            !d.keptOutcome && !d.addedCondition &&
            (!scope->currentData().toBool() || std::none_of(members.cbegin(), members.cend(), [&](int i) {
                return decisions_[i].keptOutcome || decisions_[i].addedCondition;
            }));
        swap->setEnabled(editable);
        if (!editable) swap->setChecked(false);
        QStringList details = d.commonEffects;
        if (d.keptOutcome)
            details.prepend(
                "Both answers use the retained branch. Restore the condition in Logic to separate them.");
        else if (d.addedCondition)
            details.prepend("An added condition controls these outcomes.");
        else if (!editable)
            details.prepend(
                "Another use has an edited condition. Select this use only to swap its outcomes.");
        common->setVisible(!details.isEmpty());
        common->setText(details.join("\n"));
        for (int i = 0; i < 2; ++i) {
            cards[i]->setTitle(d.answers[i].text);
            inspectButtons[i]->setText(d.addedCondition ? "Edit condition…" : "Edit outcome steps…");
            const auto &effects = d.answers[swap->isChecked() ? 1 - i : i].effects;
            descriptions[i]->setText(effects.join("\n\n"));
        }
    };
    auto selectQuestion = [&] {
        const auto members = groups.value(question->currentData().toString());
        const QSignalBlocker block(variant);
        variant->clear();
        scope->clear();
        swap->setChecked(false);
        QMap<QString, int> nameCounts;
        for (int i : members)
            ++nameCounts[decisions_[i].scene];
        for (int i : members) {
            const auto &d = decisions_[i];
            QString name = d.scene;
            if (name.isEmpty() || nameCounts.value(name) > 1) {
                const auto event = std::find_if(events_.cbegin(), events_.cend(),
                                                [&](const auto &e) { return e.entry == d.entry; });
                const auto rule = event != events_.cend() && event->ruleIndex >= 0
                                      ? QString("Rule %1").arg(event->ruleIndex + 1)
                                      : QString("Rule at %1").arg(d.entry);
                name = name.isEmpty() ? rule : rule + " · " + name;
            }
            variant->addItem(name, i);
        }
        scope->addItem("This use only", false);
        if (members.size() > 1)
            scope->addItem(QString("All %1 uses of this question in this trigger").arg(members.size()), true);
        if (members.contains(initial)) variant->setCurrentIndex(variant->findData(initial));
        preview();
    };
    QObject::connect(question, &QComboBox::currentIndexChanged, &dialog, selectQuestion);
    QObject::connect(variant, &QComboBox::currentIndexChanged, &dialog, preview);
    QObject::connect(scope, &QComboBox::currentIndexChanged, &dialog, preview);
    QObject::connect(swap, &QCheckBox::toggled, save, &QPushButton::setEnabled);
    QObject::connect(swap, &QCheckBox::toggled, &dialog, preview);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (!initialGroup.isEmpty()) question->setCurrentIndex(question->findData(initialGroup));
    selectQuestion();
    if (dialog.exec() != QDialog::Accepted) {
        if (play && editCutscene) {
            const auto d = decisions_[variant->currentData().toInt()];
            editCutscene(d.selector, row_, d.questionOffset);
            return;
        }
        if (inspect >= 0) edits.selectOffset(inspect);
        if (create) {
            const auto &d = decisions_[variant->currentData().toInt()];
            QJsonObject draft{{"name", "New player decision"},
                              {"group", d.group},
                              {"relativeTo", d.entry},
                              {"nodes", eventQuestionSteps(d.selector, d.answers[0].value)}};
            for (const auto &e : events_)
                if (e.entry == d.entry && e.group >= 1 && e.group <= 4 && !e.triggerFields.isEmpty())
                    draft["target"] = e.triggerFields.first().value;
            createRule(draft);
        }
        return;
    }
    if (!swap->isChecked()) return;
    const auto members = scope->currentData().toBool() ? groups.value(question->currentData().toString())
                                                       : QVector<int>{variant->currentData().toInt()};
    try {
        auto next = *project_->sceneEvents();
        for (int i : members) {
            const auto &d = decisions_[i];
            const int newValue = d.answers[d.answerField.value == d.answers[0].value ? 1 : 0].value;
            EventFlow::set(next, *project_->scenePrograms(), row_, d.answerField, newValue);
        }
        edits.commit(next);
    } catch (const std::exception &e) {
        edits.error(QString::fromUtf8(e.what()));
    }
}
} // namespace lordly
