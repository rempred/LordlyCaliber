#pragma once
#include "app/record_model.h"
#include "app/workspace_registry.h"
#include <QJsonObject>
#include <QJsonArray>
#include <QMainWindow>
#include <QPointer>
#include <memory>
#include <atomic>
class QTabWidget;
class QLabel;
class QUndoGroup;
class QLockFile;
class QTimer;
class QToolBar;
class QComboBox;
class QMenu;
class QTableView;
class QLineEdit;
class QAction;
namespace lordly {
struct WorkspaceEditors;
class MainWindow : public QMainWindow {
    Q_OBJECT
  public:
    explicit MainWindow(QWidget *parent = nullptr, bool agentSession = false);
    ~MainWindow() override;
    void loadRom(const QString &path);
    bool openProjectFile(const QString &path);
    void installProject(Project project);
    bool saveProjectTo(QString path, bool archive);
    Project activitySnapshot() const;
    bool prepareBuild(const QString &action);
    QJsonObject workspaceSelection() const;
    bool agentSession() const {
        return agentSession_;
    }
    void navigateTo(const EditLocation &);
    bool openRecoveryFile(const QString &path, const QString &sourceRom);

  protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *, QEvent *) override;

  private:
    QWidget *createRecordWorkspace(Table table);
    void addRecordWorkspace(Table table, const QString &title);
    void updateActiveUndoStack();
    bool confirmDiscard();
    void openProject();
    void saveProject(bool archive);
    void buildRom();
    void buildForTesting(int choice);
    void compileRom(const QString &path, int testChoice = -2);
    void showUses();
    void registerWorkspaces(const WorkspaceEditors &);
    bool openLocation(const EditLocation &);
    void updateNavigation();
    void traverseHistory(int delta);
    void recordWorkspace();
    void reviewUses(const EditLocation &);
    void updateUndoLabels();
    void buildNavigateMenu();
    void openQuickSwitcher();
    void updateStatus();
    void report(const QString &text);
    void initializeRecovery();
    void autosaveRecovery();
    void showRecovery();
    void clearRecovery();
    void beginRecoverySession();
    QJsonObject catalog_;
    std::unique_ptr<Project> project_;
    bool agentSession_ = false;
    std::unique_ptr<Project> agentBaseline_;
    QUndoStack *undo_;
    QUndoGroup *undoGroup_;
    QTabWidget *workspaces_;
    WorkspaceRegistry registry_;
    NavigationHistory history_;
    bool navigating_ = false;
    struct RecordPage {
        QTableView *table;
        QLineEdit *search;
        QComboBox *section;
        QWidget *promotion, *effects;
        QWidget *dayNight = nullptr;
    };
    QMap<QString, RecordPage> records_;
    QAction *agentAction_, *patchAction_, *usesAction_, *pendingAction_, *backAction_, *forwardAction_;
    QAction *undoAction_, *redoAction_;
    QLabel *undoTarget_;
    QPointer<QWidget> localUndoField_;
    QMetaObject::Connection localUndoChange_;
    QLabel *summary_;
    QPointer<QComboBox> wheelCombo_;
    bool loading_ = false;
    quint64 projectRevision_ = 0;
    QString testBuildPath_, testBuildSettingsKey_;
    std::shared_ptr<QLockFile> testBuildLock_;
    QString recoverySession_, recoveredSession_, projectLabel_;
    quint64 recoveryRevision_ = 0;
    bool recoveryBusy_ = false;
    bool recoveryAgain_ = false;
    QJsonArray recoveryDrafts_;
    QLabel *recoveryStatus_ = nullptr;
    QToolBar *modifiedRomBanner_ = nullptr;
    QLabel *modifiedRomLabel_ = nullptr;
    QToolBar *rev1Banner_ = nullptr;
    QLabel *rev1Label_ = nullptr;
    QToolBar *recoveryNotice_ = nullptr;
    QMenu *navigateMenu_ = nullptr;
    QAction *quickNavigateAction_ = nullptr;
    std::unique_ptr<QLockFile> recoverySessionLock_;
    std::shared_ptr<std::atomic_bool> recoveryCancelled_ = std::make_shared<std::atomic_bool>(false);
};
} // namespace lordly
