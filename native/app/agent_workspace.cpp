#include "app/agent_workspace.h"
#include "app/agent_workspace_session.h"
#include "app/agent_commands.h"
#include "app/agent_registry.h"
#include "engine/project.h"
#include "app/main_window.h"
#include "app/project_save_target.h"
#include "app/theme.h"
#include "rebuild/compiler.h"
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QMenu>
#include <QSemaphore>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdio>
#include <iostream>
#include <memory>
#include <optional>
#include <thread>
#include <utility>

namespace lordly {
namespace {
void send(const QJsonObject &o) {
    std::cout << QJsonDocument(o).toJson(QJsonDocument::Compact).constData() << std::endl;
}
} // namespace

AgentWorkspace::AgentWorkspace(MainWindow &window, QStringList inputs, const QString &tools)
    : window_(window), inputs_(std::move(inputs)), tools_(tools) {}

QJsonValue AgentWorkspace::handle(const QJsonObject &command) {
    const auto operation = command["op"].toString();
    const auto &registry = workspaceOperations();
    const auto spec = registry.constFind(operation);
    if (spec == registry.cend())
        throw Error("Unknown workspace operation: " + operation);
    validateAgentRequest(command, spec->schema, "workspace." + operation);
    const auto op = spec->op;
    auto root = QApplication::activePopupWidget();
    if (!root)
        root = QApplication::activeModalWidget();
    auto blocking = root;
    if (op == WorkspaceOp::Windows || op == WorkspaceOp::UseWindow) {
        QJsonArray windows;
        for (auto w : QApplication::topLevelWidgets()) {
            if (!w->isVisible() ||
                (w != &window_ && !qobject_cast<QDialog *>(w) && !qobject_cast<QMenu *>(w)))
                continue;
            const int windowId = id(w);
            windows.append(QJsonObject{{"id", windowId},
                                       {"title", w->windowTitle()},
                                       {"ownsInput", w == blocking},
                                       {"main", w == &window_}});
            if (op == WorkspaceOp::UseWindow && windowId == command["id"].toInt(-1)) {
                if (blocking && blocking != w)
                    throw Error("Finish the active popup or modal dialog first");
                preferred_ = w;
                w->activateWindow();
                return windowId;
            }
        }
        if (op == WorkspaceOp::UseWindow)
            throw Error("Choose a visible window ID from windows");
        return windows;
    }
    if (!root && preferred_ && preferred_->isVisible())
        root = preferred_;
    if (!root)
        root = &window_;
    if (op == WorkspaceOp::Pages || op == WorkspaceOp::OpenPage) {
        auto pathOf = [root](QTabBar *tabs, int index) {
            QStringList path{tabs->tabText(index)};
            QWidget *inside = tabs;
            for (auto p = tabs->parentWidget(); p; p = p->parentWidget()) {
                if (auto stack = qobject_cast<QStackedWidget *>(p)) {
                    auto host = qobject_cast<QTabWidget *>(stack->parentWidget());
                    auto bar = host ? host->tabBar()
                                    : qobject_cast<QTabBar *>(
                                          stack->property("navigationBar").value<QObject *>());
                    int page = stack->indexOf(inside);
                    if (bar && page >= 0 && page < bar->count())
                        path.prepend(bar->tabText(page));
                }
                inside = p;
                if (p == root)
                    break;
            }
            return path;
        };
        const auto allTabs = [&] { return root->findChildren<QTabBar *>(); };
        if (op == WorkspaceOp::Pages) {
            QJsonArray out;
            for (auto tabs : allTabs()) {
                if (tabs->window() != root->window() || tabs->isHidden())
                    continue;
                for (int i = 0; i < tabs->count(); ++i)
                    if (tabs->isTabVisible(i))
                        out.append(QJsonObject{
                            {"path", QJsonArray::fromStringList(pathOf(tabs, i))},
                            {"bar", id(tabs)},
                            {"index", i},
                            {"enabled", tabs->isTabEnabled(i)},
                            {"active", tabs->isVisible() && tabs->currentIndex() == i}});
            }
            return out;
        }
        const QJsonValue rawPath = command.contains("path") ? command["path"] : command["page"];
        QJsonArray pathArr = rawPath.isArray() ? rawPath.toArray()
                           : rawPath.isString() && !rawPath.toString().trimmed().isEmpty()
                               ? QJsonArray{rawPath.toString().trimmed()}
                               : QJsonArray{};
        QStringList prefix;
        for (const auto &part : pathArr) {
            if (!part.isString())
                throw Error("Use tab titles from pages");
            prefix << part.toString();
            QTabBar *match = nullptr;
            int index = -1;
            QStringList availableAtDepth;
            for (auto tabs : allTabs()) {
                if (!tabs->isVisible() || !tabs->isEnabled() ||
                    tabs->window() != root->window())
                    continue;
                for (int i = 0; i < tabs->count(); ++i) {
                    if (!tabs->isTabVisible(i))
                        continue;
                    const auto candidate = pathOf(tabs, i);
                    if (candidate.size() == prefix.size() &&
                        candidate.mid(0, prefix.size() - 1) == prefix.mid(0, prefix.size() - 1) &&
                        !availableAtDepth.contains(candidate.last()))
                        availableAtDepth << candidate.last();
                    if (tabs->isTabEnabled(i) && candidate == prefix) {
                        if (match)
                            throw Error(
                                "Ambiguous tab path. Use a bar ID and select its index.");
                        match = tabs;
                        index = i;
                    }
                }
            }
            if (!match) {
                const QString availHint =
                    availableAtDepth.isEmpty()
                        ? QString()
                        : QString(" (available: %1)").arg(availableAtDepth.join(", "));
                throw Error("Tab currently unavailable: " + prefix.join(" / ") + availHint);
            }
            match->setCurrentIndex(index);
            if (match->currentIndex() != index)
                throw Error("The editor rejected the page change. Resolve pending edits first.");
        }
        if (prefix.isEmpty())
            throw Error("openPage needs a nonempty path (or page) from pages");
        return QJsonArray::fromStringList(prefix);
    }
    if (op == WorkspaceOp::Controls) {
        QJsonArray out;
        const auto query = command["query"].toString();
        auto consider = [&](QObject *o) {
            auto w = qobject_cast<QWidget *>(o);
            auto action = qobject_cast<QAction *>(o);
            if ((!w || !w->isVisible()) && (!action || !action->isVisible()))
                return;
            auto info = describe(o);
            if (query.isEmpty() ||
                QString::fromUtf8(QJsonDocument(info).toJson(QJsonDocument::Compact))
                    .contains(query, Qt::CaseInsensitive))
                out.append(info);
        };
        consider(root);
        for (auto *o : root->findChildren<QObject *>())
            consider(o);
        return QJsonObject{
            {"window", root->windowTitle()}, {"root", id(root)}, {"controls", out}};
    }
    if (op == WorkspaceOp::Clipboard) {
        if (command["text"].isString())
            QApplication::clipboard()->setText(command["text"].toString());
        return QApplication::clipboard()->text();
    }
    if (op == WorkspaceOp::Navigate) {
        if (root != &window_)
            throw Error("Finish the open dialog before navigating");
        const auto loc = command["location"].toObject();
        if (loc["editor"].toString().isEmpty())
            throw Error("Expected an editor location");
        window_.navigateTo({loc["editor"].toString(), loc["id"].toInt(-1),
                            loc["child"].toInt(-1), loc["key"].toString()});
        return true;
    }
    if (op == WorkspaceOp::Save) {
        if (root != &window_)
            throw Error("Finish the open dialog before saving");
        const auto path =
            command.contains("path") ? command["path"].toString() : command["file"].toString();
        if (path.isEmpty())
            throw Error("save needs a .json file, folder, or .lcproject archive path (or file)");
        checkAgentDestination(ProjectSaveTarget(path).filePath(), inputs_);
        if (!window_.saveProjectTo(path, false))
            throw Error("The editor did not save the project");
        return path;
    }
    if (op == WorkspaceOp::Export) {
        if (root != &window_)
            throw Error("Finish the open dialog before exporting");
        const auto path =
            command.contains("path") ? command["path"].toString() : command["file"].toString();
        if (path.isEmpty())
            throw Error("export needs a destination ROM path (or file)");
        checkAgentDestination(path, inputs_);
        if (!window_.prepareBuild("exporting the ROM"))
            throw Error("The editor could not resolve pending edits for export.");
        const auto snapshot = window_.activitySnapshot();
        QTemporaryDir buildDir(QDir(QDir::tempPath()).filePath("lordly-ws-export-XXXXXX"));
        if (!buildDir.isValid())
            throw Error("Cannot create temporary workspace export directory");
        const bool wantPlan = command["buildPlan"].toBool(false);
        QJsonArray modules, steps;
        const auto built = rebuild(snapshot, tools_, buildDir.path(), {},
                                   wantPlan ? &modules : nullptr, wantPlan ? &steps : nullptr);
        if (built.linkedLayout) checkAgentDestination(path + ".layout.json", inputs_);
        exportRom(snapshot, built, path);
        QJsonObject out{{"output", path},
                        {"buildTelemetry", built.telemetry.toJson()},
                        {"build", QJsonArray::fromStringList(built.report)}};
        if (built.linkedLayout) out["layoutFile"] = path + ".layout.json";
        if (wantPlan) {
            if (built.linkedLayout) out["shiftedScopes"] = built.shiftedScopes;
            out["modules"] = modules;
            out["steps"] = steps;
        }
        return out;
    }
    return controlCommand(op, command, root);
}

int runAgentWorkspace(QApplication &app, Project project, const QString &input,
                      const QString &tools, QStringList inputs) {
    applyEditorTheme(app);
    app.setQuitOnLastWindowClosed(false);
    QFile script;
    if (input != "-") {
        script.setFileName(input);
        if (!script.open(QIODevice::ReadOnly))
            throw Error("Cannot open workspace command file");
    }
    const auto resolvedTools = agentToolchainDirectory(tools);
    const bool prof = qEnvironmentVariable("LORDLY_PROFILE_LOAD") == "1";
    QElapsedTimer preloadTimer;
    if (prof) preloadTimer.start();
    project.preloadAllDomains();
    if (prof)
        std::fprintf(stderr, "[profile] workspace.preloadAllDomains=%lldms\n", preloadTimer.elapsed());
    MainWindow window(nullptr, true);
    inputs << project.rom().sourcePath() << script.fileName();
    window.installProject(std::move(project));
    window.show();
    AgentWorkspace workspace(window, std::move(inputs), resolvedTools);
    send({{"ready", true},
          {"protocol", 1},
          {"version", QStringLiteral(LORDLY_VERSION)},
          {"onboarding", agentOnboarding()}});
    QSemaphore replied;
    bool failed = false;
    // The reader waits for one reply at a time. Qt remains on its owning thread,
    // including when a clicked button enters a dialog's nested event loop.
    std::thread reader([&] {
        auto dispatchOne = [&](const QByteArray &rawItem, const std::optional<QJsonObject> &parsedObj) {
            QMetaObject::invokeMethod(
                &window,
                [&, rawItem, parsedObj] {
                    auto reply = std::make_shared<QJsonObject>();
                    auto completed = std::make_shared<bool>(false);
                    auto sent = std::make_shared<bool>(false);
                    QTimer::singleShot(0, &window, [&, reply, completed, sent] {
                        if (*sent)
                            return;
                        *sent = true;
                        if (!*completed) {
                            (*reply) = {{"ok", true}, {"state", "awaitingDesktopInteraction"}};
                            if (auto modal = QApplication::activeModalWidget())
                                (*reply)["window"] = modal->windowTitle();
                        }
                        failed = !reply->value("ok").toBool();
                        send(*reply);
                        replied.release();
                    });
                    try {
                        QJsonObject obj;
                        if (parsedObj) {
                            obj = *parsedObj;
                        } else {
                            auto doc = QJsonDocument::fromJson(rawItem);
                            if (!doc.isObject())
                                throw Error("Expected one JSON command object per line (or a JSON array of command objects)");
                            obj = doc.object();
                        }
                        const auto val = workspace.handle(obj);
                        if (!*sent) {
                            *completed = true;
                            (*reply) = {{"ok", true}, {"result", val}};
                        }
                    } catch (const std::exception &e) {
                        if (!*sent) {
                            *completed = true;
                            (*reply) = {{"ok", false}, {"error", QString::fromUtf8(e.what())}};
                        }
                    }
                },
                Qt::QueuedConnection);
            replied.acquire();
        };

        auto readNextLine = [&](QByteArray &outLine) -> bool {
            if (input == "-") {
                std::string s;
                if (!std::getline(std::cin, s))
                    return false;
                outLine = QByteArray::fromStdString(s);
                return true;
            }
            if (script.atEnd())
                return false;
            outLine = script.readLine();
            return true;
        };

        QByteArray firstLine;
        bool hasFirst = false;
        while (readNextLine(firstLine)) {
            if (firstLine.startsWith(QByteArray::fromHex("efbbbf")))
                firstLine.remove(0, 3);
            if (!firstLine.trimmed().isEmpty()) {
                hasFirst = true;
                break;
            }
        }
        if (hasFirst && firstLine.trimmed().startsWith('[')) {
            QByteArray buffer = firstLine + '\n';
            QJsonParseError err{};
            auto doc = QJsonDocument::fromJson(buffer, &err);
            QByteArray more;
            while (err.error != QJsonParseError::NoError && readNextLine(more)) {
                buffer += more + '\n';
                doc = QJsonDocument::fromJson(buffer, &err);
            }
            if (err.error != QJsonParseError::NoError || !doc.isArray()) {
                send({{"ok", false},
                      {"error", QString("Invalid workspace JSON array: %1").arg(err.errorString())}});
                failed = true;
            } else {
                for (const auto &elem : doc.array()) {
                    if (!elem.isObject()) {
                        send({{"ok", false},
                              {"error", "Each element in workspace JSON array must be an object"}});
                        failed = true;
                        break;
                    }
                    dispatchOne({}, elem.toObject());
                    if (failed)
                        break;
                }
            }
        } else if (hasFirst) {
            dispatchOne(firstLine, std::nullopt);
            QByteArray line;
            while (!(failed && input != "-") && readNextLine(line)) {
                if (line.trimmed().isEmpty())
                    continue;
                dispatchOne(line, std::nullopt);
                if (failed && input != "-")
                    break;
            }
        }
        QMetaObject::invokeMethod(
            &app, [&] { QCoreApplication::exit(failed ? 1 : 0); }, Qt::QueuedConnection);
    });
    const int code = app.exec();
    reader.join();
    return code;
}
} // namespace lordly
