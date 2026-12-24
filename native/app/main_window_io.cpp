#include "app/main_window.h"
#include "app/agents_page.h"
#include "app/pending_edits.h"
#include "app/project_review_dialog.h"
#include "app/project_save_target.h"
#include "app/rom_build_dialog.h"
#include "app/testing_editor.h"
#include "engine/agent_activity.h"
#include "engine/project.h"
#include "engine/project_references.h"
#include "engine/rom.h"
#include "rebuild/compiler.h"
#include <QByteArray>
#include <QCoreApplication>
#include <QDebug>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QLockFile>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStringList>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QUndoCommand>
#include <QUndoStack>
#include <QWidget>
#include <QtConcurrent>
#include <QtGlobal>
#include <algorithm>
#include <cstdio>
#include <exception>
#include <memory>
#include <optional>
#include <utility>

namespace lordly {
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
            if (prof)
                timer.start();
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
    if (loading_ || !project_ || !confirmDiscard())
        return false;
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
        if (choice.clickedButton() != importButton)
            return false;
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
    if (auto focus = focusWidget())
        focus->clearFocus();
    if (!resolvePendingEdits(workspaces_, "saving the project",
                             [this](const EditLocation &where) { navigateTo(where); }))
        return false;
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
    if (const auto badge = exportHardwareBadge(*project_); !badge.first.isEmpty())
        progress->setHardwareTargetSummary(badge.first, badge.second);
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
            (void)lock;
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
} // namespace lordly
