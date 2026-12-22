#include "app/attack_caption_editor.h"
#include "app/main_window.h"
#include "app/workspace_editors.h"
#include "app/movement_types_editor.h"
#include "app/day_night_editor.h"
#include "app/names_text_editor.h"
#include "app/story_flags_editor.h"
#include "app/rom_build_dialog.h"
#include "app/table_transfer.h"
#include "engine/weapon_status.h"
#include <QSignalBlocker>
#include "app/pending_edits.h"
#include "app/class_setup.h"
#include "app/content_refresh.h"
#include "app/custom_content.h"
#include "app/personal_name_picker.h"
#include "app/animation_editor.h"
#include "app/animation_override_editor.h"
#include "app/animation_sequence_editor.h"
#include "app/army_editor.h"
#include "app/art_editor.h"
#include "app/change_report_dialog.h"
#include "app/code_patch_dialog.h"
#include "app/agents_page.h"
#include "engine/agent_activity.h"
#include "app/project_review_dialog.h"
#include "app/project_save_target.h"
#include "app/combat_editor.h"
#include "app/combat_animation_editor.h"
#include "app/attack_editor.h"
#include "app/consumable_editor.h"
#include "app/cutscene_editor.h"
#include "app/dialogue_inspector.h"
#include "app/campaign_editor.h"
#include "app/encounter_editor.h"
#include "app/leader_affinity_editor.h"
#include "app/portrait_editor.h"
#include "app/promotion_editor.h"
#include "app/save_editor.h"
#include "app/scenario_editor.h"
#include "app/shop_editor.h"
#include "app/sprite_editor.h"
#include "app/effect_library_editor.h"
#include "app/text_workspace.h"
#include "app/tools_editor.h"
#include "app/testing_editor.h"
#include "app/value_editor.h"
#include "rebuild/compiler.h"
#include <QAbstractSpinBox>
#include <QAbstractScrollArea>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFile>
#include <cstdio>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLockFile>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QSortFilterProxyModel>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QSettings>
#include <QStatusBar>
#include <QStyleOptionTab>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QToolBar>
#include <QUndoGroup>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QtConcurrent>
#include <optional>
#include "app/category_icon_editor.h"

namespace lordly {
namespace {
// Keep full tabText values for shortcuts, automation and accessibility.
class WorkspaceTabs final : public QTabWidget {
    class Bar final : public QTabBar {
        QString shortTitle(int index) const {
            static const QMap<QString, QString> titles{
                {"Attacks and Effects", "Attacks"}, {"Items and Shops", "Items"},
                {"Combat Animations", "Animation"}, {"Sprites and Portraits", "Art"},
                {"World and Scenarios", "World"}, {"Story and Cutscenes", "Story"},
                {"Names and Descriptions", "Text"}, {"Rules and Balance", "Rules"},
                {"Playtest and Saves", "Playtest"}};
            const auto title = tabText(index);
            return titles.value(title, title);
        }
        QSize minimumTabSizeHint(int index) const override {
            auto size = QTabBar::tabSizeHint(index);
            size.setWidth(fontMetrics().horizontalAdvance(shortTitle(index)) + 26);
            return size;
        }
        void initStyleOption(QStyleOptionTab *option, int index) const override {
            QTabBar::initStyleOption(option, index);
            if (option->rect.width() < fontMetrics().horizontalAdvance(tabText(index)) + 26)
                option->text = shortTitle(index);
        }
    };
  public:
    explicit WorkspaceTabs(QWidget *parent) : QTabWidget(parent) {
        auto bar = new Bar;
        bar->setObjectName("workspaceNavigation");
        setTabBar(bar);
    }
};

bool ownedBy(const QObject *object, const QObject *owner) {
    for (; object; object = object->parent())
        if (object == owner)
            return true;
    return false;
}
} // namespace
bool MainWindow::eventFilter(QObject *object, QEvent *event) {
    auto widget = qobject_cast<QWidget *>(object);
    // A popup temporarily takes focus from its combo. Keep the click active
    // within that control, including its separate popup window.
    if (widget && event->type() == QEvent::FocusIn && wheelCombo_ &&
        !ownedBy(widget, wheelCombo_))
        wheelCombo_.clear();
    if (widget && ownedBy(widget, this)) {
        if (event->type() == QEvent::Show)
            if (auto table = qobject_cast<QTableView *>(widget))
                installTableTransfer(*table);
        auto combo = qobject_cast<QComboBox *>(widget);
        auto clickedCombo = combo;
        if (!clickedCombo) {
            auto parentCombo = qobject_cast<QComboBox *>(widget->parentWidget());
            if (parentCombo && parentCombo->lineEdit() == widget)
                clickedCombo = parentCombo;
        }
        if (clickedCombo && event->type() == QEvent::MouseButtonPress &&
            static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton)
            wheelCombo_ = clickedCombo;
        auto spin = qobject_cast<QAbstractSpinBox *>(widget);
        if ((combo || spin) && event->type() == QEvent::Polish)
            widget->setFocusPolicy(Qt::StrongFocus);
        // Automatic or keyboard focus is not an invitation to edit while scrolling.
        // A click enables the focused dropdown until focus moves elsewhere; its
        // open list continues to handle scrolling normally.
        if (event->type() == QEvent::Wheel) {
            const bool passiveCombo = combo &&
                (!combo->hasFocus() || wheelCombo_ != combo) &&
                !combo->view()->isVisible();
            if (passiveCombo || (spin && !widget->hasFocus())) {
                const auto wheel = static_cast<QWheelEvent *>(event);
                for (auto parent = widget->parentWidget(); parent; parent = parent->parentWidget()) {
                    if (auto area = qobject_cast<QAbstractScrollArea *>(parent)) {
                        auto viewport = area->viewport();
                        QWheelEvent forwarded(viewport->mapFromGlobal(wheel->globalPosition()),
                                              wheel->globalPosition(), wheel->pixelDelta(),
                                              wheel->angleDelta(), wheel->buttons(), wheel->modifiers(),
                                              wheel->phase(), wheel->inverted(), wheel->source(),
                                              wheel->pointingDevice());
                        QApplication::sendEvent(viewport, &forwarded);
                        if (forwarded.isAccepted()) {
                            event->accept();
                            return true;
                        }
                    }
                }
                event->ignore();
                return true;
            }
        }
    }
    return QMainWindow::eventFilter(object, event);
}
MainWindow::MainWindow(QWidget *parent, bool agentSession)
    : QMainWindow(parent), undo_(new QUndoStack(this)), workspaces_(new WorkspaceTabs(this)),
      summary_(new QLabel(this)) {
    agentSession_ = agentSession;
    qApp->installEventFilter(this);
    undo_->setUndoLimit(128);
    connect(undo_, &QUndoStack::indexChanged, this, [this] {
        ++projectRevision_;
        if (auto testing = workspaces_->findChild<TestingEditor *>())
            testing->setProjectRevision(projectRevision_, !EditStatusRegistry(workspaces_).entries.isEmpty());
    });
    const QString appVersion = QCoreApplication::applicationVersion().isEmpty()
                                   ? QStringLiteral(LORDLY_VERSION)
                                   : QCoreApplication::applicationVersion();
    setWindowTitle(QString("Lordly Caliber v%1 · Native Editor").arg(appVersion));
    resize(1440, 900);
    setMinimumSize(760, 400);
    workspaces_->setUsesScrollButtons(true);
    workspaces_->setElideMode(Qt::ElideNone);
    workspaces_->tabBar()->setExpanding(false);
    setCentralWidget(workspaces_);
    undoGroup_ = new QUndoGroup(this);
    undoGroup_->addStack(undo_);
    undoGroup_->setActiveStack(undo_);
    connect(workspaces_, &QTabWidget::currentChanged, this, [this] {
        if(workspaces_->currentIndex()>=0)qInfo().noquote()<<"Workspace:"<<workspaces_->tabText(workspaces_->currentIndex());
        updateActiveUndoStack();
        recordWorkspace();
    });
    QFile catalog(":/catalog.json");
    if (catalog.open(QIODevice::ReadOnly))
        catalog_ = QJsonDocument::fromJson(catalog.readAll()).object();
    auto file = menuBar()->addMenu("&File");
    auto open = file->addAction("Load &ROM…", this, [this] {
        if (!confirmDiscard())
            return;
        auto path = QFileDialog::getOpenFileName(this, "Open Ogre Battle 64 ROM", {},
                                                 "N64 ROM (*.v64 *.z64 *.n64);;All files (*)");
        if (!path.isEmpty())
            loadRom(path);
    });
    open->setShortcut(QKeySequence::Open);
    auto loadProject = file->addAction("Load &project file…", this, &MainWindow::openProject);
    loadProject->setObjectName("openSavedProject");
    auto save = file->addAction("Save project &file…", this, [this] { saveProject(false); });
    save->setObjectName("saveProjectFile");
    save->setShortcut(QKeySequence::Save);
    (patchAction_ = file->addAction("Project code patches…", this, [this] {
        if (project_) showCodePatches(this,*project_,*undo_);
    }))->setObjectName("showProjectCodePatches");
    (agentAction_ = file->addAction("CLI && agent activity…", this, [this] {
        if (!project_) return;
        QDialog dialog(this);
        dialog.setObjectName("agentsDialog");
        dialog.setWindowTitle("CLI & Agent Activity");
        dialog.resize(920, 620);
        auto layout = new QVBoxLayout(&dialog);
        layout->addWidget(new AgentsPage(project_.get(), undo_, &dialog), 1);
        auto buttons = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        layout->addWidget(buttons);
        dialog.exec();
    }))->setObjectName("showAgentsDialog");
    file->addAction("Save sharing &archive…", this, [this] { saveProject(true); })
        ->setObjectName("saveSharingArchive");
    auto review = file->addAction("Review project &changes…", this, [this] {
        if (project_) {
            auto snapshot = activitySnapshot();
            ChangeReportDialog dialog(snapshot, this);
            connect(&dialog, &ChangeReportDialog::editRequested, this, &MainWindow::navigateTo);
            dialog.exec();
        }
    });
    review->setObjectName("reviewProjectChanges");
    auto build = file->addAction("Build and &export ROM…", this, &MainWindow::buildRom);
    file->addSeparator();
    file->addAction("E&xit", this, &QWidget::close);
    auto edit = menuBar()->addMenu("&Edit");
    undoAction_ = edit->addAction("&Undo", this, [this] {
        if (auto field = qobject_cast<QLineEdit *>(localUndoField_.data()); field && !field->isReadOnly())
            field->undo();
        else if (auto text = qobject_cast<QPlainTextEdit *>(localUndoField_.data()); text && !text->isReadOnly())
            text->undo();
        else
            undoGroup_->undo();
    });
    undoAction_->setObjectName("globalUndo");
    undoAction_->setShortcut(QKeySequence::Undo);
    redoAction_ = edit->addAction("&Redo", this, [this] {
        if (auto field = qobject_cast<QLineEdit *>(localUndoField_.data()); field && !field->isReadOnly())
            field->redo();
        else if (auto text = qobject_cast<QPlainTextEdit *>(localUndoField_.data()); text && !text->isReadOnly())
            text->redo();
        else
            undoGroup_->redo();
    });
    redoAction_->setObjectName("globalRedo");
    redoAction_->setShortcut(QKeySequence::Redo);
    undoTarget_ = new QLabel(this);
    undoTarget_->setObjectName("undoTarget");
    statusBar()->addPermanentWidget(undoTarget_);
    connect(undoGroup_, &QUndoGroup::activeStackChanged, this, &MainWindow::updateUndoLabels);
    connect(undoGroup_, &QUndoGroup::undoTextChanged, this, &MainWindow::updateUndoLabels);
    connect(undoGroup_, &QUndoGroup::redoTextChanged, this, &MainWindow::updateUndoLabels);
    connect(undoGroup_, &QUndoGroup::canUndoChanged, this, &MainWindow::updateUndoLabels);
    connect(undoGroup_, &QUndoGroup::canRedoChanged, this, &MainWindow::updateUndoLabels);
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget *, QWidget *field) {
        if (qobject_cast<QMenu *>(field))
            return;
        disconnect(localUndoChange_);
        localUndoField_.clear();
        if (field && workspaces_->isAncestorOf(field)) {
            if (auto line = qobject_cast<QLineEdit *>(field); line && !line->isReadOnly()) {
                localUndoField_ = line;
                localUndoChange_ = connect(line, &QLineEdit::textChanged, this, &MainWindow::updateUndoLabels);
            } else if (auto text = qobject_cast<QPlainTextEdit *>(field); text && !text->isReadOnly()) {
                localUndoField_ = text;
                localUndoChange_ = connect(text, &QPlainTextEdit::textChanged, this, &MainWindow::updateUndoLabels);
            }
        }
        updateUndoLabels();
    });
    connect(edit, &QMenu::aboutToShow, this, &MainWindow::updateUndoLabels);
    updateUndoLabels();
    edit->addAction("Delete custom content…",this,[this]{if(project_)showCustomContent(this,project_.get(),undo_);});
    navigateMenu_ = menuBar()->addMenu("&Navigate");
    navigateMenu_->setObjectName("navigateMenu");
    quickNavigateAction_ =
        navigateMenu_->addAction("Go to editor or asset…", this, &MainWindow::openQuickSwitcher);
    quickNavigateAction_->setObjectName("quickNavigateAction");
    quickNavigateAction_->setIconText("Go to…");
    quickNavigateAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_K));
    quickNavigateAction_->setToolTip(
        "Jump to any editor tab, class, item, attack, scenario, cutscene, or story flag (Ctrl+K).");
    quickNavigateAction_->setEnabled(false);
    auto toolbar = new QToolBar("Project", menuBar());
    toolbar->setObjectName("projectActions");
    toolbar->setMovable(false);
    toolbar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    toolbar->setFloatable(false);
    toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    open->setIconText("Open ROM");
    loadProject->setIconText("Load project");
    save->setIconText("Save");
    build->setIconText("Export ROM");
    review->setIconText("Changes");
    backAction_ = toolbar->addAction("Back", this, [this] { traverseHistory(-1); });
    forwardAction_ = toolbar->addAction("Forward", this, [this] { traverseHistory(1); });
    backAction_->setObjectName("navigateBack");
    forwardAction_->setObjectName("navigateForward");
    backAction_->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Left));
    forwardAction_->setShortcut(QKeySequence(Qt::ALT | Qt::Key_Right));
    backAction_->setIconText("←");
    forwardAction_->setIconText("→");
    backAction_->setToolTip("Back (Alt+Left)");
    forwardAction_->setToolTip("Forward (Alt+Right)");
    if (auto btn = toolbar->widgetForAction(backAction_))
        btn->setObjectName("navigateBackButton");
    if (auto btn = toolbar->widgetForAction(forwardAction_))
        btn->setObjectName("navigateForwardButton");
    toolbar->addAction(open);
    toolbar->addAction(loadProject);
    toolbar->addAction(save);
    toolbar->addAction(build);
    toolbar->addAction(review);
    usesAction_ = toolbar->addAction("Find uses", this, &MainWindow::showUses);
    usesAction_->setObjectName("whereUsed");
    toolbar->addAction(quickNavigateAction_);
    pendingAction_ = toolbar->addAction("Pending changes", this, [this] {
        const auto entry = registry_.active(workspaces_);
        const auto current = entry && entry->currentSelection ? entry->currentSelection() : EditLocation{};
        resolvePendingEdits(workspaces_, "continuing",
                            [this](const EditLocation &where) { navigateTo(where); }, current);
    });
    pendingAction_->setObjectName("pendingProjectChanges");
    menuBar()->setCornerWidget(toolbar, Qt::TopRightCorner);
    modifiedRomBanner_ = new QToolBar("ROM Source Notice", this);
    modifiedRomBanner_->setObjectName("modifiedRomBanner");
    modifiedRomBanner_->setMovable(false);
    modifiedRomBanner_->setFloatable(false);
    modifiedRomBanner_->setContextMenuPolicy(Qt::PreventContextMenu);
    auto bannerHost = new QWidget(modifiedRomBanner_);
    bannerHost->setStyleSheet("background-color: #f5dfb0; border-bottom: 1px solid #b5883b;");
    auto bannerLayout = new QHBoxLayout(bannerHost);
    bannerLayout->setContentsMargins(10, 4, 10, 4);
    bannerLayout->setSpacing(8);
    modifiedRomLabel_ = new QLabel(bannerHost);
    modifiedRomLabel_->setObjectName("modifiedRomBannerText");
    modifiedRomLabel_->setWordWrap(true);
    modifiedRomLabel_->setStyleSheet("color: #55391a; background: transparent; border: none;");
    bannerLayout->addWidget(modifiedRomLabel_, 1);
    auto dismissBanner = new QPushButton("Dismiss", bannerHost);
    dismissBanner->setObjectName("dismissModifiedRomBanner");
    connect(dismissBanner, &QPushButton::clicked, modifiedRomBanner_, &QWidget::hide);
    bannerLayout->addWidget(dismissBanner);
    modifiedRomBanner_->addWidget(bannerHost);
    addToolBar(Qt::TopToolBarArea, modifiedRomBanner_);
    modifiedRomBanner_->hide();
    statusBar()->addPermanentWidget(summary_);
    auto releasesLink = new QLabel(
        QString("<a href=\"https://github.com/rempred/LordlyCaliber/releases\" "
                "style=\"color:#f3cc78;text-decoration:none;\">v%1 · Check for updates</a>")
            .arg(appVersion.toHtmlEscaped()),
        this);
    releasesLink->setObjectName("updateReleasesLink");
    releasesLink->setToolTip("Open the Lordly Caliber GitHub Releases page in your browser to check for new versions.");
    releasesLink->setOpenExternalLinks(true);
    releasesLink->setTextInteractionFlags(Qt::TextBrowserInteraction);
    statusBar()->addPermanentWidget(releasesLink);
    auto welcome = new QLabel(
        QString("<h1>Lordly Caliber</h1><p>Version %1</p><p>Open your Ogre Battle 64 ROM to begin.</p>"
                "<p>Your source ROM stays unchanged. Save your work as a project.</p>"
                "<p><a href=\"https://github.com/rempred/LordlyCaliber/releases\">Check for new releases on GitHub</a></p>")
            .arg(appVersion.toHtmlEscaped()));
    welcome->setObjectName("welcomeVersionBanner");
    welcome->setOpenExternalLinks(true);
    welcome->setTextInteractionFlags(Qt::TextBrowserInteraction);
    welcome->setAlignment(Qt::AlignCenter);
    workspaces_->addTab(welcome, "Workspace");
    connect(undo_, &QUndoStack::cleanChanged, this, [this] { updateStatus(); });
    updateStatus();
    initializeRecovery();
}
bool MainWindow::confirmDiscard() {
    if (auto focus = focusWidget()) focus->clearFocus();
    if (!resolvePendingEdits(workspaces_, "closing or replacing this project",
                             [this](const EditLocation &where) { navigateTo(where); })) return false;
    const auto save = workspaces_->findChild<SaveEditor *>();
    if (undo_->isClean() && (!save || !save->modified()))
        return true;
    return QMessageBox::question(this, "Unsaved edits", "Discard unsaved edits?",
                                 QMessageBox::Discard | QMessageBox::Cancel,
                                 QMessageBox::Cancel) == QMessageBox::Discard;
}
MainWindow::~MainWindow() {
    // Workspaces reference project_, whose C++ member lifetime otherwise ends
    // before QWidget deletes its children.
    registry_.clear();
    disconnect(qApp, nullptr, this, nullptr);
    disconnect(undo_, nullptr, this, nullptr);
    disconnect(workspaces_, nullptr, this, nullptr);
    undoGroup_->setActiveStack(nullptr);
    undo_->clear();
    while (workspaces_->count()) {
        auto page = workspaces_->widget(0);
        workspaces_->removeTab(0);
        delete page;
    }
}
void MainWindow::closeEvent(QCloseEvent *e) {
    if (loading_ || !confirmDiscard())
        e->ignore();
    else {
        clearRecovery();
        e->accept();
    }
}
void MainWindow::report(const QString &text) {
    qWarning().noquote()<<text;
    QMessageBox::warning(this, "Lordly Caliber", text);
}
void MainWindow::loadRom(const QString &path) {
    if (loading_)
        return;
    loading_ = true;
    statusBar()->showMessage("Reading ROM and building the project…");
    workspaces_->setEnabled(false);
    struct Result {
        std::optional<Project> project;
        QString error;
    };
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this, [this, watcher] {
        auto result = watcher->result();
        watcher->deleteLater();
        loading_ = false;
        workspaces_->setEnabled(true);
        if (result.project) {
            installProject(std::move(*result.project));
            statusBar()->showMessage("Ready");
        } else {
            report(result.error);
            statusBar()->showMessage("ROM could not be loaded");
        }
        updateStatus();
    });
    watcher->setFuture(QtConcurrent::run([path, catalog = catalog_] {
        bool vanilla = true;
        try {
            const bool prof = qEnvironmentVariable("LORDLY_PROFILE_LOAD") == "1";
            QElapsedTimer timer;
            if (prof) timer.start();
            auto opened = Rom::open(path);
            const qint64 tOpen = prof ? timer.restart() : 0;
            vanilla = opened.isVanillaRetail();
            const qint64 tVanilla = prof ? timer.restart() : 0;
            auto project = Project::fromRom(std::move(opened), catalog);
            const qint64 tFromRom = prof ? timer.restart() : 0;
            project.preloadAllDomains();
            const qint64 tPreload = prof ? timer.elapsed() : 0;
            if (prof)
                std::fprintf(stderr,
                             "[profile] loadRom worker: open=%lldms vanilla=%lldms fromRom=%lldms "
                             "preloadAllDomains=%lldms total=%lldms\n",
                             tOpen, tVanilla, tFromRom, tPreload,
                             tOpen + tVanilla + tFromRom + tPreload);
            return Result{std::move(project), {}};
        } catch (const std::exception &e) {
            QString msg = QString::fromUtf8(e.what());
            if (!vanilla)
                msg = "This ROM is not a clean vanilla retail Ogre Battle 64 ROM. Opening a clean "
                      "retail ROM plus a saved .lcproject file is the supported editing path.\n\n"
                      "Details: " +
                      msg;
            return Result{{}, msg};
        }
    }));
}
void MainWindow::installProject(Project project) {
    const bool prof = qEnvironmentVariable("LORDLY_PROFILE_LOAD") == "1";
    QElapsedTimer totalTimer, stepTimer;
    if (prof) {
        totalTimer.start();
        stepTimer.start();
    }
    auto mark = [&](const char *label) {
        if (prof)
            std::fprintf(stderr, "[profile] installProject.%s=%lldms\n", label,
                         stepTimer.restart());
    };
    clearRecovery();
    beginRecoverySession();
    registry_.clear();
    history_.clear();
    records_.clear();
    WorkspaceEditors editors;
    if (auto back = findChild<QAction *>("returnToClassSetup")) back->setVisible(false);
    if (auto back = findChild<QPushButton *>("returnToClassSetupButton")) back->hide();
    undo_->clear();
    while (workspaces_->count()) {
        auto old = workspaces_->widget(0);
        workspaces_->removeTab(0);
        delete old;
    }
    project_ = std::make_unique<Project>(std::move(project));
    if (modifiedRomBanner_ && modifiedRomLabel_) {
        const auto runtimeBytes = project_->runtimeRom().bytes();
        const bool isExportedBuild = runtimeBytes != project_->rom().bytes();
        const bool isCleanRetail = !isExportedBuild && project_->runtimeRom().isVanillaRetail();
        if (isCleanRetail) {
            modifiedRomBanner_->hide();
        } else {
            modifiedRomLabel_->setText(
                isExportedBuild
                    ? "<b>Non-vanilla / exported ROM opened:</b> Opening modded ROMs is not "
                      "supported as an editing workflow — open a clean vanilla retail ROM plus "
                      "your saved <code>.lcproject</code> project file instead."
                    : "<b>Non-vanilla ROM detected:</b> Opening modded ROMs is not supported as "
                      "an editing workflow — open a clean vanilla retail ROM plus a "
                      "<code>.lcproject</code> project file instead.");
            modifiedRomBanner_->show();
        }
    }
    if (agentSession_)
        agentBaseline_ = std::make_unique<Project>(*project_);
    const bool rev0 = project_->rom().revision() == 0;

    // 1. Classes (+ Movement Types + Day / Night Transforms)
    if (rev0) {
        auto classesWorkspace = new QTabWidget;
        classesWorkspace->setObjectName("classesWorkspace");
        classesWorkspace->addTab(createRecordWorkspace(Table::Classes), "Class Roster");
        classesWorkspace->addTab(
            editors.movement = new MovementTypesEditor(project_.get(), undo_, [this] { updateStatus(); }),
            "Movement Types");
        classesWorkspace->addTab(
            editors.dayNight = new DayNightEditor(project_.get(), undo_, [this] { updateStatus(); }),
            "Day / Night Transforms");
        workspaces_->addTab(classesWorkspace, "Classes");
    } else {
        addRecordWorkspace(Table::Classes, "Classes");
    }
    mark("classes");

    // 2. Attacks & Effects (and pre-build Campaign/Scenarios on Rev 0 so Shops & Encounters can be placed cleanly)
    AttackEditor *attacks = nullptr;
    CombatAnimationEditor *combatAnimations = nullptr;
    CampaignEditor *campaign = nullptr;
    ShopEditor *shops = nullptr;
    EncounterEditor *encounters = nullptr;
    QTabWidget *storylineTabs = nullptr;
    if (rev0) {
        attacks = editors.attacks = new AttackEditor(project_.get(), undo_, [this] { updateStatus(); });
        workspaces_->addTab(attacks, "Attacks and Effects");
        mark("attacks");
        combatAnimations =
            editors.animations = new CombatAnimationEditor(project_.get(), undo_, [this] { updateStatus(); });
        mark("combatAnimations");
        connect(attacks, &AttackEditor::editAnimation, this,
                [this](int classId, int attackId) {
                    navigateTo({"combatAnimation", classId, attackId, "attack"});
                });
        campaign = editors.campaign = new CampaignEditor(project_.get(), undo_, [this] { updateStatus(); });
        campaign->openWorkspace = [this](const EditLocation &target) { return openLocation(target); };
        mark("campaign");
        if (auto scenarios = campaign->scenarioEditor()) {
            shops = editors.shops = scenarios->takeShops();
            encounters = editors.encounters = scenarios->takeEncounters();
            scenarios->detachGlobalClockRule();
        }
        storylineTabs = campaign->takeStorylineTabs();
    }

    // 3. Items & Shops (Equipment, Consumables, Shops)
    auto itemsWorkspace = new QTabWidget;
    itemsWorkspace->setObjectName("itemsWorkspace");
    itemsWorkspace->addTab(createRecordWorkspace(Table::Items), "Equipment");
    itemsWorkspace->addTab(createRecordWorkspace(Table::Consumables), "Consumables");
    if (shops)
        itemsWorkspace->addTab(shops, "Shops");
    workspaces_->addTab(itemsWorkspace, "Items and Shops");
    mark("items");

    // 4. Combat Animations
    if (combatAnimations)
        workspaces_->addTab(combatAnimations, "Combat Animations");

    // 5. Sprites & Portraits (flattened 2-level tabs: pixel editors + Sprite & Effect Libraries)
    auto libraryArtwork = editors.sprites = new SpriteEditor(project_.get(), undo_, [this] { updateStatus(); });
    if (rev0) {
        auto effects = editors.effects = new EffectLibraryEditor(project_.get(), undo_, [this] { updateStatus(); });
        auto artwork = new QTabWidget;
        artwork->setObjectName("artWorkspace");
        artwork->addTab(editors.portraits = new PortraitEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Portraits");
        artwork->addTab(editors.army = new ArmyEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Army sprites");
        artwork->addTab(editors.icons = new ArtEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Item icons");
        artwork->addTab(editors.category = new CategoryIconEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Class category icons");
        auto captions = editors.captions = new AttackCaptionEditor(project_.get(), undo_, [this] { updateStatus(); });
        artwork->addTab(captions, "Battle name banners");
        if (attacks) {
            connect(attacks, &AttackEditor::editCaption, this,
                    [this](int id) { navigateTo({"attackCaptions", id}); });
            connect(captions, &AttackCaptionEditor::openAttack, this,
                    [this](int id) { navigateTo({"attacks", id}); });
        }
        artwork->addTab(editors.combat = new CombatEditor(project_.get(), undo_, [this] { updateStatus(); }),
                        "Shared actor sprites");
        artwork->addTab(libraryArtwork, "Sprite library");
        artwork->addTab(effects, "Effect library");
        connect(effects, &EffectLibraryEditor::editArtwork, this,
                [this](const QString &id) { navigateTo({"sprites", -1, -1, id}); });
        workspaces_->addTab(artwork, "Sprites and Portraits");
    } else {
        workspaces_->addTab(libraryArtwork, "Sprites and Portraits");
    }
    mark("artwork");

    // 6. World and Scenarios (World Map, Scenarios, Neutral Encounters)
    if (campaign) {
        if (encounters)
            campaign->addWorkspaceTab(encounters, "Neutral encounters");
        workspaces_->addTab(campaign, "World and Scenarios");
    }

    // 7. Story and Cutscenes (Flow, Branches, Event rows, Cutscenes, Dialogue, Story Flags)
    if (storylineTabs) {
        if (auto cutscenes = editors.scenes = campaign->cutsceneEditor())
            if (auto dialogue = editors.dialogue = cutscenes->takeDialogueTab())
                storylineTabs->addTab(dialogue, "Dialogue");
        mark("storyline.dialogue");
        storylineTabs->addTab(
            editors.flags = new StoryFlagsEditor(
                project_.get(), undo_, [this] { updateStatus(); },
                [this](const EditLocation &loc) { navigateTo(loc); }),
            "Story Flags");
        mark("storyline.flags");
        workspaces_->addTab(storylineTabs, "Story and Cutscenes");
    }
    mark("storyline");

    // 8. Names and Descriptions (top-level naming & descriptions hub)
    if (rev0) {
        workspaces_->addTab(
            editors.names = new NamesTextEditor(
                project_.get(), undo_, [this] { updateStatus(); }, nullptr,
                [this](const EditLocation &loc) { navigateTo(loc); }),
            "Names and Descriptions");
    }
    mark("namesText");

    // 9. Rules and Balance
    workspaces_->addTab(
        editors.tools = new ToolsEditor(project_.get(), undo_, [this] { updateStatus(); }, nullptr, !rev0),
        "Rules and Balance");
    if (!rev0) {
        editors.names = editors.tools->names();
        editors.movement = editors.tools->movementTypes();
    }
    mark("tools");

    // 9. Playtest and Saves
    if (rev0) {
        auto playtestWorkspace = new QTabWidget;
        playtestWorkspace->setObjectName("playtestWorkspace");
        auto testing = editors.testing = new TestingEditor(project_->rom().sourcePath(), nullptr, true);
        playtestWorkspace->addTab(testing, "Quick Playtest");
        auto save = editors.save = new SaveEditor(project_.get());
        undoGroup_->addStack(save->undoStack());
        connect(save, &SaveEditor::changed, this, &MainWindow::updateStatus);
        playtestWorkspace->addTab(save, "Save and Army Editor");
        connect(playtestWorkspace, &QTabWidget::currentChanged, this,
                &MainWindow::updateActiveUndoStack);
        workspaces_->addTab(playtestWorkspace, "Playtest and Saves");
        if (auto cutscenes = editors.scenes)
            cutscenes->setSaveProvider([save]() -> const SaveDocument * {
                return save->document() ? &*save->document() : nullptr;
            });
        testing->setProjectRevision(projectRevision_, false);
        testBuildLock_.reset();
        const auto sourceId = QString::fromLatin1(project_->runtimeRom().sha256Hex().left(16));
        testBuildSettingsKey_ = "testing/buildPath/" + sourceId;
        const auto defaultPath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
            "/Testing/ROMs/" + sourceId + "/" + QFileInfo(project_->rom().sourcePath()).fileName();
        testBuildPath_ = QSettings().value(testBuildSettingsKey_, defaultPath).toString();
        testing->setBuildPath(testBuildPath_);
        connect(testing, &TestingEditor::testProjectRequested, this, &MainWindow::buildForTesting);
        connect(testing, &TestingEditor::assignmentFinished, this, [this](const QString &message) {
            statusBar()->showMessage(message, 8000);
        });
        connect(testing, &TestingEditor::buildLocationRequested, this, [this, testing] {
            if (loading_) return;
            const auto path = QFileDialog::getSaveFileName(this, "Choose the reusable test ROM location",
                testBuildPath_, "N64 ROM (*.v64 *.z64 *.n64)");
            if (path.isEmpty()) return;
            if (QFileInfo(path).canonicalFilePath() == QFileInfo(project_->rom().sourcePath()).canonicalFilePath()) {
                report("Choose a test output different from the source ROM.");
                return;
            }
            testBuildLock_.reset();
            testBuildPath_ = path;
            QSettings().setValue(testBuildSettingsKey_, path);
            testing->setBuildPath(path);
        });
        if (auto scenario = campaign->scenarioEditor())
            scenario->testScenario = [this](int key) { navigateTo({"playtest", key}); };
        connect(testing, &TestingEditor::editDefaultArmy, this,
                [this, playtestWorkspace, save, testing](const QByteArray &bytes) {
                    auto returnToTesting = [this, playtestWorkspace, testing] {
                        workspaces_->setCurrentWidget(playtestWorkspace);
                        playtestWorkspace->setCurrentWidget(testing);
                    };
                    if (save->editDefaultArmy(
                            bytes,
                            [testing, returnToTesting](const QByteArray &army) {
                                testing->setDefaultArmy(army);
                                returnToTesting();
                            },
                            returnToTesting)) {
                        workspaces_->setCurrentWidget(playtestWorkspace);
                        playtestWorkspace->setCurrentWidget(save);
                    }
                });
    }
    mark("playtest");
    for (auto drafts : workspaces_->findChildren<PendingEdits *>())
        connect(drafts, &PendingEdits::changed, this, &MainWindow::updateStatus);
    for (int i = 0; i < workspaces_->count(); ++i)
        workspaces_->setTabToolTip(i, workspaces_->tabText(i));
    registerWorkspaces(editors);
    recordWorkspace();
    buildNavigateMenu();
    updateStatus();
    mark("finalize");
    if (prof)
        std::fprintf(stderr, "[profile] installProject.TOTAL=%lldms\n", totalTimer.elapsed());
}
void MainWindow::updateUndoLabels() {
    const auto stack = undoGroup_->activeStack();
    auto field = qobject_cast<QLineEdit *>(localUndoField_.data());
    auto text = qobject_cast<QPlainTextEdit *>(localUndoField_.data());
    const bool local = stack && ((field && !field->isReadOnly()) || (text && !text->isReadOnly()));
    const QString scope = local ? "Local draft" : stack == undo_ ? "Project" : "Save document";
    undoTarget_->setText(stack ? scope + " Undo" : "Save Undo paused for pending squad edits");
    undoAction_->setToolTip(local ? "Undo typing in the current field."
                            : stack == undo_ ? "Project history retains up to 128 operations."
                                             : "Undo the last edit to the save document.");
    auto label = [&](const QString &command) {
        return local || command.isEmpty() ? scope : scope + " · " + command;
    };
    undoAction_->setText("&Undo " + label(undoGroup_->undoText()));
    redoAction_->setText("&Redo " + label(undoGroup_->redoText()));
    undoAction_->setEnabled(local ? (field ? field->isUndoAvailable() : text->document()->isUndoAvailable())
                                  : undoGroup_->canUndo());
    redoAction_->setEnabled(local ? (field ? field->isRedoAvailable() : text->document()->isRedoAvailable())
                                  : undoGroup_->canRedo());
}

void MainWindow::updateActiveUndoStack() {
    auto activePage = workspaces_->currentWidget();
    while (auto subTabs = qobject_cast<QTabWidget *>(activePage))
        activePage = subTabs->currentWidget();
    const auto save = qobject_cast<SaveEditor *>(activePage);
    undoGroup_->setActiveStack(
        save ? (save->hasPendingUnitEdits() ? nullptr : save->undoStack()) : undo_);
}
void MainWindow::addRecordWorkspace(Table table, const QString &title) {
    workspaces_->addTab(createRecordWorkspace(table), title);
}
QWidget *MainWindow::createRecordWorkspace(Table table) {
    auto page = new QWidget;
    auto layout = new QVBoxLayout(page);
    auto search = new QLineEdit;
    search->setPlaceholderText("Search names, IDs, and values…");
    search->setObjectName(tableKey(table) + "Search");
    search->setClearButtonEnabled(true);
    auto searchRow = new QHBoxLayout;
    searchRow->addWidget(search, 1);
    auto exportCsv = new QPushButton("Export CSV…");
    exportCsv->setObjectName(tableKey(table) + "ExportCsv");
    exportCsv->setToolTip("Export the filtered rows and visible columns in this table.");
    searchRow->addWidget(exportCsv);
    layout->addLayout(searchRow);
    auto split = new QSplitter;
    layout->addWidget(split);
    auto grid = new QTableView;
    grid->setObjectName(tableKey(table) + "Table");
    grid->setAlternatingRowColors(true);
    grid->setSelectionBehavior(QAbstractItemView::SelectItems);
    grid->setSelectionMode(QAbstractItemView::ExtendedSelection);
    grid->setSortingEnabled(true);
    grid->verticalHeader()->hide();
    auto model = new RecordModel(project_.get(), table, undo_, page);
    connect(model, &RecordModel::editRejected, this, &MainWindow::report);
    if (table == Table::Classes || table == Table::Items)
        grid->setItemDelegateForColumn(1, new ClassNameDelegate(grid));
    class ActiveRecords final : public QSortFilterProxyModel {
    public: Project *project;Table table;
        ActiveRecords(Project *p,Table t,QObject *parent):QSortFilterProxyModel(parent),project(p),table(t){}
        bool filterAcceptsRow(int row,const QModelIndex &parent)const override {
            return !project->contentDeleted(tableKey(table),row) && QSortFilterProxyModel::filterAcceptsRow(row,parent);
        }
    };
    auto proxy = new ActiveRecords(project_.get(),table,page);
    proxy->setSourceModel(model);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy->setFilterKeyColumn(-1);
    proxy->setSortRole(Qt::EditRole);
    grid->setModel(proxy);
    installTableTransfer(*grid);
    connect(exportCsv, &QPushButton::clicked, grid, [grid] { chooseTableCsv(*grid); });
    grid->setColumnWidth(0, 55);
    grid->setColumnWidth(1, 200);
    for (int i = 2; i < model->columnCount(); ++i)
        grid->setColumnWidth(i, 130);
    if (table == Table::Items) {
        const int statusColumn = model->weaponStatusColumn();
        grid->setItemDelegateForColumn(statusColumn, new WeaponStatusDelegate(grid));
        grid->setColumnWidth(statusColumn, 180);
        grid->horizontalHeader()->moveSection(statusColumn, 2);
    }
    QCheckBox *advancedConsumables = nullptr;
    if (table == Table::Consumables) {
        advancedConsumables = new QCheckBox("Advanced");
        advancedConsumables->setObjectName("consumablesAdvanced");
        searchRow->insertWidget(1, advancedConsumables);
        grid->resizeColumnsToContents();
        auto showAdvanced = [grid, table](bool advanced) {
            const auto &columns = fields(table);
            for (int i = 0; i < columns.size(); ++i)
                if (columns[i].group == "Advanced")
                    grid->setColumnHidden(i + 2, !advanced);
            grid->horizontalHeader()->setSectionResizeMode(
                1, advanced ? QHeaderView::Interactive : QHeaderView::Stretch);
            if (advanced)
                grid->resizeColumnToContents(1);
        };
        connect(advancedConsumables, &QCheckBox::toggled, grid, showAdvanced);
        showAdvanced(false);
    }
    split->addWidget(grid);
    auto inspector = new QWidget;
    inspector->setMinimumWidth(340);
    auto inspectorLayout = new QVBoxLayout(inspector);
    inspectorLayout->setContentsMargins(0, 0, 0, 0);
    auto inspectorHeader = new QHBoxLayout;
    inspectorLayout->addLayout(inspectorHeader);
    QComboBox *sections = nullptr;
    auto inspectorPages = new QStackedWidget;
    if (table == Table::Consumables) {
        inspectorHeader->addWidget(new QLabel("Effects"), 1);
    } else {
        sections = new QComboBox;
        sections->setObjectName(tableKey(table) + "InspectorSection");
        inspectorHeader->addWidget(sections, 1);
        connect(sections, &QComboBox::currentIndexChanged, inspectorPages,
                &QStackedWidget::setCurrentIndex);
    }
    inspectorLayout->addWidget(inspectorPages, 1);
    auto addInspectorPage = [sections, inspectorPages](QWidget *page, const QString &name) {
        inspectorPages->addWidget(page);
        if (sections)
            sections->addItem(name);
    };
    split->addWidget(inspector);
    split->setSizes({900, 390});
    if (table == Table::Consumables)
        split->setSizes({540, 700});
    auto selected = std::make_shared<int>(-1);
    QPushButton *editIcon = nullptr;
    QPushButton *renameConsumable = nullptr;
    if (table == Table::Consumables && project_->rom().revision() == 0) {
        renameConsumable = new QPushButton("Rename…");
        renameConsumable->setObjectName("consumablesRename");
        inspectorHeader->addWidget(renameConsumable);
        connect(renameConsumable, &QPushButton::clicked, page, [this, selected, model] {
            const int id = *selected;
            if (id < 1 || id >= 45)
                return;
            project_->loadNameTables();
            const int cap = project_->nameTables()->consumableCapacity(id);
            bool accepted = false;
            const QString cur = project_->record(Table::Consumables, id).name;
            const QString nextName = QInputDialog::getText(
                this, "Rename consumable",
                QString("In-game consumable name (up to %1 characters):").arg(cap),
                QLineEdit::Normal, cur, &accepted);
            if (!accepted || nextName == cur)
                return;
            model->setData(model->index(id, 1), nextName, Qt::EditRole);
        });
    }
    if ((table == Table::Items || table == Table::Consumables) && project_->rom().revision() == 0) {
        editIcon = new QPushButton("Edit icon…");
        editIcon->setObjectName(tableKey(table) + "EditIcon");
        inspectorHeader->addWidget(editIcon);
        connect(editIcon, &QPushButton::clicked, page, [this, table, selected] {
            if (*selected > 0)
                navigateTo({"icon", *selected | (table == Table::Consumables ? 0x200 : 0)});
        });
    }
    ClassSetup *setup = nullptr;
    if (table == Table::Classes && project_->hasClassData()) {
        setup = new ClassSetup(project_.get(), [this](const EditLocation &location) {
            auto back = findChild<QAction *>("returnToClassSetup");
            if (!back) {
                back = new QAction("Back to class setup", this);
                back->setObjectName("returnToClassSetup");
                auto button = new QPushButton;
                button->setObjectName("returnToClassSetupButton");
                statusBar()->addWidget(button);
                connect(button, &QPushButton::clicked, back, &QAction::trigger);
                connect(back, &QAction::triggered, this, [this, back] {
                    navigateTo({"classes", back->data().toInt(), -1, "section:Overview"});
                });
            }
            back->setData(location.id);
            back->setText("Back to " + project_->record(Table::Classes, location.id).name.simplified());
            back->setVisible(true);
            auto button = findChild<QPushButton *>("returnToClassSetupButton");
            button->setText(back->text() + " setup"); button->show();
            navigateTo(location);
        });
        auto scroll = new QScrollArea;
        scroll->setWidgetResizable(true); scroll->setWidget(setup);
        addInspectorPage(scroll, "Overview");
        watchProjectChanges(undo_, setup, Domain::Classes | Domain::Attacks | Domain::Items |
                                          Domain::Artwork | Domain::Names,
                            [setup, selected](const ProjectChangeSet &) { setup->selectClass(*selected); });
    }
    auto description = new DescriptionPanel(project_.get(), undo_, [this] { updateStatus(); });
    description->setObjectName(tableKey(table) + "DescriptionPanel");
    inspectorLayout->addWidget(description);
    auto actionDescriptions = std::make_shared<QMap<int, QPushButton *>>();
    auto actionId = [this, table, selected](int field) {
        if (*selected < 0 || *selected >= project_->records(table).size())
            return -1;
        int id = project_->value(table, *selected, field);
        if (table == Table::Classes && id == 255) {
            const int owner = u8(project_->record(table, *selected).bytes, 69);
            if (owner > 0 && owner < project_->records(table).size())
                id = project_->value(table, owner, field);
        }
        return id;
    };
    QPushButton *deleteRecord = nullptr;
    QPushButton *addClass = nullptr, *newClass = nullptr, *renameClass = nullptr,
                *addItem = nullptr, *newItem = nullptr, *renameItem = nullptr;
    if (table == Table::Classes && project_->hasClassData()) {
        addClass = new QPushButton("Copy class…");
        addClass->setObjectName("addClass");
        newClass = new QPushButton("New class…");
        newClass->setObjectName("newClass");
        auto actions = new QHBoxLayout;
        actions->addWidget(newClass);
        actions->addWidget(addClass);
        renameClass = new QPushButton("Rename class…");
        renameClass->setObjectName("renameClass");
        renameClass->setToolTip("Change the selected class's in-game name.");
        actions->addWidget(renameClass);
        deleteRecord=new QPushButton("Delete class");deleteRecord->setObjectName("deleteClass");actions->addWidget(deleteRecord);
        connect(deleteRecord,&QPushButton::clicked,page,[=,this]{if(*selected>=165)deleteCustomEntry(this,project_.get(),undo_,"classes",*selected);});
        actions->addStretch();
        layout->insertLayout(1, actions);
        connect(renameClass, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = *selected;
            if (id < 0 || id >= model->rowCount()) return;
            QDialog dialog(this);
            dialog.setObjectName("renameClassDialog");
            dialog.setWindowTitle("Rename class");
            dialog.resize(480, 270);
            auto body = new QVBoxLayout(&dialog);
            auto selectedClass = new QLabel(QString("Class %1 · %2")
                .arg(QString::number(id, 16).toUpper().rightJustified(2, '0'),
                     project_->record(Table::Classes, id).name.simplified()));
            selectedClass->setTextFormat(Qt::PlainText);
            selectedClass->setWordWrap(true);
            body->addWidget(selectedClass);
            auto label = new QLabel("In-game class name (up to two lines)");
            auto name = new QPlainTextEdit(decodeText(project_->classNameBytes(id)));
            name->setObjectName("renameClassName");
            name->setTabChangesFocus(true);
            label->setBuddy(name);
            body->addWidget(label);
            body->addWidget(name);
            auto error = new QLabel;
            error->setObjectName("renameClassError");
            error->setWordWrap(true);
            body->addWidget(error);
            auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
            body->addWidget(buttons);
            auto validate = [name, error, buttons] {
                try {
                    encodeClassName(name->toPlainText());
                    error->clear();
                    buttons->button(QDialogButtonBox::Save)->setEnabled(true);
                } catch (const Error &e) {
                    error->setText(QString::fromUtf8(e.what()));
                    buttons->button(QDialogButtonBox::Save)->setEnabled(false);
                }
            };
            connect(name, &QPlainTextEdit::textChanged, &dialog, validate);
            connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
            connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
                const auto index = model->index(id, 1);
                if (name->toPlainText() == index.data(Qt::EditRole).toString() ||
                    model->setData(index, name->toPlainText(), Qt::EditRole)) dialog.accept();
            });
            validate();
            name->selectAll();
            name->setFocus();
            if (dialog.exec() != QDialog::Accepted) return;
            auto index = proxy->mapFromSource(model->index(id, 1));
            if (!index.isValid()) {
                search->clear();
                index = proxy->mapFromSource(model->index(id, 1));
            }
            grid->setCurrentIndex(index);
            grid->scrollTo(index);
        });
        connect(newClass, &QPushButton::clicked, page, [this, model, proxy, grid, search] {
            bool accepted = false;
            const auto name =
                QInputDialog::getText(this, "New class",
                                      "New class name\nStarts with 1 HP and 1 in each base stat, "
                                      "no equipment, attacks or family."
                                      "\nCharacter compatibility starts as Male; this does not assign the Male family."
                                      "\nKnight artwork and animations are assigned initially; "
                                      "review them in the class Overview.",
                                      QLineEdit::Normal, "New class", &accepted);
            if (!accepted)
                return;
            const auto id = model->createClass(name);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
        connect(
            addClass, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
                if (*selected < 1)
                    return;
                QDialog dialog(this);
                dialog.setObjectName("copyClassDialog");
                dialog.setWindowTitle("Copy class");
                dialog.resize(440, 210);
                auto body = new QVBoxLayout(&dialog);
                auto nameLabel = new QLabel("New class name");
                auto nameEdit = new QLineEdit(
                    decodeText(project_->classNameBytes(*selected)).replace('\n', ' ') + " copy");
                nameEdit->setObjectName("copyClassName");
                nameLabel->setBuddy(nameEdit);
                body->addWidget(nameLabel);
                body->addWidget(nameEdit);
                auto promotable = new QCheckBox(
                    "Allow generic units to promote into this class (Class Change)");
                promotable->setObjectName("copyClassPromotable");
                promotable->setChecked(false);
                body->addWidget(promotable);
                auto hint = new QLabel(
                    "Leave unchecked for unique characters, bosses, or enemy-only variants so "
                    "generic soldiers cannot promote into them.");
                hint->setWordWrap(true);
                hint->setStyleSheet("color: #6a5233;");
                body->addWidget(hint);
                auto buttons =
                    new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
                connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
                connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
                body->addWidget(buttons);
                nameEdit->selectAll();
                nameEdit->setFocus();
                if (dialog.exec() != QDialog::Accepted)
                    return;
                const auto id =
                    model->appendClass(*selected, nameEdit->text(), promotable->isChecked());
                if (id >= 0) {
                    search->clear();
                    grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
                }
            });
    }
    if (table == Table::Items && project_->hasItemData()) {
        addItem = new QPushButton("Copy item…");
        addItem->setObjectName("addItem");
        addItem->setToolTip("Create a new item ID using the selected item's stats, description and "
                            "ROM artwork as a starting point.");
        auto actions = new QHBoxLayout;
        newItem = new QPushButton("New item…");
        newItem->setObjectName("newItem");
        newItem->setToolTip("Create a blank accessory with zero stats and no artwork or effects. "
                            "Set its equipment type and other fields after creation.");
        actions->addWidget(newItem);
        actions->addWidget(addItem);
        renameItem = new QPushButton("Rename item…");
        renameItem->setObjectName("renameItem");
        renameItem->setToolTip("Change the selected item's in-game name and font.");
        actions->addWidget(renameItem);
        deleteRecord=new QPushButton("Delete item");deleteRecord->setObjectName("deleteItem");actions->addWidget(deleteRecord);
        connect(deleteRecord,&QPushButton::clicked,page,[=,this]{if(*selected>=278)deleteCustomEntry(this,project_.get(),undo_,"items",*selected);});
        connect(renameItem, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            const int id = *selected;
            if (id < 0 || id >= model->rowCount()) return;
            const auto original = project_->itemNameBytes(id);
            QDialog dialog(this);
            dialog.setObjectName("renameItemDialog");
            dialog.setWindowTitle("Rename item");
            dialog.resize(460, 260);
            auto body = new QVBoxLayout(&dialog);
            auto title = new QLabel(QString("Item %1 · %2")
                .arg(QString::number(id, 16).toUpper().rightJustified(2, '0'),
                     decodeText(original).simplified()));
            title->setTextFormat(Qt::PlainText);
            title->setWordWrap(true);
            body->addWidget(title);
            auto form = new QFormLayout;
            auto name = new QPlainTextEdit(decodeText(original));
            name->setObjectName("renameItemName");
            name->setTabChangesFocus(true);
            name->setMaximumHeight(80);
            form->addRow("In-game name", name);
            auto font = new QComboBox;
            font->setObjectName("renameItemFont");
            font->addItem("Normal", int(ItemNameFont::Normal));
            font->addItem("Small", int(ItemNameFont::Small));
            font->setCurrentIndex(font->findData(int(itemNameFont(original))));
            form->addRow("In-game font", font);
            body->addLayout(form);
            auto help = new QLabel("Small fits more text and supports two lines. "
                                   "Normal uses one line. Up to 32 characters; space varies by game screen.");
            help->setWordWrap(true);
            body->addWidget(help);
            auto error = new QLabel;
            error->setObjectName("renameItemError");
            error->setWordWrap(true);
            body->addWidget(error);
            auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
            body->addWidget(buttons);
            auto validate = [=] {
                try {
                    if (name->toPlainText() != decodeText(original) ||
                        font->currentData().toInt() != int(itemNameFont(original)))
                        encodeItemName(name->toPlainText(), ItemNameFont(font->currentData().toInt()));
                    error->clear();
                    buttons->button(QDialogButtonBox::Save)->setEnabled(true);
                } catch (const Error &e) {
                    error->setText(QString::fromUtf8(e.what()));
                    buttons->button(QDialogButtonBox::Save)->setEnabled(false);
                }
            };
            connect(name, &QPlainTextEdit::textChanged, &dialog, validate);
            connect(font, &QComboBox::currentIndexChanged, &dialog, [=] {
                if (font->currentData().toInt() == int(ItemNameFont::Normal))
                    name->setPlainText(name->toPlainText().replace('\n', ' '));
                validate();
            });
            connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
            connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
                if (model->renameItem(id, name->toPlainText(), ItemNameFont(font->currentData().toInt())))
                    dialog.accept();
            });
            validate();
            name->selectAll();
            name->setFocus();
            if (dialog.exec() != QDialog::Accepted) return;
            auto index = proxy->mapFromSource(model->index(id, 1));
            if (!index.isValid()) {
                search->clear();
                index = proxy->mapFromSource(model->index(id, 1));
            }
            grid->setCurrentIndex(index);
            grid->scrollTo(index);
        });
        auto createType = new QPushButton("Create weapon type…");
        createType->setObjectName("createWeaponType");
        createType->setToolTip("Create a named weapon category. Classes can equip it when their default weapon uses this type.");
        actions->addWidget(createType);
        auto deleteType=new QPushButton("Delete weapon type…");deleteType->setObjectName("deleteWeaponType");actions->addWidget(deleteType);
        connect(deleteType,&QPushButton::clicked,page,[this]{showCustomContent(this,project_.get(),undo_,"weaponTypes");});
        connect(createType, &QPushButton::clicked, page, [this, model, selected, grid, proxy] {
            const int item = *selected;
            bool accepted = false;
            const auto name = QInputDialog::getText(this, "Create weapon type",
                QString("Weapon type name (for example, Golem Arms)\n"
                        "Classes accept weapons matching their default weapon's type.\n"
                        "For golem-only weapons, use a new item and make it the golem's default weapon.\n") +
                    (item >= 1 ? "The selected item will use this new type."
                               : "Choose this type on an item after creating it."),
                QLineEdit::Normal, {}, &accepted);
            if (!accepted) return;
            if (model->createWeaponType(name, item) >= 0 && item >= 1)
                grid->setCurrentIndex(proxy->mapFromSource(model->index(item, 1)));
        });
        connect(newItem, &QPushButton::clicked, page, [this, model, proxy, grid, search] {
            bool accepted = false;
            const auto name = QInputDialog::getText(this, "New item", "Item name",
                                                    QLineEdit::Normal, "New item", &accepted);
            if (!accepted)
                return;
            const int id = model->createItem(name);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
        actions->addStretch();
        layout->insertLayout(1, actions);
        connect(addItem, &QPushButton::clicked, page, [this, selected, model, proxy, grid, search] {
            if (*selected < 1)
                return;
            bool accepted = false;
            const auto name = QInputDialog::getText(
                this, "Copy item", "New item name", QLineEdit::Normal,
                project_->record(Table::Items, *selected).name.simplified() + " copy", &accepted);
            if (!accepted)
                return;
            const int id = model->appendItem(*selected, name);
            if (id >= 0) {
                search->clear();
                grid->setCurrentIndex(proxy->mapFromSource(model->index(id, 1)));
            }
        });
    }
    auto editors = std::make_shared<QVector<ValueEditor *>>();
    QLabel *datedPriceNote = nullptr;
    QLabel *zeroPriceNote = nullptr;
    QLabel *equipTypeImpactNote = nullptr;
    QLabel *multiWeaponNote = nullptr;
    QComboBox *equipmentLocks = nullptr;
    int equipmentLocksField = -1;
    QMap<QString, QFormLayout *> groups;
    for (int n = 0; n < fields(table).size(); ++n) {
        if (table == Table::Consumables) {
            editors->push_back(nullptr);
            continue;
        }
        const auto &f = fields(table)[n];
        if (!groups.contains(f.group)) {
            auto body = new QWidget;
            auto form = new QFormLayout(body);
            form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
            auto scroll = new QScrollArea;
            scroll->setWidgetResizable(true);
            scroll->setWidget(body);
            addInspectorPage(scroll, f.group);
            groups[f.group] = form;
        }
        if (f.offset < 4 && ((table == Table::Classes && project_->hasClassData()) ||
                             (table == Table::Items && project_->hasItemData()))) {
            if (!f.offset)
                groups[f.group]->addRow("Name address", new QLabel("Automatic — allocated during ROM export"));
            grid->setColumnHidden(n + 2, true);
            editors->push_back(nullptr);
            continue;
        }
        if (f.key == "fixedEquipment") {
            equipmentLocksField = n;
            equipmentLocks = new QComboBox;
            equipmentLocks->setObjectName("fixedEquipmentLocks");
            equipmentLocks->setMinimumContentsLength(18);
            equipmentLocks->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            const QStringList slotNames{"Weapon", "Body armor", "Off-hand", "Head / accessory"};
            for (int mask = 0; mask < 16; ++mask) {
                QStringList locked;
                for (int slot = 0; slot < slotNames.size(); ++slot)
                    if (mask & (1 << slot)) locked << slotNames[slot];
                equipmentLocks->addItem(mask == 0 ? "No slots locked" : mask == 15 ? "All slots locked"
                                                                                        : locked.join(" + "), mask);
            }
            groups[f.group]->addRow("Locked equipment slots", equipmentLocks);
            auto help = new QLabel("The player cannot replace the standard equipment in these slots. "
                                   "For example, Soldier locks Weapon + Body armor, keeping its Short Spear "
                                   "and Half Armor. Equipment type restrictions still apply to unlocked slots.");
            help->setWordWrap(true);
            groups[f.group]->addRow(help);
            connect(equipmentLocks, &QComboBox::activated, page, [=] {
                if (*selected < 0) return;
                const int before = model->index(*selected, n + 2).data(Qt::EditRole).toInt();
                // The control changes only the four known slot bits.
                model->setData(model->index(*selected, n + 2),
                               (before & ~15) | equipmentLocks->currentData().toInt(), Qt::EditRole);
            });
            editors->push_back(nullptr);
            continue;
        }
        auto editor = new ValueEditor(f, project_->catalog(), [model, selected, n](int value) {
            if (*selected >= 0)
                model->setData(model->index(*selected, n + 2), value, Qt::EditRole);
        });
        if (table==Table::Classes && f.key=="moveType" && !project_->rom().revision()) {
            editor->setObjectName("classMovementType");
            editor->setCreateChoice("New movement type…", [this,model,selected,page] {
                if (*selected<0) return;
                const int copyFrom=u8(project_->record(Table::Classes,*selected).bytes,44);
                if (auto request=requestMovementType(page,*project_,copyFrom))
                    model->createMovementType(request->name,request->copyFrom,request->baseSpeed,*selected);
            });
        }
        editor->setEnabled(false);
        editors->push_back(editor);
        groups[f.group]->addRow(f.label, editor);
        if (table == Table::Items && f.key == "equipType") {
            auto info = new QLabel;
            equipTypeImpactNote = info;
            info->setObjectName("itemEquipTypeImpactNote");
            info->setWordWrap(true);
            info->hide();
            groups[f.group]->addRow(info);
        }
        if (table == Table::Items && f.key == "price") {
            auto info = new QLabel("Annihilation’s shop price depends on the campaign date. Check it in Shops → Purchase preview.");
            datedPriceNote = info;
            info->setObjectName("datedShopPriceNote");
            info->setWordWrap(true);
            groups[f.group]->addRow(info);
            auto zero = new QLabel("Warning: 0 Goth items crash the game if stocked in a shop (divide by zero).");
            zeroPriceNote = zero;
            zero->setObjectName("zeroShopPriceWarning");
            zero->setWordWrap(true);
            zero->setStyleSheet("color: #c62828; font-weight: 600;");
            zero->hide();
            groups[f.group]->addRow(zero);
        }
        if (table == Table::Classes && f.key == "equipment3") {
            auto info = new QLabel;
            multiWeaponNote = info;
            info->setObjectName("classMultiWeaponNote");
            info->setWordWrap(true);
            info->setStyleSheet("color: #b45309; font-weight: 600;");
            info->hide();
            groups[f.group]->addRow(info);
        }
        if (table == Table::Items && f.key == "grade") {
            auto help = new QLabel(
                "0 blocks selection in the Equip menu (used by special default gear). "
                "Retail examples: Sonic Blade 0, Short Sword 1, Ji'ylga's Bow 10. "
                "Positive values appear to behave alike; new items default to 1.");
            help->setWordWrap(true);
            groups[f.group]->addRow(help);
        }
        if (f.key == "classCopyMatch") {
            auto help = new QLabel(
                "<p><b>Default class and identity anchor</b><br>"
                "Sets the current class used when a character is created.</p>"
                "<p>A nonzero value also keeps the character's original class identity during manual class "
                "changes. Only their current class changes. With <b>0 - Same as this class</b>, new characters "
                "start in this class, but a later manual class change replaces both class IDs.</p>"
                "<p><b>Asnabel example (IDs in hex)</b><br>"
                "<b>76</b> is Asnabel's special Berserker class record. The standard Berserker class "
                "is <b>06</b>. His identity stays tied to his special record.<br>"
                "Starts as Berserker: identity <b>76</b>, current class <b>76</b>.<br>"
                "Changes to Knight: identity <b>76</b>, current class <b>05</b>.<br>"
                "Returns to Berserker: his existing class-menu mapping restores current class <b>76</b>.</p>"
                "<p>When current class matches this setting, supported class and appearance lookups use "
                "this class's own record; otherwise they use the current class. Ordinary level-up growth "
                "comes directly from the current class.</p>"
                "<p>Changing this default does not rewrite existing characters' stored class IDs.</p>");
            help->setObjectName("defaultCurrentClassHelp");
            help->setTextFormat(Qt::RichText);
            help->setWordWrap(true);
            help->setTextInteractionFlags(Qt::TextSelectableByMouse);
            groups[f.group]->addRow(help);
        }
        if (f.choices == "ACTION_NAMES") {
            auto edit = new QPushButton("Description…");
            edit->setObjectName(f.key + "Description");
            editor->layout()->addWidget(edit);
            actionDescriptions->insert(n, edit);
            connect(edit, &QPushButton::clicked, page, [this, page, actionId, n] {
                editDescription(page, project_.get(), undo_, "actions", actionId(n),
                                [this] { updateStatus(); });
            });
        }
    }
    QComboBox *weaponStatus = nullptr;
    QLabel *weaponStatusHelp = nullptr;
    if (table == Table::Items) {
        weaponStatus = new QComboBox;
        weaponStatus->setObjectName("weaponStatusOnHit");
        for (int value : {0, WeaponStatus::poison, 2, 4, 8, WeaponStatus::powerUp, WeaponStatus::powerDown})
            weaponStatus->addItem(WeaponStatus::name(value), value);
        weaponStatusHelp = new QLabel;
        weaponStatusHelp->setObjectName("weaponStatusHelp");
        weaponStatusHelp->setWordWrap(true);
        groups["Stats"]->insertRow(0, "Status effect on hit", weaponStatus);
        groups["Stats"]->insertRow(1, weaponStatusHelp);
        connect(weaponStatus, &QComboBox::activated, page, [model, selected, weaponStatus] {
            if (*selected < 1) return;
            model->setData(model->index(*selected, model->weaponStatusColumn()),
                           weaponStatus->currentData(), Qt::EditRole);
        });
    }
    LeaderAffinityEditor *leaderAffinity = nullptr;
    if (table == Table::Classes && groups.contains("Combat")) {
        leaderAffinity = new LeaderAffinityEditor(project_.get(), undo_, [this] { updateStatus(); });
        groups["Combat"]->addRow(leaderAffinity);
    }
    QLabel *uniqueName = nullptr;
    QPushButton *choosePersonalName = nullptr;
    if (table == Table::Classes && project_->hasClassData()) {
        uniqueName = new QLabel; uniqueName->setObjectName("classUniqueName");
        auto row = new QWidget; auto line = new QHBoxLayout(row); line->setContentsMargins(0,0,0,0);
        line->addWidget(uniqueName, 1);
        choosePersonalName = new QPushButton("Choose…"); choosePersonalName->setObjectName("choosePersonalName");
        line->addWidget(choosePersonalName);
        groups["Identity"]->insertRow(0,"Unique Name",row);
        auto help = new QLabel("Sets the personal name given to newly created characters using this identity class.");
        help->setWordWrap(true); groups["Identity"]->insertRow(1,help);
        connect(choosePersonalName, &QPushButton::clicked, page, [=, this] {
            if (*selected < 0) return;
            if (const auto choice=pickPersonalName(page,*project_,*selected))
                model->setPersonalName(*selected,choice->id,choice->newName);
        });
    }
    PromotionEditor *promotion = nullptr;
    ConsumableEditor *effects = nullptr;
    if (table == Table::Consumables) {
        if (project_->consumableEffects()) {
            effects = new ConsumableEditor(project_.get(), undo_, [this] { updateStatus(); });
            connect(advancedConsumables, &QCheckBox::toggled, effects, &ConsumableEditor::setAdvancedVisible);
            auto scroll = new QScrollArea;
            scroll->setWidgetResizable(true);
            scroll->setFrameShape(QFrame::NoFrame);
            scroll->setWidget(effects);
            addInspectorPage(scroll, "Effects");
        } else {
            auto unavailable = new QLabel("Effect editing is unavailable for this ROM.");
            unavailable->setWordWrap(true);
            unavailable->setAlignment(Qt::AlignTop | Qt::AlignLeft);
            addInspectorPage(unavailable, "Effects");
        }
    }
    if (table == Table::Classes) {
        promotion = new PromotionEditor(project_.get(), undo_, [this] { updateStatus(); }, nullptr, true);
        connect(promotion, &PromotionEditor::promotionClassRequested, this, [this, promotion](int id) {
            navigateTo({"classes", id, -1, "section:Promotion"});
            promotion->showOwnEntry();
        });
        connect(promotion, &PromotionEditor::editFamilyIconRequested, this,
                [this](int family, int icon, bool create) {
                    navigateTo({"categoryIcon", icon, family, create ? "create" : "family"});
                });
        auto scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setWidget(promotion);
        addInspectorPage(scroll, "Promotion");
    }
    auto refresh = [this, table, selected, editors, datedPriceNote, zeroPriceNote, equipTypeImpactNote, multiWeaponNote,
                    promotion, effects, model, addClass, newClass,
                    addItem, newItem, renameClass, renameItem, renameConsumable, description, actionDescriptions, actionId, setup,
                    weaponStatus, weaponStatusHelp, equipmentLocks, equipmentLocksField, leaderAffinity, uniqueName, choosePersonalName, deleteRecord, editIcon] {
        if (datedPriceNote) datedPriceNote->setVisible(*selected == 250);
        if (zeroPriceNote) {
            const bool showZero = *selected >= 1 && *selected != 250 &&
                                  *selected < project_->records(Table::Items).size() &&
                                  u16(project_->record(Table::Items, *selected).bytes, 8) == 0;
            zeroPriceNote->setVisible(showZero);
        }
        if (equipTypeImpactNote) {
            if (*selected >= 1 && *selected < project_->records(Table::Items).size()) {
                QStringList users;
                for (const auto &cls : project_->records(Table::Classes)) {
                    if (cls.id <= 0 || project_->contentDeleted("classes", cls.id)) continue;
                    bool matched = false;
                    for (int slot = 0; slot < 4; ++slot)
                        if (u16(cls.bytes, 46 + slot * 2) == quint16(*selected)) matched = true;
                    if (matched) users << cls.name.simplified();
                }
                if (users.isEmpty()) {
                    equipTypeImpactNote->clear();
                    equipTypeImpactNote->hide();
                } else {
                    const int total = int(users.size());
                    const QString summary = total > 6
                        ? users.mid(0, 6).join(", ") + QString(", and %1 more").arg(total - 6)
                        : users.join(", ");
                    const auto &rec = project_->record(Table::Items, *selected);
                    const int origType = u8(rec.original, ItemData::equipmentTypeOffset);
                    const int curType = u8(rec.bytes, ItemData::equipmentTypeOffset);
                    const auto typeNames = project_->catalog()["EQUIP_TYPES"].toObject();
                    auto typeName = [&](int t) {
                        const auto n = typeNames[QString::number(t)].toString();
                        return n.isEmpty() ? QString("Type %1").arg(t) : n;
                    };
                    if (curType != origType) {
                        equipTypeImpactNote->setStyleSheet("color: #c62828; font-weight: 600;");
                        equipTypeImpactNote->setText(
                            QString("Warning: Equipment type changed from %1 to %2. This changes "
                                    "the allowed gear category for %3 class(es) that equip this "
                                    "item by default: %4.")
                                .arg(typeName(origType), typeName(curType))
                                .arg(total)
                                .arg(summary));
                    } else {
                        equipTypeImpactNote->setStyleSheet("");
                        equipTypeImpactNote->setText(
                            QString("Default gear for %1 class(es) (%2). Changing Equipment type "
                                    "changes what those classes can equip in that slot.")
                                .arg(total)
                                .arg(summary));
                    }
                    equipTypeImpactNote->show();
                }
            } else {
                equipTypeImpactNote->clear();
                equipTypeImpactNote->hide();
            }
        }
        if (multiWeaponNote) {
            if (*selected >= 1 && *selected < project_->records(Table::Classes).size()) {
                static const char *const slotLabels[] = {"Weapon", "Body", "Off-hand", "Head"};
                const auto &cls = project_->record(Table::Classes, *selected).bytes;
                const auto &items = project_->records(Table::Items);
                QStringList weaponSlots;
                for (int slot = 0; slot < 4; ++slot) {
                    const int itemId = u16(cls, 46 + slot * 2);
                    if (itemId >= 1 && itemId < items.size() &&
                        WeaponStatus::isWeapon(items[itemId].bytes)) {
                        weaponSlots << QString("%1 (%2)")
                                           .arg(slotLabels[slot], items[itemId].name.simplified());
                    }
                }
                if (weaponSlots.size() >= 2) {
                    multiWeaponNote->setText(
                        QString("Note: Multiple weapon slots equipped (%1). In battle, OB64 uses "
                                "only the first weapon slot (%2) for attack element and "
                                "status-on-hit effects; later weapon slots still grant stats and "
                                "resistances, but their element and status-on-hit will not apply.")
                            .arg(weaponSlots.join(", "), weaponSlots.first()));
                    multiWeaponNote->show();
                } else {
                    multiWeaponNote->clear();
                    multiWeaponNote->hide();
                }
            } else {
                multiWeaponNote->clear();
                multiWeaponNote->hide();
            }
        }
        if (deleteRecord) deleteRecord->setEnabled(*selected >= (table==Table::Classes?165:278) && !project_->contentDeleted(tableKey(table),*selected));
        if (newItem)
            newItem->setEnabled(project_->nextContentId("items",model->rowCount()) < ItemData::maximumCount);
        if (*selected >= model->rowCount())
            *selected = -1;
        if (editIcon)
            editIcon->setEnabled(*selected > 0 && !project_->contentDeleted(tableKey(table), *selected));
        if (renameConsumable)
            renameConsumable->setEnabled(*selected >= 1 && *selected < 45);
        if (uniqueName) {
            const auto names=project_->personalNames();
            const int id=*selected>=0?names.assignment(*selected):-1;
            uniqueName->setText(*selected<0?QString():id<0?"Random name":decodeText(names.names()[id]));
            choosePersonalName->setEnabled(*selected>=0);
        }
        if (setup) setup->selectClass(*selected);
        if (leaderAffinity) leaderAffinity->selectClass(*selected);
        description->selectDescription(tableKey(table), *selected < 0 ? -1 :
            table == Table::Classes ? Project::classDescriptionIndex(*selected) : *selected);
        if (addItem)
            addItem->setEnabled(*selected >= 1 && project_->nextContentId("items",model->rowCount()) < ItemData::maximumCount);
        if (renameClass)
            renameClass->setEnabled(*selected >= 0 &&
                                   (model->flags(model->index(*selected, 1)) & Qt::ItemIsEditable));
        if (renameItem)
            renameItem->setEnabled(*selected >= 0 &&
                                  (model->flags(model->index(*selected, 1)) & Qt::ItemIsEditable));
        if (newClass)
            newClass->setEnabled(project_->nextContentId("classes",model->rowCount()) < 256);
        if (addClass)
            addClass->setEnabled(*selected >= 1 && project_->nextContentId("classes",model->rowCount()) < 256);
        if (promotion)
            promotion->selectClass(*selected);
        if (effects)
            effects->selectConsumable(*selected);
        if (equipmentLocks) {
            const QSignalBlocker blocked(equipmentLocks);
            equipmentLocks->setEnabled(*selected >= 0 &&
                (model->flags(model->index(*selected, equipmentLocksField + 2)) & Qt::ItemIsEditable));
            equipmentLocks->setCurrentIndex(*selected >= 0
                ? equipmentLocks->findData(model->index(*selected, equipmentLocksField + 2).data(Qt::EditRole).toInt() & 15)
                : -1);
        }
        if (weaponStatus) {
            const QSignalBlocker blocked(weaponStatus);
            while (weaponStatus->count() > 7) weaponStatus->removeItem(7);
            const auto record = *selected >= 0 ? project_->record(Table::Items, *selected).bytes : QByteArray();
            const bool weapon = *selected >= 1 && WeaponStatus::isWeapon(record);
            const int status = record.isEmpty() ? 0 : u8(record, WeaponStatus::offset) & WeaponStatus::mask;
            if (weaponStatus->findData(status) < 0)
                weaponStatus->addItem("Existing combination: " + WeaponStatus::name(status), status);
            weaponStatus->setCurrentIndex(weaponStatus->findData(status));
            weaponStatus->setEnabled(weapon);
            weaponStatusHelp->setText(weapon
                ? "Applies after a physical hit if the target survives and is not immune. No extra chance roll. "
                  "Uses the first equipped weapon; casting a spell does not apply this effect. "
                  "Poison cannot replace another ailment. Choose None to remove the on-hit status."
                : "Select a weapon to give its physical hits a status effect. Armor and accessories do not apply on-hit effects.");
            if (weapon && (status & (WeaponStatus::powerUp | WeaponStatus::powerDown)))
                weaponStatusHelp->setText(weaponStatusHelp->text() +
                    "\n\nPower Up strengthens the target you hit; Power Down weakens that target. "
                    "Repeated hits stack changes to their baseline STR, VIT, INT, MEN, AGI, DEX and Luck. "
                    "Set the strength and see examples in Rules and Balance → Status effects. "
                    "HP is unchanged; the effect lasts for this battle.");
        }
        for (int n = 0; n < editors->size(); ++n) {
            auto editor = (*editors)[n];
            if (!editor) continue;
            editor->setEnabled(*selected >= 0 &&
                               (model->flags(model->index(*selected, n + 2)) & Qt::ItemIsEditable));
            editor->setChoices(project_->catalog());
            if (*selected >= 0)
                editor->setValue(project_->value(table, *selected, n));
        }
        for (auto it = actionDescriptions->cbegin(); it != actionDescriptions->cend(); ++it) {
            const int id = actionId(it.key());
            const bool valid = project_->textBanks().contains("actions") && id >= 0 &&
                id < project_->textBanks()["actions"].entries.size();
            it.value()->setEnabled(valid);
            it.value()->setToolTip(valid
                ? QString("Edit action %1 · %2. Shared by every class using this action.")
                    .arg(id).arg(project_->catalog()["ACTION_NAMES"].toObject()[QString::number(id)].toString())
                : "This action has no description record.");
        }
    };
    connect(grid->selectionModel(), &QItemSelectionModel::currentRowChanged, page,
            [proxy, selected, refresh](const QModelIndex &current) {
                *selected = current.isValid() ? proxy->mapToSource(current).row() : -1;
                refresh();
            });
    connect(search, &QLineEdit::textChanged, proxy, &QSortFilterProxyModel::setFilterFixedString);
    auto position = std::make_shared<QPoint>();
    auto selectedBeforeReset = std::make_shared<int>(-1);
    connect(model, &RecordModel::aboutToReplace, page, [=] {
        *selectedBeforeReset = *selected;
        *position = {grid->horizontalScrollBar()->value(), grid->verticalScrollBar()->value()};
    });
    connect(model, &RecordModel::replaced, page, [=] {
        if (*selectedBeforeReset >= 0 && model->rowCount())
            grid->setCurrentIndex(proxy->mapFromSource(
                model->index(std::min(*selectedBeforeReset, model->rowCount() - 1), 1)));
        grid->doItemsLayout();
        grid->horizontalScrollBar()->setValue(position->x());
        grid->verticalScrollBar()->setValue(position->y());
    });
    connect(model, &RecordModel::edited, page, [this, refresh] {
        refresh();
        updateStatus();
    });
    const auto recordDomains = table == Table::Classes ? Domain::Classes | Domain::Items | Domain::Attacks
                             : table == Table::Items ? Domain::Items | Domain::Classes
                                                     : Domain::Consumables | Domain::Items;
    watchProjectChanges(undo_, page, recordDomains | Domain::Names | Domain::Artwork,
                        [model, proxy, refresh](const ProjectChangeSet &) {
        proxy->invalidate();
        emit model->dataChanged(model->index(0,0),model->index(model->rowCount()-1,model->columnCount()-1));
        refresh();
    });
    if (table != Table::Consumables) {
        const auto showColumns = [=](const QString &group) {
            for (int i = 0; i < fields(table).size(); ++i)
                grid->setColumnHidden(i + 2, !group.isEmpty() && fields(table)[i].group != group);
            if (table == Table::Items)
                grid->setColumnHidden(model->weaponStatusColumn(), !group.isEmpty() && group != "Stats");
            const auto section = sections->findText(group);
            if (section >= 0)
                sections->setCurrentIndex(section);
        };
        auto columns = new QComboBox;
        columns->setObjectName(tableKey(table) + "ColumnView");
        columns->setToolTip("Choose the columns shown for every record in the list.");
        columns->addItem("All fields", "");
        for (auto group = groups.begin(); group != groups.end(); ++group)
            columns->addItem(group.key() + " columns", group.key());
        layout->insertWidget(1, columns);
        connect(columns, &QComboBox::currentIndexChanged, page,
                [=] { showColumns(columns->currentData().toString()); });
        columns->setCurrentIndex(columns->findData("Stats"));
    }
    if (setup) sections->setCurrentIndex(sections->findText("Overview"));
    records_[tableKey(table)] = {grid, search, sections, promotion, effects};
    grid->selectRow(1);
    return page;
}
void MainWindow::openProject() {
    if (loading_)
        return;
    if (!project_) {
        report("Open a ROM before opening a project.");
        return;
    }
    auto path = QFileDialog::getOpenFileName(this, "Load project file", {},
                                             "Lordly projects (*.lcproject *.json);;All files (*)");
    if (path.isEmpty())
        return;
    try {
        openProjectFile(path);
    } catch (const std::exception &e) {
        report(QString::fromUtf8(e.what()));
    }
}
bool MainWindow::openProjectFile(const QString &path) {
    if (loading_ || !project_ || !confirmDiscard()) return false;
    const auto object = Project::readProject(path);
    auto sourcePolicy = Project::SourcePolicy::RequireMatch;
    const auto sourceHash = object.value("sourceSha256").toString().toLatin1().toLower();
    if (object.value("format") == "LordlyCaliberProject" && object.value("version").toInt() == 1 &&
        sourceHash.size() == 64 && QByteArray::fromHex(sourceHash).toHex() == sourceHash &&
        sourceHash != project_->runtimeRom().sha256Hex()) {
        QMessageBox choice(QMessageBox::Warning, "Project uses a different ROM",
                           "Import this project's saved edits into the ROM you have open?",
                           QMessageBox::Cancel, this);
        choice.setObjectName("projectSourceMismatch");
        choice.setTextFormat(Qt::PlainText);
        choice.setInformativeText(
            "Current ROM: " + QFileInfo(project_->runtimeRom().sourcePath()).fileName() +
            "\n\nThe original project ROM may contain edits that are not included in the project. "
            "Those edits will not be imported. Saved project edits replace the corresponding data in your ROM.");
        auto importButton = choice.addButton("Import into this ROM", QMessageBox::AcceptRole);
        importButton->setObjectName("importProjectIntoCurrentRom");
        choice.setDefaultButton(QMessageBox::Cancel);
        choice.exec();
        if (choice.clickedButton() != importButton) return false;
        sourcePolicy = Project::SourcePolicy::ImportIntoCurrentRom;
    }
    // Manifests identify the actual input ROM, including installed runtimes.
    auto next = Project::fromRom(project_->runtimeRom(), catalog_);
    next.loadTexts();
    if (next.rom().revision() == 0) {
        next.loadPromotion();
        next.loadShops();
        next.loadConsumableEffects();
        next.loadEncounters();
        next.loadScenarios();
        next.loadWorld();
    }
    if (object.value("format") == "LordlyCaliberProject")
        next.applyManifest(object, sourcePolicy);
    else
        next.importLegacy(object);
    auto warnings = next.importWarnings();
    installProject(std::move(next));
    projectLabel_ = QFileInfo(path).isDir() ? QDir(path).dirName() : QFileInfo(path).fileName();
    if (sourcePolicy == Project::SourcePolicy::ImportIntoCurrentRom) {
        undo_->resetClean();
        updateStatus();
        statusBar()->showMessage("Project imported into this ROM. Save the project to keep this ROM assignment.", 10000);
    }
    if (!warnings.isEmpty())
        report(warnings.join('\n'));
    return true;
}
void MainWindow::saveProject(bool archive) {
    saveProjectTo({}, archive);
}
Project MainWindow::activitySnapshot() const {
    auto snapshot = *project_;
    if (agentBaseline_) {
        QStringList actions;
        for (int i = std::max(0, undo_->cleanIndex()); i < undo_->index(); ++i)
            actions << undo_->command(i)->text();
        actions.removeDuplicates();
        recordAgentEdits(*agentBaseline_, snapshot, "CLI workspace", actions);
    }
    return snapshot;
}
bool MainWindow::saveProjectTo(QString path, bool archive) {
    if (loading_)
        return false;
    if (!project_) {
        report("Open a ROM first.");
        return false;
    }
    if (auto focus = focusWidget()) focus->clearFocus();
    if (!resolvePendingEdits(workspaces_, "saving the project",
                             [this](const EditLocation &where) { navigateTo(where); })) return false;
    const bool chooseProjectFile = path.isEmpty() && !archive;
    if (chooseProjectFile) {
        QFileDialog dialog(this, "Save project file");
        dialog.setAcceptMode(QFileDialog::AcceptSave);
        dialog.setNameFilter("Lordly project (*.lcproject);;JSON project (*.json)");
        const auto name = QFileInfo(projectLabel_).completeBaseName();
        const auto ext = QFileInfo(projectLabel_).suffix().toLower();
        const bool keepJson = ext == "json";
        dialog.setDefaultSuffix(keepJson ? "json" : "lcproject");
        QObject::connect(&dialog, &QFileDialog::filterSelected, &dialog,
                         [&dialog](const QString &filter) {
                             dialog.setDefaultSuffix(filter.contains(".json") ? "json" : "lcproject");
                         });
        if (keepJson)
            dialog.selectNameFilter("JSON project (*.json)");
        dialog.selectFile((name.isEmpty() ? QString("project") : name) +
                          (keepJson ? ".json" : ".lcproject"));
        if (dialog.exec() != QDialog::Accepted)
            return false;
        path = dialog.selectedFiles().value(0);
        if (!path.isEmpty() && !path.endsWith(".lcproject", Qt::CaseInsensitive) &&
            !path.endsWith(".json", Qt::CaseInsensitive)) {
            report("Choose a filename ending in .lcproject or .json");
            return false;
        }
    } else if (path.isEmpty())
        path = QFileDialog::getSaveFileName(this, "Save sharing archive", {}, "Lordly project (*.lcproject)");
    if (path.isEmpty())
        return false;
    try {
        std::optional<Project> recorded;
        if (agentBaseline_)
            recorded.emplace(activitySnapshot());
        const auto &saved = recorded ? *recorded : *project_;
        if (archive)
            saved.saveArchive(path);
        else
            ProjectSaveTarget(path).save(saved);
        if (recorded) {
            project_->setAgentActivity(recorded->agentActivity());
            *agentBaseline_ = *project_;
        }
        undo_->setClean();
        projectLabel_ = QFileInfo(path).isDir() ? QDir(path).dirName() : QFileInfo(path).fileName();
        for (auto page : workspaces_->findChildren<QWidget *>("agentsPage"))
            if (auto agents = dynamic_cast<AgentsPage *>(page); agents && agents->isVisible())
                agents->refresh();
        clearRecovery();
        statusBar()->showMessage("Project saved", 5000);
        return true;
    } catch (const std::exception &e) {
        report(QString::fromUtf8(e.what()));
        return false;
    }
}
bool MainWindow::prepareBuild(const QString &action) {
    if (loading_ || !project_)
        return false;
    if (auto focus = focusWidget())
        focus->clearFocus();
    if (agentSession_) {
        int failedRow = -1;
        const auto error = EditStatusRegistry(workspaces_).applyAll(failedRow);
        if (!error.isEmpty())
            throw Error("Cannot export pending edits. " + error);
        if (!EditStatusRegistry(workspaces_).entries.isEmpty())
            throw Error("Resolve the remaining pending edits before exporting.");
    } else if (!resolvePendingEdits(workspaces_, action,
                                    [this](const EditLocation &where) { navigateTo(where); })) {
        return false;
    }
    updateStatus();
    return true;
}
void MainWindow::buildRom() {
    if (!prepareBuild("exporting the ROM"))
        return;
    ProjectReviewDialog review(*project_, {}, this);
    connect(&review, &ProjectReviewDialog::editRequested, this, &MainWindow::navigateTo);
    if (review.exec() != QDialog::Accepted)
        return;
    const auto path = QFileDialog::getSaveFileName(
        this, "Export rebuilt ROM", "Ogre Battle 64-edited." + project_->rom().extension(),
        "N64 ROM (*.v64 *.z64 *.n64)");
    if (!path.isEmpty())
        compileRom(path);
}
void MainWindow::buildForTesting(int choice) {
    auto testing = workspaces_->findChild<TestingEditor *>();
    if (!testing || loading_ || !project_)
        return;
    if (!prepareBuild("building and assigning a test save")) {
        testing->buildFailed(
            "Test cancelled. Resolve pending or invalid edits before seeding the ROM.");
        return;
    }
    if (!testBuildLock_) {
        if (!QDir().mkpath(QFileInfo(testBuildPath_).absolutePath())) {
            testing->buildFailed(
                "Cannot create the test ROM folder. Choose another Test ROM location.");
            return;
        }
        auto lock = std::make_shared<QLockFile>(testBuildPath_ + ".lordly-lock");
        if (!lock->tryLock()) {
            testing->buildFailed("Another editor is using this test ROM location. Close it or "
                                 "choose another location.");
            return;
        }
        testBuildLock_ = std::move(lock);
    }
    if (testing->currentProjectReady())
        testing->launchPrepared(choice);
    else
        compileRom(testBuildPath_, choice);
}
void MainWindow::compileRom(const QString &path, int testChoice) {
    const bool testingBuild = testChoice != -2;
    auto tools = qEnvironmentVariable("LORDLY_N64_TOOLCHAIN");
    if (tools.isEmpty())
        tools = QCoreApplication::applicationDirPath() + "/n64-toolchain";
    if (!QFileInfo::exists(tools + "/cc1.exe"))
        tools = QCoreApplication::applicationDirPath() + "/../../.local/n64-toolchain";
    loading_ = true;
    workspaces_->setEnabled(false);
    statusBar()->showMessage("Compiling and validating the ROM…");
    auto progress = new RomBuildDialog(path, this);
    progress->setAttribute(Qt::WA_DeleteOnClose);
    connect(progress, &RomBuildDialog::reviewRequested, this, [this] {
        ProjectReviewDialog review(*project_, {}, this);
        connect(&review, &ProjectReviewDialog::editRequested, this, &MainWindow::navigateTo);
        review.exec();
    });
    connect(progress, &RomBuildDialog::testRequested, this, [this] {
        navigateTo({"playtest", -1, -1, "existingRom"});
    });
    progress->show();
    const auto notify = progress->progressCallback();
    struct Result {
        QString error;
        QByteArray digest;
        bool brokenReferences = false;
    };
    auto watcher = new QFutureWatcher<Result>(this);
    connect(watcher, &QFutureWatcher<Result>::finished, this,
            [this, watcher, progress, path, revision = projectRevision_, testChoice, testingBuild] {
                const auto result = watcher->result();
                watcher->deleteLater();
                loading_ = false;
                workspaces_->setEnabled(true);
                auto testing = workspaces_->findChild<TestingEditor *>();
                if (!result.error.isEmpty()) {
                    qWarning().noquote() << result.error;
                    progress->finish(result.error, false, result.brokenReferences);
                    statusBar()->showMessage("ROM build failed");
                    if (testingBuild && testing) {
                        testing->buildFailed(
                            "Build failed; no save was assigned and Project64 was not launched. " +
                            result.error);
                        statusBar()->showMessage("Test build failed");
                    }
                } else if (testingBuild && testing) {
                    progress->finish();
                    progress->accept(); // Continue Test mission without another confirmation.
                    testing->useTestBuild(path, revision, result.digest, testChoice);
                    statusBar()->showMessage("Test ROM built. Assigning the selected save…");
                } else {
                    if (testing)
                        testing->useExport(path, revision, result.digest);
                    progress->finish({}, testing != nullptr);
                    statusBar()->showMessage("ROM exported successfully", 5000);
                }
            });
    watcher->setFuture(
        QtConcurrent::run([project = *project_, path, tools, testingBuild, notify, lock = testBuildLock_] {
            try {
                if (testingBuild) {
                    QStringList errors;
                    for (const auto &issue : exportIssues(project))
                        if (issue.blocking)
                            errors << issue.message;
                    if (!errors.isEmpty())
                        return Result{errors.join('\n'), {}, true};
                }
                QTemporaryDir work(QStandardPaths::writableLocation(QStandardPaths::TempLocation) +
                                   "/lordly-build-XXXXXX");
                if (!work.isValid())
                    throw Error("Cannot create build workspace");
                const auto result = rebuild(project, tools, work.path(), notify);
                const auto digest = sha256(result.image);
                exportRom(project, result, path, notify);
                return Result{{}, digest};
            } catch (const std::exception &e) {
                return Result{QString::fromUtf8(e.what()), {}};
            }
        }));
}
void MainWindow::updateStatus() {
    const int draftCount = EditStatusRegistry(workspaces_).entries.size();
    if (auto testing = workspaces_->findChild<TestingEditor *>())
        testing->setProjectRevision(projectRevision_, draftCount > 0);
    pendingAction_->setVisible(draftCount > 0);
    pendingAction_->setEnabled(draftCount > 0 && !loading_);
    pendingAction_->setText(QString("Pending changes (%1)").arg(draftCount));
    pendingAction_->setIconText(QString("Pending (%1)").arg(draftCount));
    findChild<QAction *>("reviewProjectChanges")->setEnabled(bool(project_));
    updateNavigation();
    if (quickNavigateAction_)
        quickNavigateAction_->setEnabled(bool(project_) && !loading_);
    const QString ver = QCoreApplication::applicationVersion().isEmpty()
                            ? QStringLiteral(LORDLY_VERSION)
                            : QCoreApplication::applicationVersion();
    summary_->setText(project_ ? QString("  v%1  ·  US Rev %2  ·  %3 changed records")
                                     .arg(ver)
                                     .arg(project_->rom().revision())
                                     .arg(project_->changedRecords())
                               : QString("  v%1  ·  No ROM loaded").arg(ver));
    updateActiveUndoStack();
    const auto save = workspaces_->findChild<SaveEditor *>();
    setWindowModified(draftCount || !undo_->isClean() || (save && save->modified()));
    setWindowTitle(QString("Lordly Caliber v%1[*] · %2")
                       .arg(ver, project_ ? project_->rom().title() : "Native Editor"));
}
} // namespace lordly
