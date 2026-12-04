#include "app/event_flag_links.h"
#include "app/event_tree_dialog.h"
#include "app/main_window.h"
#include "engine/event_authoring.h"
#include "engine/event_context.h"
#include "engine/event_flag_links.h"
#include "engine/event_script.h"
#include "engine/project.h"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QUndoStack>
#include <QVBoxLayout>
namespace lordly {
namespace {
class UseFlagInEventCommand final : public QUndoCommand {
  public:
    UseFlagInEventCommand(Project *project, const QString &label, QJsonObject after)
        : QUndoCommand(label), project_(project), before_(project->sceneEvents()->json()),
          after_(std::move(after)) {}
    void undo() override {
        project_->setSceneEvents(before_);
    }
    void redo() override {
        project_->setSceneEvents(after_);
    }

  private:
    Project *project_;
    QJsonObject before_, after_;
};
} // namespace

QWidget *eventFlagLinks(Project *project, int row, int flag,
                        std::function<void(const EditLocation &)> openLocation, QWidget *parent) {
    auto widget = new QWidget(parent);
    auto layout = new QHBoxLayout(widget);
    layout->setContentsMargins(0, 0, 0, 0);
    for (int state : {1, 0, 2}) {
        const bool checks = state == 2;
        auto link = new QLabel(checks ? "<a href=\"open\">Where checked…</a>"
                               : state ? "<a href=\"open\">Where set ON…</a>"
                                       : "<a href=\"open\">Where cleared…</a>");
        link->setObjectName(
            QString("flagSources%1_%2").arg(checks ? "Check" : state ? "On" : "Off").arg(flag));
        layout->addWidget(link);
        QObject::connect(link, &QLabel::linkActivated, widget, [=] {
            try {
                project->loadSceneEvents();
                project->loadScenePrograms();
                const auto writers =
                    checks ? EventFlagLinks::references(project->rom(), *project->sceneEvents(),
                                                        *project->scenePrograms(), row, flag)
                           : EventFlagLinks::writers(project->rom(), *project->sceneEvents(),
                                                     *project->scenePrograms(), row, flag,
                                                     state == 0);
                QVector<EventFlagWriter> matches;
                for (const auto &writer : writers)
                    if (checks ? writer.read : writer.state == state || writer.state < 0)
                        matches << writer;
                if (matches.size() == 1) {
                    openLocation(matches.first().location);
                    return;
                }
                QDialog dialog(widget);
                dialog.setWindowTitle(project->sceneEvents()->flagName(flag, row));
                dialog.resize(760, 430);
                auto contents = new QVBoxLayout(&dialog);
                auto title = new QLabel(checks  ? "Cutscenes and events that check this flag"
                                        : state ? "Cutscenes and events that set this flag ON"
                                                : "Cutscenes and events that clear this flag");
                contents->addWidget(title);
                auto list = new QListWidget;
                list->setObjectName("flagWriterChoices");
                list->setWordWrap(true);
                list->setTextElideMode(Qt::ElideNone);
                contents->addWidget(list, 1);
                for (const auto &writer : matches) {
                    const auto action =
                        checks ? (writer.isCutscene ? QString("Waits for flag") : QString("Checks"))
                        : writer.programReset
                            ? QString("Cleared when the event program changes")
                        : writer.state < 0 ? QString("Sets or clears")
                        : writer.state     ? QString("Sets ON")
                                           : QString("Clears OFF");
                    const auto scope = writer.isCutscene ? QString("Cutscene")
                                                         : EventScript::rowName(writer.row);
                    list->addItem(writer.title + "\n" + scope + " · " + action +
                                  (writer.detail.isEmpty() ? QString{} : "\n" + writer.detail));
                }
                if (matches.isEmpty())
                    contents->addWidget(
                        new QLabel("No matching cutscenes or events found in this flag’s scope."));
                auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
                auto jump = buttons->addButton("Open", QDialogButtonBox::AcceptRole);
                jump->setEnabled(!matches.isEmpty());
                contents->addWidget(buttons);
                if (!matches.isEmpty())
                    list->setCurrentRow(0);
                QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
                QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
                QObject::connect(list, &QListWidget::itemDoubleClicked, &dialog,
                                 [&] { dialog.accept(); });
                if (dialog.exec() == QDialog::Accepted && list->currentRow() >= 0) {
                    const auto writer = matches[list->currentRow()];
                    openLocation(writer.location);
                }
            } catch (const std::exception &e) {
                QMessageBox::warning(widget, "Flag references", QString::fromUtf8(e.what()));
            }
        });
    }
    layout->addStretch();
    return widget;
}

QWidget *eventFlagLinks(Project *project, int row, int flag, std::function<void(int, int)> open,
                        QWidget *parent) {
    auto holder = std::make_shared<QWidget *>(nullptr);
    *holder = eventFlagLinks(
        project, row, flag,
        [open, holder, parent](const EditLocation &loc) {
            if (loc.editor == "scene") {
                QWidget *root =
                    parent ? parent->window() : (*holder ? (*holder)->window() : nullptr);
                if (auto *mw = dynamic_cast<MainWindow *>(root)) {
                    mw->navigateTo(loc);
                    return;
                }
            }
            open(loc.id, loc.child);
        },
        parent);
    return *holder;
}

bool promptUseFlagInEventRow(Project *project, QUndoStack *undo, int flag, QWidget *parent,
                             std::function<void(const EditLocation &)> navigate,
                             std::function<void()> changed) {
    if (!project || flag < 0 || flag >= SceneEvents::firstCustomFlag + SceneEvents::customFlagCapacity)
        return false;
    try {
        project->loadSceneEvents();
        project->loadScenePrograms();
        project->loadCampaignMap();
        QDialog picker(parent);
        picker.setObjectName("useFlagInEventDialog");
        picker.setWindowTitle(
            QString("Use %1 in an Event Row or World Branch").arg(project->sceneEvents()->flagName(flag)));
        picker.resize(680, 480);
        auto outer = new QVBoxLayout(&picker);
        auto help = new QLabel(
            "Choose a Mission / Event Row to add an IF rule gated on this flag, or choose a World "
            "Map location to add a story branch.");
        help->setWordWrap(true);
        outer->addWidget(help);
        auto targetMode = new QComboBox;
        targetMode->setObjectName("useFlagTargetMode");
        targetMode->addItem("Mission / Scenario Event Row", 0);
        targetMode->addItem("World Map Story Branch (Location arrival)", 1);
        auto modeForm = new QFormLayout;
        modeForm->addRow("Destination kind", targetMode);
        auto requiredState = new QComboBox;
        requiredState->setObjectName("useFlagRequiredState");
        requiredState->addItem("ON", 1);
        requiredState->addItem("OFF", 0);
        modeForm->addRow("When flag is", requiredState);
        outer->addLayout(modeForm);
        auto search = new QLineEdit;
        search->setObjectName("useFlagEventSearch");
        search->setPlaceholderText("Search mission, map location, or event row…");
        search->setClearButtonEnabled(true);
        outer->addWidget(search);
        auto list = new QListWidget;
        list->setObjectName("useFlagEventList");
        list->setWordWrap(true);
        outer->addWidget(list, 1);

        EventContexts contexts(project->rom(), *project->sceneEvents());
        auto populate = [&] {
            list->clear();
            const bool worldBranch = targetMode->currentData().toInt() == 1;
            if (worldBranch) {
                for (int node = 1; node <= 40; ++node) {
                    if (!project->campaignMap()->position(node).x())
                        continue;
                    auto *item = new QListWidgetItem(
                        QString("Location %1 · %2").arg(node).arg(project->campaignMap()->name(node)),
                        list);
                    item->setData(Qt::UserRole, node);
                }
            } else {
                for (int r = 1; r < SceneEvents::rowCapacity; ++r) {
                    if (!EventAuthoring::supported(r))
                        continue;
                    try {
                        if (project->sceneEvents()->program(r).isEmpty())
                            continue;
                    } catch (const std::exception &) {
                        continue;
                    }
                    auto name = project->sceneEvents()->missionName(r);
                    if (name.isEmpty())
                        name = EventContexts::programName(r);
                    if (name.isEmpty())
                        name = EventScript::rowName(r);
                    QStringList places;
                    for (int loc : contexts.locationsForProgram(r))
                        places << project->campaignMap()->name(loc);
                    const QString suffix =
                        places.isEmpty() ? QString{} : QString(" (%1)").arg(places.join(", "));
                    auto *item =
                        new QListWidgetItem(QString("Row %1 · %2%3").arg(r).arg(name, suffix), list);
                    item->setData(Qt::UserRole, r);
                }
            }
            if (list->count() > 0)
                list->setCurrentRow(0);
        };
        auto filterList = [&] {
            const auto q = search->text().trimmed();
            int first = -1;
            for (int i = 0; i < list->count(); ++i) {
                const bool match =
                    q.isEmpty() || list->item(i)->text().contains(q, Qt::CaseInsensitive);
                list->item(i)->setHidden(!match);
                if (match && first < 0)
                    first = i;
            }
            if (!list->currentItem() || list->currentItem()->isHidden())
                list->setCurrentRow(first);
        };
        populate();
        QObject::connect(targetMode, &QComboBox::currentIndexChanged, &picker, [&] {
            populate();
            filterList();
        });
        QObject::connect(search, &QLineEdit::textChanged, &picker, filterList);
        QObject::connect(list, &QListWidget::itemDoubleClicked, &picker, &QDialog::accept);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Ok)->setText("Continue…");
        outer->addWidget(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &picker, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
        if (picker.exec() != QDialog::Accepted || !list->currentItem() ||
            list->currentItem()->isHidden())
            return false;

        const int selectedId = list->currentItem()->data(Qt::UserRole).toInt();
        const int wantedVal = requiredState->currentData().toInt();
        if (targetMode->currentData().toInt() == 1) {
            auto events = *project->sceneEvents();
            auto rules = events.flagEdits()["0"].toObject()[QString::number(selectedId)].toArray();
            QJsonObject branch{
                {"event", 4},
                {"clearFrom", 200},
                {"clearTo", 255},
                {"conditions", QJsonArray{QJsonObject{{"flag", flag}, {"value", wantedVal != 0}}}}};
            rules.prepend(branch);
            events.setWorldRules(selectedId, rules);
            if (undo)
                undo->push(new UseFlagInEventCommand(project, "Add story branch from flag",
                                                     events.json()));
            else
                project->setSceneEvents(events.json());
            if (changed)
                changed();
            const EditLocation loc{"story-branch", selectedId};
            if (navigate)
                navigate(loc);
            else if (auto *mw = dynamic_cast<MainWindow *>(parent ? parent->window() : nullptr))
                mw->navigateTo(loc);
            return true;
        }

        const int row = selectedId;
        const auto flagLabel = project->sceneEvents()->flagName(flag, row);
        QJsonObject ifNode{
            {"type", "if"},
            {"condition",
             QJsonObject{
                 {"type", "flag"}, {"flag", flag}, {"value", wantedVal}, {"comparison", 10}}},
            {"then", QJsonArray{}},
            {"else", QJsonArray{}}};
        QJsonObject draft{{"name", QString("When %1 is %2").arg(flagLabel, wantedVal ? "ON" : "OFF").left(120)},
                          {"group", 0},
                          {"target", -1},
                          {"nodes", QJsonArray{ifNode}}};
        QJsonObject flags;
        auto result = editEventTree(project, row, draft, parent, &flags);
        if (!result)
            return false;
        auto events = *project->sceneEvents();
        events.apply(flags, *project->scenePrograms());
        auto trees = events.flagEdits()[QString::number(row)].toObject()["trees"].toArray();
        trees << *result;
        events.setTrees(row, trees, *project->scenePrograms());
        const auto entries = EventAuthoring::entries(
            events.authoredBase(row), row, trees,
            events.flagEdits()[QString::number(row)].toObject()["triggers"].toObject());
        const int entry = entries.value((*result)["id"].toString(), -1);
        if (undo)
            undo->push(
                new UseFlagInEventCommand(project, "Add flag-gated event rule", events.json()));
        else
            project->setSceneEvents(events.json());
        if (changed)
            changed();
        const EditLocation loc{"story-event", row, entry};
        if (navigate)
            navigate(loc);
        else if (auto *mw = dynamic_cast<MainWindow *>(parent ? parent->window() : nullptr))
            mw->navigateTo(loc);
        return true;
    } catch (const std::exception &e) {
        QMessageBox::warning(parent, "Use flag in Event Row", QString::fromUtf8(e.what()));
        return false;
    }
}
} // namespace lordly
