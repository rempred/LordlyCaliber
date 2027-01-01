#include "app/consumable_editor.h"
#include "app/theme.h"
#include "app/consumable_tree_dialog.h"
#include "app/pending_edits.h"
#include "engine/consumable_tree.h"
#include "engine/consumable_tree_runtime.h"
#include "engine/consumable_visual.h"
#include "rebuild/compiler.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFontDatabase>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QProcess>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QSpinBox>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QTreeWidget>
#include <QtTest>
using namespace lordly;
class ConsumableTreeTests : public QObject {
    Q_OBJECT
    static bool dropEffect(QTreeWidget *tree, QTreeWidgetItem *source, QTreeWidgetItem *target) {
        std::unique_ptr<QMimeData> mime(tree->model()->mimeData({tree->indexFromItem(source)}));
        if (!mime) return false;
        tree->scrollToItem(target);
        const QPoint point = tree->visualItemRect(target).center();
        QDragEnterEvent enter(QPointF(point), Qt::MoveAction, mime.get(), Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &enter);
        if (!enter.isAccepted()) return false;
        QDragMoveEvent move(QPointF(point), Qt::MoveAction, mime.get(), Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &move);
        if (!move.isAccepted()) {
            QDragLeaveEvent leave;
            QApplication::sendEvent(tree->viewport(), &leave);
            return false;
        }
        QDropEvent drop(point, Qt::MoveAction, mime.get(), Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(tree->viewport(), &drop);
        return drop.isAccepted();
    }
    static QJsonArray example() {
        return {QJsonObject{{"type", "if"},
                            {"condition", QJsonObject{{"type", "class"}, {"value", 5}}},
                            {"then", QJsonArray{QJsonObject{
                                         {"type", "heal"}, {"minimum", 40}, {"maximum", 60}}}},
                            {"else", QJsonArray{QJsonObject{
                                         {"type", "strength"}, {"minimum", 2}, {"maximum", 3}}}}},
                QJsonObject{{"type", "fatigue"}, {"minimum", 10}, {"maximum", 10}}};
    }
  private slots:
    void initTestCase() {
        QFontDatabase::addApplicationFont("C:/Windows/Fonts/segoeui.ttf");
        qApp->setFont(QFont("Segoe UI", 10));
        applyEditorTheme(*qApp);
    }
    void retailAndValidation() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM not supplied");
        auto p = Project::fromRom(Rom::open(path));
        p.loadConsumableEffects();
        const auto before = p.manifest();
        auto e = *p.consumableEffects();
        for (int id = 1; id < 20; id++)
            if (ConsumableTree::supported(id)) {
                const auto t = e.tree(id);
                QVERIFY(!t.isEmpty());
                ConsumableTree::validate(t);
                e.setTree(id, t);
            }
        p.setConsumableEffects(e.json());
        QCOMPARE(p.manifest(), before);
        QVERIFY(!e.hasTrees());
        QCOMPARE(e.tree(6)[0].toObject()["then"].toArray()[0].toObject()["type"].toString(),
                 QString("cure"));
        QCOMPARE(e.tree(11)[0].toObject()["then"].toArray()[0].toObject()["type"].toString(),
                 QString("strength"));
        QCOMPARE(e.tree(16)[0].toObject()["then"].toArray()[0].toObject()["type"].toString(),
                 QString("dexterity"));
        QVERIFY_THROWS_EXCEPTION(Error,
                                 ConsumableTree::validate({QJsonObject{{"type", "attack"}}}));
        auto highClass = example();
        auto branch = highClass[0].toObject();
        branch["condition"] = QJsonObject{{"type", "class"}, {"value", 255}};
        highClass[0] = branch;
        ConsumableTree::validate(highClass);
        branch["condition"] = QJsonObject{{"type", "class"}, {"value", 256}};
        highClass[0] = branch;
        QVERIFY_THROWS_EXCEPTION(Error, ConsumableTree::validate(highClass));
        e.setTree(1, example());
        p.setConsumableEffects(e.json());
        const auto changed = p.manifest();
        auto restored = Project::fromRom(p.rom());
        restored.applyManifest(changed);
        restored.loadConsumableEffects();
        QCOMPARE(restored.consumableEffects()->json(), e.json());
    }
    void editorUndo() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM not supplied");
        auto p = Project::fromRom(Rom::open(path));
        p.loadConsumableEffects();
        QUndoStack undo;
        ConsumableEditor editor(&p, &undo, [] {});
        editor.resize(680, 740);
        editor.selectConsumable(1);
        editor.show();
        const auto before = p.manifest();
        auto tree = editor.findChild<QTreeWidget *>("consumableTreeOverview");
        QVERIFY(tree);
        QCOMPARE(tree->currentItem(), tree->topLevelItem(0)->child(0)->child(0)->child(0));
        QCOMPARE(QApplication::activeModalWidget(), nullptr);
        editor.findChild<QSpinBox *>("itemEffectMinimum")->setValue(250);
        editor.grab().save(QCoreApplication::applicationDirPath() + "/consumable-tree-dialog.png");
        QVERIFY(p.consumableEffects()->hasTrees());
        const auto changed = p.manifest();
        undo.undo();
        QCOMPARE(p.manifest(), before);
        undo.redo();
        QCOMPARE(p.manifest(), changed);
    }
    void assignEffectAndAnimation() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM not supplied");
        auto p = Project::fromRom(Rom::open(path));
        p.loadConsumableEffects();
        QUndoStack undo;
        ConsumableEditor editor(&p,&undo,[]{});
        editor.selectConsumable(1);
        const auto before=p.manifest();
        auto assign=editor.findChild<QPushButton *>("assignConsumableUse");
        auto choose=[&](QString type,int animation,int amount,bool save) {
            QTimer::singleShot(0,&editor,[&,type,animation,amount,save] {
                auto dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if (!dialog) return;
                auto effect=dialog->findChild<QComboBox *>("assignmentEffect");
                auto visual=dialog->findChild<QComboBox *>("assignmentAnimation");
                if (!type.isEmpty()) effect->setCurrentIndex(effect->findData(type));
                auto value=dialog->findChild<QSpinBox *>("assignmentAmount");
                value->setValue(amount);
                visual->setCurrentIndex(animation);
                const auto capture = qEnvironmentVariable("LORDLY_CONSUMABLE_UI_CAPTURE");
                if (!capture.isEmpty() && type == "heal" && amount == 37) {
                    dialog->adjustSize();
                    dialog->grab().save(capture);
                }
                dialog->findChild<QDialogButtonBox *>()->button(save ? QDialogButtonBox::Save : QDialogButtonBox::Cancel)->click();
            });
            assign->click();
        };
        choose("revive",2,250,false);
        QCOMPARE(p.manifest(),before);
        choose("revive",2,250,true);
        QCOMPARE(undo.count(),1);
        QVERIFY(p.consumableEffects()->tree(1).size()==1);
        QCOMPARE(p.consumableEffects()->tree(1).first().toObject()["minimum"].toInt(),250);
        QCOMPARE(p.consumableEffects()->tree(1).first().toObject()["type"].toString(),QString("revive"));
        const auto pink=ConsumableVisual::retail(p.rom(),6);
        QCOMPARE(ConsumableVisual::fromJson(p.consumableEffects()->visuals()["1"].toObject()).palette,pink.palette);
        QCOMPARE(p.textBanks()["consumables"].text(1), QString("Revive with 250 HP.\nRemove petrification."));
        const auto paired=p.manifest();
        undo.undo();QCOMPARE(p.manifest(),before);
        undo.redo();QCOMPARE(p.manifest(),paired);
        choose({},1,0,true);
        QVERIFY(!p.consumableEffects()->visuals().contains("1"));
        QCOMPARE(p.consumableEffects()->tree(1).first().toObject()["minimum"].toInt(),250);
        undo.undo();
        choose("heal",0,37,true);
        QCOMPARE(p.consumableEffects()->tree(1).first().toObject()["minimum"].toInt(),37);
        QCOMPARE(ConsumableVisual::fromJson(p.consumableEffects()->visuals()["1"].toObject()).palette,pink.palette);
        QCOMPARE(p.textBanks()["consumables"].text(1), QString("Restore 37 HP."));
        editor.selectConsumable(4);
        choose("maxHp",0,100,true);
        QCOMPARE(p.textBanks()["consumables"].text(4), QString("Raise maximum HP by 100."));
        if (const auto folder=qEnvironmentVariable("LORDLY_CONSUMABLE_UI_PROJECT");!folder.isEmpty()) p.saveFolder(folder);
        const auto fruitAssignment=p.manifest();
        editor.findChild<QPushButton *>("restoreConsumableTree")->click();
        QVERIFY(!p.consumableEffects()->trees().contains("4"));
        QCOMPARE(p.textBanks()["consumables"].entries[4].bytes,p.textBanks()["consumables"].entries[4].original);
        undo.undo();
        QCOMPARE(p.manifest(),fruitAssignment);
        p.setText("consumables",4,"The captain's secret.");
        choose("heal",0,55,true);
        QCOMPARE(p.textBanks()["consumables"].text(4), QString("The captain's secret."));
        choose({},2,0,true);
        QCOMPARE(p.textBanks()["consumables"].text(4), QString("The captain's secret."));
        editor.selectConsumable(20);
        QVERIFY(!assign->isHidden());
        choose({},3,0,true);
        QCOMPARE(p.consumableEffects()->visuals()["20"],p.consumableEffects()->visuals()["1"]);
        QVERIFY(!p.consumableEffects()->trees().contains("20"));
        editor.selectConsumable(39);
        QVERIFY(assign->isHidden());
    }
    void editOnlyClickedBranch() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM not supplied");
        auto project = Project::fromRom(Rom::open(path));
        project.loadConsumableEffects();
        auto effects = *project.consumableEffects();
        const auto heal = QJsonObject{{"type", "heal"}, {"minimum", 50}, {"maximum", 50}};
        const auto branch =
            QJsonObject{{"type", "if"},
                        {"condition", QJsonObject{{"type", "hpPercent"}, {"value", 50}}},
                        {"then", QJsonArray{heal}},
                        {"else", QJsonArray{heal}}};
        effects.setTree(3, {branch});
        project.setConsumableEffects(effects.json());
        const auto before = project.manifest();
        QUndoStack undo;
        ConsumableEditor editor(&project, &undo, [] {});
        editor.resize(680, 760);
        editor.selectConsumable(3);
        editor.show();
        auto overview = editor.findChild<QTreeWidget *>("consumableTreeOverview");
        auto second = overview->topLevelItem(0)->child(0)->child(1)->child(0);
        overview->scrollToItem(second);
        QVERIFY(!overview->visualItemRect(second).isEmpty());
        QTest::mouseClick(overview->viewport(), Qt::LeftButton, Qt::NoModifier,
                          overview->visualItemRect(second).center());
        QCOMPARE(QApplication::activeModalWidget(), nullptr);
        QCOMPARE(overview->currentItem(), second);
        editor.findChild<QCheckBox *>("itemEffectRandomRange")->setChecked(true);
        editor.findChild<QSpinBox *>("itemEffectMinimum")->setValue(10);
        editor.findChild<QSpinBox *>("itemEffectMaximum")->setValue(25);
        const auto edited = project.consumableEffects()->tree(3).at(0).toObject();
        QCOMPARE(edited["then"].toArray(), QJsonArray{heal});
        QCOMPARE(edited["condition"], branch["condition"]);
        const auto other = edited["else"].toArray().at(0).toObject();
        QCOMPARE(other["minimum"].toInt(), 10);
        QCOMPARE(other["maximum"].toInt(), 25);
        const auto after = project.manifest();
        undo.undo();
        QCOMPARE(project.manifest(), before);
        undo.redo();
        auto reopened = Project::fromRom(project.rom());
        reopened.applyManifest(project.manifest());
        QCOMPARE(reopened.manifest(), after);
    }
    void effectAndConditionLabels() {
        const auto cases = QMap<QString, QPair<QString, QString>>{
            {"luck", {"Change luck by -3 to 2", "IF Luck is at least 65"}},
            {"alignment", {"Change alignment by -3 to 2", "IF Alignment is at least 65"}},
            {"fatigue", {"Reduce fatigue by 3 to 5", "IF Fatigue is at least 65"}}};
        for (auto it = cases.begin(); it != cases.end(); ++it) {
            const bool fatigue = it.key() == "fatigue";
            const QJsonObject effect{{"type", it.key()}, {"minimum", fatigue ? 3 : -3},
                                     {"maximum", fatigue ? 5 : 2}};
            const QJsonObject branch{{"type", "if"},
                                     {"condition", QJsonObject{{"type", it.key()}, {"value", 65}}},
                                     {"then", QJsonArray{effect}}, {"else", QJsonArray{}}};
            QCOMPARE(ConsumableTree::label(branch), it.value().second);
            QCOMPARE(ConsumableTree::label(effect), it.value().first);
        }
    }
    void isolatedDraftAndStep() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadConsumableEffects();
        project.loadTexts();
        QUndoStack undo;
        ConsumableEditor editor(&project, &undo, [] {});
        editor.selectConsumable(1);
        editor.setAdvancedVisible(true);
        editor.show();
        const auto before = project.manifest();
        const auto models = project.consumableEffects()->models();
        auto amount = editor.findChild<QSpinBox *>("effectMinimum");
        amount->setValue(123);
        for (auto name : {"editConsumableVisual", "assignConsumableUse"}) {
            bool opened = false;
            QTimer::singleShot(0, &editor, [&] {
                if (auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
                    opened = true;
                    dialog->reject();
                }
            });
            editor.findChild<QPushButton *>(name)->click();
            QVERIFY(opened);
            QCOMPARE(undo.index(), 0);
            QCOMPARE(project.manifest(), before);
            QCOMPARE(pendingEdits(&editor).size(), 1);
            QCOMPARE(amount->value(), 123);
        }
        auto kind = editor.findChild<QComboBox *>("itemEffectKind");
        kind->setCurrentIndex(kind->findData("fatigue"));
        emit kind->activated(kind->currentIndex());
        editor.findChild<QSpinBox *>("itemEffectMinimum")->setValue(17);
        const auto effect = project.consumableEffects()->tree(1).first().toObject()["then"]
                                .toArray().first().toObject();
        QCOMPARE(effect["type"].toString(), "fatigue");
        QCOMPARE(effect["minimum"].toInt(), 17);
        QCOMPARE(project.consumableEffects()->models(), models);
        editor.selectConsumable(2);
        amount->setValue(142);
        editor.selectConsumable(1);
        QCOMPARE(amount->value(), 123);
        QCOMPARE(pendingEdits(&editor).size(), 2);
        editor.findChild<QPushButton *>("effectDiscard")->click();
        QCOMPARE(pendingEdits(&editor).size(), 1);
        editor.selectConsumable(2);
        QCOMPARE(amount->value(), 142);
    }
    void addAtSelectedBranch() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM not supplied");
        auto project = Project::fromRom(Rom::open(path));
        project.loadConsumableEffects();
        const auto original = project.consumableEffects()->tree(19)[0].toObject();
        const auto luck = original["then"].toArray()[0].toObject();
        QUndoStack undo;
        ConsumableEditor editor(&project, &undo, [] {});
        editor.resize(680, 760);
        editor.selectConsumable(19);
        editor.show();
        auto tree = editor.findChild<QTreeWidget *>("consumableTreeOverview");
        auto add = editor.findChild<QPushButton *>("itemAddEffect");
        auto addIf = editor.findChild<QPushButton *>("itemAddIf");
        auto amount = editor.findChild<QSpinBox *>("itemEffectMinimum");
        auto hint = editor.findChild<QLabel *>("consumableInsertionHint");
        const auto displayed = tree->topLevelItem(0)->child(0)->child(0)->child(0)->text(0);
        QVERIFY(displayed.startsWith("Change luck by "));
        QCOMPARE(tree->itemWidget(tree->topLevelItem(0), 1), nullptr);
        QVERIFY(tree->itemWidget(tree->topLevelItem(0)->child(0)->child(0), 1) == nullptr);
        QVERIFY(tree->itemWidget(tree->topLevelItem(0)->child(0)->child(1), 1) == nullptr);
        tree->setCurrentItem(tree->topLevelItem(0)->child(0));
        QCOMPARE(add->text(), QString("+ Add Effect"));
        QCOMPARE(addIf->text(), QString("+ Add IF / ELSE"));
        QVERIFY(hint->text().contains("THEN"));
        add->click();
        amount->setValue(33);
        tree->setCurrentItem(tree->topLevelItem(0)->child(0)->child(0)->child(0));
        QCOMPARE(add->text(), QString("+ Add Effect"));
        add->click();
        amount->setValue(17);
        tree->setCurrentItem(tree->topLevelItem(0)->child(0)->child(0));
        QCOMPARE(addIf->text(), QString("+ Add IF / ELSE"));
        tree->setFocus();
        QCoreApplication::processEvents();
        QTest::keyClick(tree, Qt::Key_Insert, Qt::ShiftModifier);
        add->click();
        amount->setValue(45);
        tree->setCurrentItem(tree->topLevelItem(0)->child(0)->child(0)->child(3)->child(1));
        QCOMPARE(add->text(), QString("+ Add Effect"));
        QVERIFY(hint->text().contains("ELSE"));
        add->click();
        amount->setValue(60);
        tree->setCurrentItem(tree->topLevelItem(0));
        QCOMPARE(add->text(), QString("+ Add Effect"));
        QVERIFY(hint->text().contains("THEN"));
        add->click();
        amount->setValue(8);
        const auto result = project.consumableEffects()->tree(19);
        QCOMPARE(result.size(), 1);
        const auto condition = result[0].toObject();
        QCOMPARE(condition["condition"], original["condition"]);
        QCOMPARE(condition["else"], original["else"]);
        const auto then = condition["then"].toArray();
        QCOMPARE(then.size(), 5);
        QCOMPARE(then[0].toObject(), luck);
        QCOMPARE(then[1].toObject()["minimum"].toInt(), 17);
        QCOMPARE(then[2].toObject()["minimum"].toInt(), 33);
        const auto nested = then[3].toObject();
        QCOMPARE(nested["then"].toArray().at(0).toObject()["minimum"].toInt(), 45);
        QCOMPARE(nested["else"].toArray().at(0).toObject()["minimum"].toInt(), 60);
        QCOMPARE(then[4].toObject()["minimum"].toInt(), 8);
        while (undo.canUndo())
            undo.undo();
        QCOMPARE(project.consumableEffects()->tree(19), QJsonArray{original});
        while (undo.canRedo())
            undo.redo();
        auto reopened = Project::fromRom(project.rom());
        reopened.applyManifest(project.manifest());
        QCOMPARE(reopened.consumableEffects()->tree(19), result);
    }
    void wrapStepInCondition() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM not supplied");
        auto project = Project::fromRom(Rom::open(path));
        project.loadConsumableEffects();
        auto effects = *project.consumableEffects();
        const auto heal = QJsonObject{{"type", "heal"}, {"minimum", 120}, {"maximum", 120}};
        effects.setTree(2, {heal});
        project.setConsumableEffects(effects.json());
        QUndoStack undo;
        ConsumableEditor editor(&project, &undo, [] {});
        editor.resize(680, 760);
        editor.selectConsumable(2);
        editor.show();
        auto tree = editor.findChild<QTreeWidget *>("consumableTreeOverview");
        auto wrap = editor.findChild<QPushButton *>("itemWrapIf");
        auto unwrap = editor.findChild<QPushButton *>("itemUnwrapIf");
        auto kind = editor.findChild<QComboBox *>("itemEffectKind");
        auto threshold = editor.findChild<QSpinBox *>("itemEffectValue");
        auto invert = editor.findChild<QCheckBox *>("itemEffectInvert");
        QCOMPARE(tree->currentItem(), tree->topLevelItem(0)->child(0));
        QVERIFY(wrap->isEnabled() && !unwrap->isEnabled());
        wrap->click();
        QCOMPARE(tree->currentItem(), tree->topLevelItem(0)->child(0));
        QVERIFY(unwrap->isEnabled());
        kind->setCurrentIndex(kind->findData("hpPercent"));
        emit kind->activated(kind->currentIndex());
        threshold->setValue(40);
        invert->setChecked(true);
        const auto wrapped = project.consumableEffects()->tree(2);
        QCOMPARE(wrapped.size(), 1);
        const auto cond = wrapped[0].toObject()["condition"].toObject();
        QCOMPARE(cond["type"].toString(), QString("hpPercent"));
        QCOMPARE(cond["value"].toInt(), 40);
        QCOMPARE(cond["not"].toBool(), true);
        QCOMPARE(wrapped[0].toObject()["then"].toArray(), QJsonArray{heal});
        QTimer::singleShot(0, &editor, [] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            for (auto button : dialog->findChildren<QPushButton *>())
                if (button->text() == "Keep THEN") {
                    button->click();
                    return;
                }
            dialog->reject();
        });
        unwrap->click();
        QCOMPARE(project.consumableEffects()->tree(2), QJsonArray{heal});
        undo.undo();
        QCOMPARE(project.consumableEffects()->tree(2), wrapped);
    }
    void dragExistingEffectAcrossBranches() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM not supplied");
        auto project = Project::fromRom(Rom::open(path));
        project.loadConsumableEffects();
        const QJsonObject heal{{"type","heal"}, {"minimum",12}, {"maximum",37}, {"percent",true}};
        const auto strength = ConsumableTree::action("strength");
        const QJsonObject nested{{"type","if"}, {"condition",ConsumableTree::condition("alive")},
                                 {"then",QJsonArray{strength}}, {"else",QJsonArray{}}};
        const QJsonObject outer{{"type","if"}, {"condition",ConsumableTree::condition("ordinary")},
                                {"then",QJsonArray{nested}}, {"else",QJsonArray{}}};
        const QJsonArray initial{heal,outer};
        auto effects = *project.consumableEffects();
        effects.setTree(19, initial);
        project.setConsumableEffects(effects.json());
        QUndoStack undo;
        ConsumableEditor editor(&project, &undo, [] {});
        editor.resize(690, 820);
        editor.selectConsumable(19);
        editor.show();
        auto tree = editor.findChild<QTreeWidget *>("consumableTreeOverview");
        auto when = tree->topLevelItem(0);
        auto origin = when->child(0);
        auto nestedRow = when->child(1)->child(0)->child(0);
        QVERIFY(!dropEffect(tree, nestedRow, when));
        QVERIFY(!dropEffect(tree, origin, nestedRow->child(0)->child(0)));
        QCOMPARE(undo.count(), 0);
        const auto identity = origin->data(0, ConsumableIdentityRole);
        QVERIFY(identity.isValid());
        QVERIFY(dropEffect(tree, origin, nestedRow->child(1)));
        QCOMPARE(tree->currentItem()->data(0, ConsumableIdentityRole), identity);
        QCOMPARE(tree->currentItem()->data(0, Qt::UserRole).value<QList<int>>(),
                 (QList<int>{0, 0, 0, 1, 0}));
        auto withEffect = [&](bool inElse) {
            auto inner = nested;
            inner[inElse ? "else" : "then"] = inElse ? QJsonArray{heal} : QJsonArray{strength, heal};
            auto condition = outer;
            condition["then"] = QJsonArray{inner};
            return QJsonArray{condition};
        };
        QCOMPARE(project.consumableEffects()->tree(19), withEffect(true));
        QCOMPARE(undo.count(), 1);
        undo.undo();
        QCOMPARE(project.consumableEffects()->tree(19), initial);
        tree->setCurrentItem(tree->topLevelItem(0)->child(0));
        const auto buttonId = tree->currentItem()->data(0, ConsumableIdentityRole);
        auto destination = editor.findChild<QComboBox *>("itemMoveDestination");
        destination->setCurrentIndex(destination->findText("IF 2 THEN / IF 1 ELSE"));
        QVERIFY(destination->currentIndex() >= 0);
        editor.findChild<QPushButton *>("itemMoveToBranch")->click();
        QCOMPARE(tree->currentItem()->data(0, ConsumableIdentityRole), buttonId);
        QCOMPARE(project.consumableEffects()->tree(19), withEffect(true));
        auto inner = tree->topLevelItem(0)->child(0)->child(0)->child(0);
        QCOMPARE(tree->currentItem(), inner->child(1)->child(0));
        auto effect = inner->child(1)->child(0);
        QVERIFY(dropEffect(tree, effect, inner->child(0)));
        QCOMPARE(project.consumableEffects()->tree(19), withEffect(false));
        undo.undo();
        QCOMPARE(project.consumableEffects()->tree(19), withEffect(true));
        undo.redo();
        auto reopened = Project::fromRom(project.rom());
        reopened.applyManifest(project.manifest());
        QCOMPARE(reopened.consumableEffects()->tree(19), withEffect(false));
        when = tree->topLevelItem(0);
        nestedRow = when->child(0)->child(0)->child(0);
        QVERIFY(!dropEffect(tree, nestedRow->child(0)->child(1), when));
        QCOMPARE(project.consumableEffects()->tree(19), withEffect(false));
        // The moved effect carries this item’s draft. Its ROM value remains pending.
        editor.selectConsumable(1);
        editor.setAdvancedVisible(true);
        editor.findChild<QSpinBox *>("effectMinimum")->setValue(123);
        auto condition = tree->topLevelItem(0)->child(0);
        QVERIFY(dropEffect(tree, condition->child(0)->child(0), condition->child(1)));
        const auto moved = project.consumableEffects()->tree(1).at(0).toObject();
        QVERIFY(moved["then"].toArray().isEmpty());
        QCOMPARE(moved["else"].toArray().size(), 1);
        QCOMPARE(moved["else"].toArray().at(0).toObject()["minimum"].toInt(), 123);
        QCOMPARE(moved["else"].toArray().at(0).toObject()["maximum"].toInt(), 123);
    }
    void unwrapBranches() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("Private ROM required");
        auto project = Project::fromRom(Rom::open(path));
        project.loadConsumableEffects();
        const QJsonArray yes{ConsumableTree::action("strength")};
        const QJsonArray no{QJsonObject{{"type", "if"}, {"condition", ConsumableTree::condition("dead")},
                                        {"then", QJsonArray{ConsumableTree::action("revive")}},
                                        {"else", QJsonArray{}}}};
        const QJsonArray original{QJsonObject{{"type", "if"}, {"condition", ConsumableTree::condition("alive")},
                                              {"then", yes}, {"else", no}}};
        auto effects = *project.consumableEffects();
        effects.setTree(2, original);
        project.setConsumableEffects(effects.json());
        QUndoStack undo;
        ConsumableEditor editor(&project, &undo, [] {});
        editor.selectConsumable(2);
        editor.show();
        auto tree = editor.findChild<QTreeWidget *>("consumableTreeOverview");
        for (const QString choice : {"Cancel", "Keep THEN", "Keep ELSE", "Remove both"}) {
            tree->setCurrentItem(tree->topLevelItem(0)->child(0));
            bool clicked = false;
            QString preview;
            QTimer::singleShot(0, &editor, [&] {
                auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                preview = dialog->findChild<QLabel *>("consumableUnwrapPreview")->text();
                for (auto button : dialog->findChildren<QPushButton *>())
                    if (button->text().remove('&') == choice) {
                        clicked = true;
                        button->click();
                        return;
                    }
                dialog->reject();
            });
            editor.findChild<QPushButton *>("itemUnwrapIf")->click();
            QVERIFY(clicked);
            QVERIFY(preview.contains("Keep THEN removes 3") && preview.contains("Keep ELSE removes 2")
                    && preview.contains("Remove both removes 4"));
            QCOMPARE(project.consumableEffects()->tree(2),
                     choice == "Cancel" ? original : choice == "Keep THEN" ? yes
                     : choice == "Keep ELSE" ? no : QJsonArray{});
            if (choice != "Cancel")
                undo.undo();
            QCOMPARE(project.consumableEffects()->tree(2), original);
        }
    }
    void visualConversion() {
        QImage input(64, 32, QImage::Format_RGBA8888);
        input.fill(Qt::red);
        const auto fit = ConsumableVisual::fit(input, false);
        QCOMPARE(fit.size(), QSize(32, 32));
        QCOMPARE(fit.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(fit.pixelColor(0, 8), QColor(Qt::red));
        QCOMPARE(fit.pixelColor(31, 23), QColor(Qt::red));
        QCOMPARE(fit.pixelColor(0, 24).alpha(), 0);
        QVector<QImage> frames;
        for (int n = 0; n < 4; n++) {
            auto image = input;
            image.fill(n % 2 ? Qt::blue : Qt::red);
            frames << image;
        }
        const auto visual = ConsumableVisual::fromImages("Independent effect", frames, false);
        QCOMPARE(visual.pixels.size(), 2048);
        QCOMPARE(visual.palette.size(), 32);
        QCOMPARE(visual.frame(0).pixelColor(16, 16), QColor(Qt::red));
        QCOMPARE(visual.frame(1).pixelColor(16, 16), QColor(Qt::blue));
        QCOMPARE(ConsumableVisual::fromJson(visual.json()).json(), visual.json());
        auto bad = visual.json();
        bad["pixels"] = "AAAA";
        QVERIFY_THROWS_EXCEPTION(Error, ConsumableVisual::fromJson(bad));
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM not supplied");
        auto p = Project::fromRom(Rom::open(path));
        p.loadConsumableEffects();
        auto e = *p.consumableEffects();
        e.setVisual(2, visual.json());
        e.setVisual(3, visual.json());
        auto renamed = visual;
        renamed.name = "Changed copy";
        e.setVisual(3, renamed.json());
        QCOMPARE(e.visuals()["2"].toObject(), visual.json());
        p.setConsumableEffects(e.json());
        auto reopened = Project::fromRom(p.rom());
        reopened.applyManifest(p.manifest());
        reopened.loadConsumableEffects();
        QCOMPARE(reopened.consumableEffects()->json(), e.json());
        auto old = e.json();
        old["version"] = 2;
        QVERIFY_THROWS_EXCEPTION(Error, e.apply(old));
    }
    void visualEditorUndo() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty())
            QSKIP("Private ROM not supplied");
        auto p = Project::fromRom(Rom::open(path));
        p.loadConsumableEffects();
        QUndoStack undo;
        ConsumableEditor editor(&p, &undo, [] {});
        editor.selectConsumable(2);
        const auto before = p.manifest();
        auto open = editor.findChild<QPushButton *>("editConsumableVisual");
        QVERIFY(open);
        QTimer::singleShot(0, [&] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        });
        open->click();
        QCOMPARE(p.manifest(), before);
        QTimer::singleShot(0, [&] {
            auto d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(d);
            auto pick = [&] {
                QTimer::singleShot(0, [&] {
                    auto picker = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    QVERIFY(picker);
                    QVERIFY(picker->findChild<QListWidget *>("effectLibrarySources")->isVisible());
                    QTimer::singleShot(0, [&] {
                        auto rom = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                        QVERIFY(rom);
                        QCOMPARE(rom->objectName(), QString("romArtImport"));
                        rom->findChild<QTabWidget *>()->setCurrentIndex(1);
                        rom->findChild<QComboBox *>("romArtCategory")->setCurrentIndex(1);
                        rom->findChild<QListWidget *>("romArtList")->setCurrentRow(0);
                        rom->findChild<QPushButton *>("romArtImportSelected")->click();
                    });
                    picker->findChild<QPushButton *>("itemUseOtherRomArt")->click();
                });
            };
            pick();
            auto frames = d->findChild<QListWidget *>("itemVisualFrames");
            auto pixels = [frames](int row) {
                return frames->item(row)->icon().pixmap(96, 96).toImage();
            };
            QList<QImage> originals;
            for (int n = 0; n < 4; ++n)
                originals << pixels(n);
            auto cleanup = qScopeGuard([d] { d->reject(); });
            d->findChild<QPushButton *>("itemVisualReplaceFrame")->click();
            QVERIFY(pixels(0) != originals[0]);
            for (int n = 0; n < 4; ++n)
                QCOMPARE(frames->item(n)->text().contains("changed"), pixels(n) != originals[n]);
            auto revert = d->findChild<QPushButton *>("itemVisualUndoFrame");
            QVERIFY(revert->isEnabled());
            revert->click();
            for (int n = 0; n < 4; ++n) {
                QCOMPARE(pixels(n), originals[n]);
                QVERIFY(!frames->item(n)->text().contains("changed"));
            }
            QCOMPARE(d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->text(),
                     "Apply animation");
            cleanup.dismiss();
            pick();
            d->findChild<QPushButton *>("itemVisualImportSequence")->click();
            QCOMPARE(p.manifest(), before);
            d->findChild<QLineEdit *>("itemVisualName")->setText("Imported item artwork");
            d->grab().save(QCoreApplication::applicationDirPath() +
                           "/consumable-visual-dialog.png");
            d->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Ok)->click();
        });
        open->click();
        QVERIFY(p.consumableEffects()->hasVisuals());
        QVERIFY(!p.consumableEffects()->hasTrees());
        const auto changed = p.manifest();
        undo.undo();
        QCOMPARE(p.manifest(), before);
        undo.redo();
        QCOMPARE(p.manifest(), changed);
        editor.findChild<QPushButton *>("restoreConsumableVisual")->click();
        QCOMPARE(p.manifest(), before);
    }
    void exportAndInstructions_data() {
        QTest::addColumn<bool>("expanded");
        QTest::addColumn<bool>("authoredTrees");
        QTest::newRow("ordinary") << false << true;
        QTest::newRow("expanded-armies") << true << true;
        QTest::newRow("visual-only") << false << false;
    }
    void exportAndInstructions() {
        QFETCH(bool, expanded);
        QFETCH(bool, authoredTrees);
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM"),
                   tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
        if (path.isEmpty() || tools.isEmpty())
            QSKIP("Private ROM/toolchain not supplied");
        try {
        auto p = Project::fromRom(Rom::open(path));
        p.loadConsumableEffects();
        auto e = *p.consumableEffects();
        e.setTree(1, example());
        e.setTree(7, {QJsonObject{
                          {"type", "revive"}, {"minimum", 50}, {"maximum", 50}, {"percent", true}},
                      QJsonObject{{"type", "heal"}, {"minimum", 25}, {"maximum", 25}}});
        p.setConsumableEffects(e.json());
        e.setTree(3, {QJsonObject{{"type", "heal"}, {"minimum", 90}, {"maximum", 90}},
                      QJsonObject{{"type", "fatigue"}, {"minimum", 5}, {"maximum", 5}}});
        e.setTree(10,{QJsonObject{{"type","heal"},{"minimum",37},{"maximum",37}}});
        e.setTree(4,{QJsonObject{{"type","revive"},{"minimum",250},{"maximum",250}}});
        e.setTree(5,{QJsonObject{{"type","revive"},{"minimum",25},{"maximum",25},{"percent",true}}});
        e.setTree(9,{QJsonObject{{"type","heal"},{"minimum",1},{"maximum",1},{"percent",true}}});
        p.setConsumableEffects(e.json());
        if (!authoredTrees)
            for (const int id : {1, 3, 4, 5, 7, 9, 10})
                e.restoreTree(id);
        QImage art(64, 32, QImage::Format_RGBA8888);
        art.fill(Qt::red);
        e.setVisual(
            2, ConsumableVisual::fromImages("Red item effect", {art, art, art, art}, false).json());
        art.fill(Qt::blue);
        e.setVisual(
            3,
            ConsumableVisual::fromImages("Blue item effect", {art, art, art, art}, false).json());
        p.setConsumableEffects(e.json());
        if (expanded) {
            p.loadScenarios();
            auto scenarios = *p.scenarios();
            while (scenarios.scenario(1).squads.size() < 30)
                scenarios.addSquad(1, 0, p.classData());
            p.setScenarios(scenarios.json());
            QVERIFY(p.expandedArmies());
        }
        QTemporaryDir work;
        QVERIFY(work.isValid());
        const auto built = rebuild(p, tools, work.path());
        auto reopened = Project::fromRom(Rom::fromBytes(built.image));
        reopened.loadConsumableEffects();
        QCOMPARE(reopened.consumableEffects()->json(), p.consumableEffects()->json());
        const auto placement = ConsumableTreePlacement::read(reopened.rom());
        QVERIFY(placement.has_value());
        QCOMPARE(placement->version, 3U);
        QCOMPARE(placement->jsonOffsetInTail, 2176U + 2 * 2080U);
        QCOMPARE(u32(placement->data, 8), 0U);
        auto corrupt = built.image;
        corrupt[placement->romTailOffset] = char(u8(corrupt, placement->romTailOffset) ^ 1);
        QVERIFY_THROWS_EXCEPTION(Error, ConsumableTreePlacement::read(Rom::fromBytes(corrupt)));
        if (authoredTrees) {
            auto bad = *placement;
            bad.data[u32(bad.data, 36) - bad.address] ^= 1;
            corrupt = built.image;
            corrupt.replace(bad.offset, bad.size, bad.data);
            corrupt.replace(bad.descriptorOffset, bad.descriptorSize, bad.descriptor());
            QVERIFY_THROWS_EXCEPTION(Error, ConsumableTreePlacement::read(Rom::fromBytes(corrupt)));
        }
        auto target = qEnvironmentVariable("LORDLY_TREE_TEST_OUTPUT", work.filePath("tree.z64"));
        if (expanded || !authoredTrees)
            target = QFileInfo(target).absoluteDir().filePath(
                QString(expanded ? "expanded/" : "visual-only/") + QFileInfo(target).fileName());
        QDir().mkpath(QFileInfo(target).absolutePath());
        QFile f(target);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(built.image);
        f.close();
        if (built.linkedLayout) {
            QFile lf(target + ".layout.json");
            QVERIFY(lf.open(QIODevice::WriteOnly));
            lf.write(QJsonDocument(built.linkedLayout->toJson()).toJson(QJsonDocument::Compact));
            lf.close();
        }
        QJsonObject retailPrograms;
        const auto retailEffects = ConsumableEffects::load(p.rom());
        for (int id = 1; id < 20; id++)
            if (ConsumableTree::supported(id))
                retailPrograms[QString::number(id)] =
                    QString::fromLatin1(ConsumableTree::compile(retailEffects.tree(id)).toHex());
        QFile programs(work.filePath("retail-programs.json"));
        QVERIFY(programs.open(QIODevice::WriteOnly));
        programs.write(QJsonDocument(retailPrograms).toJson());
        programs.close();
        if (authoredTrees) {
            QProcess node;
            node.setProgram("node");
            node.setArguments({QString(LORDLY_SOURCE_DIR) + "/tests/consumable-tree-mips.cjs",
                               target, programs.fileName()});
            node.start();
            QVERIFY(node.waitForFinished(120000));
            QVERIFY2(node.exitCode() == 0,
                     qPrintable(QString::fromUtf8(node.readAllStandardError()) +
                                QString::fromUtf8(node.readAllStandardOutput())));
        }
        QFile visualFixture(work.filePath("visual-fixture.json"));
        QVERIFY(visualFixture.open(QIODevice::WriteOnly));
        visualFixture.write(
            QJsonDocument(
                QJsonObject{{"pixels",
                             QString::fromLatin1(ConsumableVisual::retailPixels(p.rom()).toHex())},
                            {"palettes", QString::fromLatin1(
                                             ConsumableVisual::retailPalettes(p.rom()).toHex())}})
                .toJson());
        visualFixture.close();
        QProcess node;
        node.setProgram("node");
        node.setArguments({QString(LORDLY_SOURCE_DIR) + "/tests/consumable-visual-mips.cjs", target,
                           visualFixture.fileName()});
        node.start();
        QVERIFY(node.waitForFinished(120000));
        QVERIFY2(node.exitCode() == 0, qPrintable(QString::fromUtf8(node.readAllStandardError()) +
                                                  QString::fromUtf8(node.readAllStandardOutput())));
        const auto second = rebuild(reopened, tools, work.filePath("again"));
        QCOMPARE(second.image, built.image);
        } catch (const std::exception &ex) { QFAIL(ex.what()); }
    }
    void newEffectsConditionsAndPreview() {
        QCOMPARE(ConsumableTree::amountRange("alignment", false), qMakePair(-100, 100));
        QCOMPARE(ConsumableTree::amountRange("luck", false), qMakePair(-100, 100));
        QCOMPARE(ConsumableTree::amountRange("heal", false), qMakePair(-999, 999));
        QCOMPARE(ConsumableTree::amountRange("fatigue", false), qMakePair(-100, 100));

        // Verify all 18 new effects validate and compile cleanly.
        const QStringList newEffects{
            "fullRestore", "drainHp", "addFatigue", "grantXp", "levelDown",
            "setElement", "changeClass", "allStats", "setAlignment", "setLuck",
            "changeGoth", "changeChaos", "setStoryFlag", "grantItem",
            "recruitSoldiers", "refillSoldiers", "changeUnity", "changeTime",
        };
        for (const auto &ef : newEffects) {
            const auto node = ConsumableTree::action(ef);
            const auto bytes = ConsumableTree::compile({node});
            QVERIFY2(bytes.size() == 32, qPrintable(ef));
            QVERIFY2(!ConsumableTree::label(node).isEmpty(), qPrintable(ef));
        }
        // Verify all 9 new IF conditions validate and compile cleanly.
        const QStringList newConds{
            "randomChance", "level", "element", "gender", "leader",
            "undead", "storyFlag", "chaosFrame", "isNight",
        };
        for (const auto &ct : newConds) {
            const QJsonObject branch{
                {"type", "if"},
                {"condition", ConsumableTree::condition(ct)},
                {"then", QJsonArray{ConsumableTree::action("fullRestore")}},
                {"else", QJsonArray{}},
            };
            const auto bytes = ConsumableTree::compile({branch});
            QVERIFY2(bytes.size() >= 48, qPrintable(ct));
            QVERIFY2(!ConsumableTree::label(branch).isEmpty(), qPrintable(ct));
        }

        // Verify custom story flag detection.
        QVERIFY(!ConsumableTree::usesCustomStoryFlags(
            {QJsonObject{{"type", "setStoryFlag"}, {"minimum", 200}, {"maximum", 200}, {"flagValue", 1}}}));
        QVERIFY(ConsumableTree::usesCustomStoryFlags(
            {QJsonObject{{"type", "setStoryFlag"}, {"minimum", 260}, {"maximum", 260}, {"flagValue", 1}}}));

        // Verify all built-in templates validate and simulate accurately.
        const auto templates = ConsumableTree::templates();
        QVERIFY(templates.size() >= 8);
        ConsumablePreviewTarget injured{"Injured", false, 80, 200, 200, 65, false, 15, 1, 2, false, true, false, 55, 50, 50, false};
        ConsumablePreviewTarget fallen{"Fallen", false, 0, 200, 200, 0, false, 15, 1, 2, true, false, false, 55, 50, 50, false};
        ConsumablePreviewTarget soldier{"Soldier", true, 100, 150, 100, 0, false, 10, 1, 0, false, false, false, 50, 50, 50, false};
        for (const auto &tpl : templates) {
            ConsumableTree::validate(tpl.steps);
            if (tpl.id == "phoenix-revive") {
                QVERIFY(ConsumableTree::simulate(tpl.steps, false, fallen).summary.contains("Revive"));
                QVERIFY(ConsumableTree::simulate(tpl.steps, false, injured).summary.contains("Full Restore"));
            } else if (tpl.id == "reinforce-horn") {
                QVERIFY(ConsumableTree::simulate(tpl.steps, false, soldier).summary.contains("Refill Soldier"));
                QVERIFY(ConsumableTree::simulate(tpl.steps, false, injured).summary.contains("reserve Soldiers"));
            }
        }
    }
};
QTEST_MAIN(ConsumableTreeTests)
#include "consumable_tree_tests.moc"
