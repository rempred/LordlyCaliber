#include "app/main_window.h"
#include "app/agents_page.h"
#include "app/change_report_dialog.h"
#include "app/code_patch_dialog.h"
#include "app/custom_content.h"
#include "app/pending_edits.h"
#include "app/save_editor.h"
#include "app/table_transfer.h"
#include "app/testing_editor.h"
#include <QAbstractScrollArea>
#include <QAbstractSpinBox>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QLockFile>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSizePolicy>
#include <QStatusBar>
#include <QStyleOptionTab>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QToolBar>
#include <QUndoGroup>
#include <QUndoStack>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>

namespace lordly {
namespace {
// Keep full tabText values for shortcuts, automation and accessibility.
class WorkspaceTabs final : public QTabWidget {
    class Bar final : public QTabBar {
        enum class LabelTier { Full, Medium, Compact };
        QString mediumTitle(int index) const {
            static const QMap<QString, QString> titles{
                {"Attacks and Effects", "Attacks"}, {"Items and Shops", "Items"},
                {"Combat Animations", "Animations"}, {"Sprites and Portraits", "Art"},
                {"World and Scenarios", "World"}, {"Story and Cutscenes", "Story"},
                {"Names and Descriptions", "Text"}, {"Audio", "Audio"},
                {"Rules and Balance", "Rules"}, {"Playtest and Saves", "Playtest"}};
            const auto title = tabText(index);
            return titles.value(title, title);
        }
        QString compactTitle(int index) const {
            static const QMap<QString, QString> titles{
                {"Attacks and Effects", "Attacks"}, {"Items and Shops", "Items"},
                {"Combat Animations", "Anim"}, {"Sprites and Portraits", "Art"},
                {"World and Scenarios", "World"}, {"Story and Cutscenes", "Story"},
                {"Names and Descriptions", "Text"}, {"Audio", "Audio"},
                {"Rules and Balance", "Rules"}, {"Playtest and Saves", "Play"}};
            const auto title = tabText(index);
            return titles.value(title, title);
        }
        int hostWidth() const {
            return parentWidget() ? parentWidget()->width() : width();
        }
        int uniformTabWidth(bool minimum, int index = -1) const {
            const int n = count();
            if (n <= 0)
                return 80;
            int minW = 0;
            int medW = 0;
            for (int i = 0; i < n; ++i) {
                minW = std::max(minW, fontMetrics().horizontalAdvance(compactTitle(i)) + 18);
                medW = std::max(medW, fontMetrics().horizontalAdvance(mediumTitle(i)) + 18);
            }
            if (minimum)
                return minW;
            const int hostW = hostWidth();
            if (hostW > 0) {
                if (hostW <= minW * n)
                    return minW;
                const int base = hostW / n;
                const int rem = hostW % n;
                return base + (index >= 0 && index < rem ? 1 : 0);
            }
            return std::max(minW, medW);
        }
        LabelTier activeLabelTier(int tabWidth) const {
            const int n = count();
            bool allFull = true;
            bool allMedium = true;
            for (int i = 0; i < n; ++i) {
                if (fontMetrics().horizontalAdvance(tabText(i)) + 18 > tabWidth)
                    allFull = false;
                if (fontMetrics().horizontalAdvance(mediumTitle(i)) + 18 > tabWidth)
                    allMedium = false;
            }
            if (allFull)
                return LabelTier::Full;
            if (allMedium)
                return LabelTier::Medium;
            return LabelTier::Compact;
        }
        QSize minimumTabSizeHint(int index) const override {
            auto size = QTabBar::tabSizeHint(index);
            size.setWidth(uniformTabWidth(true, index));
            return size;
        }
        QSize tabSizeHint(int index) const override {
            auto size = QTabBar::tabSizeHint(index);
            size.setWidth(uniformTabWidth(false, index));
            return size;
        }
        void initStyleOption(QStyleOptionTab *option, int index) const override {
            QTabBar::initStyleOption(option, index);
            const int tabW = option->rect.width() > 0 ? option->rect.width() : uniformTabWidth(false);
            const auto tier = activeLabelTier(tabW);
            if (tier == LabelTier::Medium)
                option->text = mediumTitle(index);
            else if (tier == LabelTier::Compact)
                option->text = compactTitle(index);
        }

      public:
        void invalidateTabLayout() {
            // QTabBar caches tabSizeHint() until layoutDirty is set; toggling expanding forces
            // immediate recomputation of all tab rects on host resize/maximize.
            setExpanding(false);
            setExpanding(true);
            updateGeometry();
        }
    };

  public:
    explicit WorkspaceTabs(QWidget *parent) : QTabWidget(parent) {
        auto bar = new Bar;
        bar->setObjectName("workspaceNavigation");
        bar->setDrawBase(false);
        bar->setExpanding(true);
        setTabBar(bar);
    }

  protected:
    void relayoutTabs() {
        if (auto *bar = static_cast<Bar *>(tabBar()))
            bar->invalidateTabLayout();
        QEvent ev(QEvent::LayoutRequest);
        QCoreApplication::sendEvent(this, &ev);
    }
    void resizeEvent(QResizeEvent *event) override {
        if (auto *bar = static_cast<Bar *>(tabBar()))
            bar->invalidateTabLayout();
        QTabWidget::resizeEvent(event);
    }
    void showEvent(QShowEvent *event) override {
        if (auto *bar = static_cast<Bar *>(tabBar()))
            bar->invalidateTabLayout();
        QTabWidget::showEvent(event);
    }
    void tabInserted(int index) override {
        QTabWidget::tabInserted(index);
        relayoutTabs();
    }
    void tabRemoved(int index) override {
        QTabWidget::tabRemoved(index);
        relayoutTabs();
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
        if (workspaces_->currentIndex() >= 0)
            qInfo().noquote() << "Workspace:" << workspaces_->tabText(workspaces_->currentIndex());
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
        if (project_)
            showCodePatches(this, *project_, *undo_);
    }))->setObjectName("showProjectCodePatches");
    (agentAction_ = file->addAction("CLI && agent activity…", this, [this] {
        if (!project_)
            return;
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
    edit->addAction("Delete custom content…", this, [this] {
        if (project_)
            showCustomContent(this, project_.get(), undo_);
    });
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
    addToolBarBreak(Qt::TopToolBarArea);
    rev1Banner_ = new QToolBar("US Rev 1 Compatibility Mode", this);
    rev1Banner_->setObjectName("rev1CompatibilityBanner");
    rev1Banner_->setMovable(false);
    rev1Banner_->setFloatable(false);
    rev1Banner_->setContextMenuPolicy(Qt::PreventContextMenu);
    auto rev1Host = new QWidget(rev1Banner_);
    rev1Host->setStyleSheet("background-color: #f5dfb0; border-bottom: 1px solid #b5883b;");
    auto rev1Layout = new QHBoxLayout(rev1Host);
    rev1Layout->setContentsMargins(10, 4, 10, 4);
    rev1Layout->setSpacing(8);
    rev1Label_ = new QLabel(
        "<b>US Rev 1 Compatibility Mode:</b> numeric Classes, Items, Consumables, fixed-capacity "
        "Descriptions, and Battery/Pak Save Editing are available. Full editing (expanded tables, "
        "Scenarios, Cutscenes, Bugfix Pack, C Patches) requires a US Rev 0 ROM.",
        rev1Host);
    rev1Label_->setObjectName("rev1CompatibilityBannerText");
    rev1Label_->setWordWrap(true);
    rev1Label_->setStyleSheet("color: #55391a; background: transparent; border: none;");
    rev1Layout->addWidget(rev1Label_, 1);
    rev1Banner_->addWidget(rev1Host);
    addToolBar(Qt::TopToolBarArea, rev1Banner_);
    rev1Banner_->hide();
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
    if (auto focus = focusWidget())
        focus->clearFocus();
    if (!resolvePendingEdits(workspaces_, "closing or replacing this project",
                             [this](const EditLocation &where) { navigateTo(where); }))
        return false;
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
    qWarning().noquote() << text;
    QMessageBox::warning(this, "Lordly Caliber", text);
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

void MainWindow::updateStatus() {
    const int draftCount = int(EditStatusRegistry(workspaces_).entries.size());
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
