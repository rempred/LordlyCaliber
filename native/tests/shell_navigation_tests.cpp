#include "app/main_window.h"
#include "app/event_trigger_board.h"
#include "app/theme.h"
#include "engine/event_flag_links.h"
#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFontDatabase>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScopeGuard>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTabBar>
#include <QTableView>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <QtTest>

using namespace lordly;

class ShellNavigationTests : public QObject {
    Q_OBJECT
    MainWindow *window = nullptr;
    int attack = -1, flag = -1, scene = -1;

    void checkUses(const EditLocation &location, const QStringList &sections) {
        window->navigateTo(location);
        auto action = window->findChild<QAction *>("whereUsed");
        QVERIFY(action->isEnabled());
        bool visited = false;
        QTimer::singleShot(0, window, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto close = qScopeGuard([dialog] { dialog->reject(); });
            QCOMPARE(dialog->objectName(), "projectUses");
            QTRY_VERIFY_WITH_TIMEOUT(dialog->property("reviewReady").toBool(), 30000);
            auto list = dialog->findChild<QTreeWidget *>("projectReviewEntries");
            QVERIFY2(list->topLevelItemCount() > 0, qPrintable(location.editor));
            auto first = list->topLevelItem(0);
            QVERIFY(sections.contains(first->text(0)));
            const auto link = first->data(0, Qt::UserRole).value<EditLocation>();
            QVERIFY(!link.editor.isEmpty());
            visited = true;
        });
        action->trigger();
        QVERIFY(visited);
    }

  private slots:
    void initTestCase() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("US Rev 0 ROM required");
        QFontDatabase::addApplicationFont(QDir(qEnvironmentVariable("WINDIR")).filePath("Fonts/segoeui.ttf"));
        applyEditorTheme(*qApp);
        auto project = Project::fromRom(Rom::open(path));
        project.preloadAllDomains();
        attack = u8(project.record(Table::Classes, 5).bytes, 55);
        const auto refs = EventFlagLinks::referencesInProgram(project.rom(), *project.sceneEvents(),
                                                             *project.scenePrograms(), 4);
        for (const auto &ref : refs)
            if (ref.flag >= 0 && ref.flag < 256 && !ref.programReset) {
                flag = ref.flag;
                break;
            }
        scene = project.sceneEvents()->sceneReferences().first().selector;
        window = new MainWindow;
        window->show();
        window->installProject(std::move(project));
        window->activateWindow();
        QCoreApplication::processEvents();
    }

    void historyAndActions() {
        auto back = window->findChild<QAction *>("navigateBack");
        auto forward = window->findChild<QAction *>("navigateForward");
        auto uses = window->findChild<QAction *>("whereUsed");
        auto search = window->findChild<QLineEdit *>("attackSearch");
        auto attacks = window->findChild<QListWidget *>("attackList");
        window->navigateTo({"Attacks and Effects", 25});
        search->setText("no matching record here");
        QVERIFY(!uses->isEnabled());
        window->navigateTo({"attacks", 25});
        QVERIFY(search->text().isEmpty());
        QCOMPARE(attacks->currentItem()->data(Qt::UserRole).toInt(), 25);
        QVERIFY(uses->isEnabled());
        window->navigateTo({"consumables", 2});
        window->navigateTo({"consumables", 2});
        QVERIFY(back->isEnabled());
        QVERIFY(!forward->isEnabled());
        QTest::keyClick(window, Qt::Key_Left, Qt::AltModifier);
        QTRY_VERIFY(attacks->isVisible());
        QCOMPARE(attacks->currentItem()->data(Qt::UserRole).toInt(), 25);
        QTest::keyClick(window, Qt::Key_Right, Qt::AltModifier);
        auto grid = window->findChild<QTableView *>("consumablesTable");
        QTRY_VERIFY(grid->isVisible());
        QCOMPARE(grid->currentIndex().siblingAtColumn(0).data(Qt::EditRole).toInt(), 2);
        auto amount = window->findChild<QSpinBox *>("effectMinimum");
        QVERIFY(amount);
        amount->setValue(amount->value() + 1);
        auto pending = window->findChild<QAction *>("pendingProjectChanges");
        QVERIFY(pending->isEnabled() && pending->isVisible());
        QVERIFY(pending->toolTip().contains("Pending here"));
        window->findChild<QPushButton *>("effectDiscard")->click();
        QVERIFY(!pending->isVisible());
        back->trigger();
        window->findChild<QAction *>("navRulesBalance")->trigger();
        QVERIFY(!forward->isEnabled());
        QVERIFY(!uses->isEnabled());
        window->navigateTo({"saves"});
        auto scope = window->findChild<QLabel *>("undoTarget");
        QVERIFY(scope->text().contains("Save document"));
        window->navigateTo({"attacks", attack});
        QVERIFY(scope->text().contains("Project"));
        search->setFocus();
        QTest::keyClicks(search, "missing");
        QVERIFY(scope->text().contains("Local draft"));
        QTest::keyClick(search, Qt::Key_Z, Qt::ControlModifier);
        QVERIFY(search->text().isEmpty());
    }

    void pendingSelection() {
        auto amount = window->findChild<QSpinBox *>("effectMinimum");
        for (int id : {1, 2}) {
            window->navigateTo({"consumables", id});
            amount->setValue(amount->value() + 1);
        }
        bool checked = false;
        QTimer::singleShot(0, window, [&] {
            auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            auto close = qScopeGuard([dialog] { dialog->reject(); });
            auto list = dialog->findChild<QListWidget *>("pendingEditsList");
            QVERIFY(list);
            QCOMPARE(list->count(), 2);
            QCOMPARE(list->currentRow(), 1);
            checked = true;
        });
        auto pending = window->findChild<QAction *>("pendingProjectChanges");
        pending->trigger();
        QVERIFY(checked);
        for (int id : {2, 1}) {
            window->navigateTo({"consumables", id});
            window->findChild<QPushButton *>("effectDiscard")->click();
        }
        QVERIFY(!pending->isEnabled());
    }

    void references() {
        QVERIFY(attack > 0 && flag >= 0 && scene >= 0);
        checkUses({"attacks", attack}, {"Class attacks"});
        checkUses({"story-event", 4}, {"World entry", "Mission"});
        checkUses({"story-flag", flag}, {"Flag change", "Flag check"});
        checkUses({"scene", scene}, {"Scene launch"});
        window->findChild<QLineEdit *>("cutsceneScenesSearch")->setText("no matching cutscene");
        QVERIFY(!window->findChild<QAction *>("whereUsed")->isEnabled());
    }

    void responsive() {
        const auto scale = window->devicePixelRatioF();
        QStringList failures;
        auto tabs = window->findChild<QTabBar *>("workspaceNavigation");
        auto toolbar = window->findChild<QToolBar *>("projectActions");
        for (const auto screen : {QSize(1280, 720), QSize(1440, 900), QSize(1920, 1080)}) {
            const auto size = screen / scale;
            window->resize(size);
            const QString context = QString("%1x%2 at %3").arg(screen.width()).arg(screen.height()).arg(scale);
            auto check = [&](QWidget *control) {
                if (!control) {
                    failures << context + " missing control";
                    return;
                }
                if (!control->isVisible() || !control->visibleRegion().contains(control->rect().center()))
                    failures << context + " clipped " + control->objectName();
            };
            auto workspace = [&](const EditLocation &location, const QString &record, const QString &command) {
                window->navigateTo(location);
                QTest::qWait(50);
                if (window->size() != size)
                    failures << context + QString(" resized to %1x%2").arg(window->width()).arg(window->height());
                for (int i = 0; i < tabs->count(); ++i)
                    if (!tabs->rect().contains(tabs->tabRect(i)))
                        failures << context + " clipped tab " + tabs->tabText(i);
                QWidget *page = location.editor == "story-event"
                    ? window->findChild<QWidget *>("storylineEvents") : window;
                auto active = page->findChild<QWidget *>(record);
                check(active);
                if (auto rows = qobject_cast<QAbstractItemView *>(active)) {
                    if (!rows->currentIndex().isValid() ||
                        !rows->visualRect(rows->currentIndex()).intersects(rows->viewport()->rect()))
                        failures << context + " missing selection " + record;
                }
                auto button = page->findChild<QPushButton *>(command);
                if (!button) {
                    failures << context + " missing " + command;
                    return;
                }
                for (auto parent = button->parentWidget(); parent; parent = parent->parentWidget())
                    if (auto scroll = qobject_cast<QScrollArea *>(parent))
                        scroll->ensureWidgetVisible(button);
                QCoreApplication::processEvents();
                check(button);
                if (qEnvironmentVariableIsSet("LORDLY_NAV_SCREENSHOT_DIR"))
                    window->grab().save(QDir(qEnvironmentVariable("LORDLY_NAV_SCREENSHOT_DIR"))
                                            .filePath(context + location.editor + ".png"));
            };
            workspace({"attacks", 25}, "attackList", "createAttack");
            workspace({"consumables", 3}, "consumablesTable", "itemAddEffect");
            workspace({"effectLibrary"}, "effectLibrarySources", "effectLibraryCreate");
            workspace({"story-event", 4}, "eventContextBreadcrumb", "storyCreateEvent");
            auto events = window->findChild<QWidget *>("storylineEvents");
            QVERIFY(events->findChild<QLabel *>("eventContextBreadcrumb")->text().contains("Row 4"));
            workspace({"scene", scene}, "cutsceneScenes", "sceneCreate");
            for (auto name : {"navigateBack", "navigateForward", "whereUsed", "quickNavigateAction"})
                check(toolbar->widgetForAction(window->findChild<QAction *>(name)));
            for (auto btnName : {"navigateBackButton", "navigateForwardButton"}) {
                auto *btn = toolbar->findChild<QWidget *>(btnName);
                if (!btn || btn->width() < 26 || btn->height() < 22)
                    failures << context + " undersized " + btnName;
            }
            qInfo().noquote() << context << window->size();
        }
        QVERIFY2(failures.isEmpty(), qPrintable(failures.join('\n')));
    }
    void zeroStrayWindowsOnRomLoad() {
        const auto path = qEnvironmentVariable("LORDLY_TEST_ROM");
        if (path.isEmpty()) QSKIP("US Rev 0 ROM required");
        struct ShowWatcher final : QObject {
            QWidget *allowed = nullptr;
            QStringList stray;
            bool eventFilter(QObject *obj, QEvent *ev) override {
                if (ev->type() == QEvent::Show) {
                    if (auto *w = qobject_cast<QWidget *>(obj)) {
                        if (w->isWindow() && w != allowed && !w->inherits("QToolTip") &&
                            !w->inherits("QComboBoxPrivateContainer")) {
                            stray << QString("%1 (%2)").arg(w->metaObject()->className(), w->objectName());
                        }
                    }
                }
                return false;
            }
        } watcher;
        MainWindow probe;
        watcher.allowed = &probe;
        qApp->installEventFilter(&watcher);
        auto removeGuard = qScopeGuard([&] { qApp->removeEventFilter(&watcher); });
        probe.resize(int(2560 / probe.devicePixelRatioF()), int(1080 / probe.devicePixelRatioF()));
        probe.show();
        auto proj = Project::fromRom(Rom::open(path));
        proj.preloadAllDomains();
        probe.installProject(std::move(proj));
        QCoreApplication::processEvents();
        QVERIFY2(watcher.stray.isEmpty(), qPrintable("Stray top-level Show events: " + watcher.stray.join(", ")));
        auto *probeTabs = probe.findChild<QTabBar *>("workspaceNavigation");
        QVERIFY(probeTabs && probeTabs->count() == 11);
        const int rightEdge = probeTabs->tabRect(probeTabs->count() - 1).right();
        QVERIFY2(rightEdge >= probeTabs->parentWidget()->width() - 32,
                 qPrintable(QString("Fresh wide ROM load tab bar did not span host: right=%1 host=%2")
                                .arg(rightEdge)
                                .arg(probeTabs->parentWidget()->width())));
        const QString snap = qEnvironmentVariable("LORDLY_TAB_VERIFY_PNG");
        if (!snap.isEmpty())
            probe.grab(QRect(0, 0, probe.width(), 160)).save(snap);
    }
    void tabsUniformAndAppIcon() {
        auto *tabs = window->findChild<QTabBar *>("workspaceNavigation");
        QVERIFY(tabs);
        QCOMPARE(tabs->drawBase(), false);
        QCOMPARE(tabs->count(), 11);
        for (const auto screen : {QSize(1280, 720), QSize(1440, 900), QSize(1920, 1080), QSize(2560, 1080)}) {
            window->resize(screen / window->devicePixelRatioF());
            QCoreApplication::processEvents();
            int minW = 100000, maxW = 0;
            for (int i = 0; i < tabs->count(); ++i) {
                const int w = tabs->tabRect(i).width();
                minW = std::min(minW, w);
                maxW = std::max(maxW, w);
            }
            QVERIFY2(maxW - minW <= 2, qPrintable(QString("Tab widths diverged: %1..%2").arg(minW).arg(maxW)));
            const int rightEdge = tabs->tabRect(tabs->count() - 1).right();
            QVERIFY2(rightEdge >= tabs->parentWidget()->width() - 32,
                     qPrintable(QString("Tab bar did not span host width: right=%1 host=%2")
                                    .arg(rightEdge)
                                    .arg(tabs->parentWidget()->width())));
        }
        const QIcon ico(":/app/assets/lordly_caliber.ico");
        QVERIFY(!ico.isNull());
        QVERIFY(!ico.pixmap(32, 32).isNull());
        QVERIFY(!ico.pixmap(64, 64).isNull());
    }
    void clickableBugfixNotesAndLiveRefresh() {
        window->navigateTo({"audio"});
        QCoreApplication::processEvents();
        auto *audioNote = window->findChild<QLabel *>("battleBgmBugfixNote");
        QVERIFY(audioNote);
        QVERIFY(audioNote->text().contains("bugfix:boss_bgm_table_pair_bounds"));
        QVERIFY(!audioNote->text().contains("Tools ->"));
        // Follow link directly to Bug Fixes workspace and verify focus.
        QMetaObject::invokeMethod(audioNote, "linkActivated",
                                  Q_ARG(QString, QString("bugfix:boss_bgm_table_pair_bounds")));
        QCoreApplication::processEvents();
        auto *fixCheck = window->findChild<QCheckBox *>("bugfix_boss_bgm_table_pair_bounds");
        QVERIFY(fixCheck);
        QVERIFY(fixCheck->isVisible());
        const bool wasChecked = fixCheck->isChecked();
        fixCheck->setChecked(!wasChecked);
        QCoreApplication::processEvents();
        window->navigateTo({"audio"});
        QCoreApplication::processEvents();
        QVERIFY(audioNote->text().contains(!wasChecked ? "active" : "Vanilla note"));
        // Undo restores original state cleanly.
        auto *undo = window->findChild<QUndoStack *>();
        QVERIFY(undo);
        undo->undo();
        QCoreApplication::processEvents();
        QCOMPARE(fixCheck->isChecked(), wasChecked);
    }
    void triggerBoardAccordionTeardownAndFlags() {
        window->navigateTo({"story-event", 16});
        QCoreApplication::processEvents();
        EventTriggerBoard *board = nullptr;
        for (auto *candidate : window->findChildren<EventTriggerBoard *>("eventTriggerBoard")) {
            if (candidate->isVisible()) {
                board = candidate;
                break;
            }
        }
        QVERIFY(board);
        // Helper subroutines lane starts collapsed by default.
        QVERIFY(board->isGroupCollapsed(-1));
        auto *row65Card = board->findChild<QWidget *>("triggerBoardRow65Card");
        QVERIFY(row65Card);
        auto *teardownCard = board->findChild<QWidget *>("triggerBoardTeardownCard");
        auto *teardownHdr = board->findChild<QWidget *>("triggerBoardTeardownHeader");
        auto *teardownBody = board->findChild<QWidget *>("triggerBoardTeardownBody");
        QVERIFY(teardownCard && teardownHdr && teardownBody);
        auto *scroll = board->findChild<QScrollArea *>();
        QVERIFY(scroll);
        scroll->ensureWidgetVisible(teardownHdr);
        QCoreApplication::processEvents();
        QVERIFY(!teardownBody->isVisible());
        QTest::mouseClick(teardownHdr, Qt::LeftButton);
        QCoreApplication::processEvents();
        QVERIFY(teardownBody->isVisible());

        // Collapse Lane 0 in place without scroll jump.
        scroll->verticalScrollBar()->setValue(40);
        const int beforeScroll = scroll->verticalScrollBar()->value();
        auto *hdr0 = board->findChild<QWidget *>("triggerSwimlaneHeader_0");
        auto *body0 = board->findChild<QWidget *>("triggerSwimlaneBody_0");
        auto *chev0 = board->findChild<QLabel *>("triggerSwimlaneChevron_0");
        QVERIFY(hdr0 && body0 && chev0);
        QVERIFY(body0->isVisible());
        QCOMPARE(chev0->text(), QString("▾"));
        QTest::mouseClick(hdr0, Qt::LeftButton);
        QCoreApplication::processEvents();
        QVERIFY(!body0->isVisible());
        QCOMPARE(chev0->text(), QString("▸"));
        QVERIFY(qAbs(scroll->verticalScrollBar()->value() - beforeScroll) <= 4);

        // Open Flags... and verify unified StoryFlagsEditor dialog opens cleanly.
        auto *flagsBtn = window->findChild<QPushButton *>("storyFlags");
        QVERIFY(flagsBtn);
        bool sawUnifiedFlags = false;
        QTimer::singleShot(0, window, [&] {
            auto *dlg = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (dlg && dlg->objectName() == "storyFlagsDialog") {
                sawUnifiedFlags = dlg->findChild<QWidget *>("storyFlagsEditor") != nullptr;
                dlg->reject();
            }
        });
        flagsBtn->click();
        QVERIFY(sawUnifiedFlags);
    }
    void cleanupTestCase() {
        delete window;
    }
};
QTEST_MAIN(ShellNavigationTests)
#include "shell_navigation_tests.moc"
