#include "app/agent_common.h"
#include "app/agent_workspace_session.h"
#include "app/scene_preview.h"
#include "app/view_drop.h"
#include "engine/rom.h"
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QSlider>
#include <QSpinBox>
#include <QTabBar>
#include <QTableView>
#include <QTextEdit>
#include <QTreeView>
#include <QUrl>
#include <QWheelEvent>

namespace lordly {
QJsonValue AgentWorkspace::interact(WorkspaceOp op, const QJsonObject &command, QWidget *root,
                                    QObject *obj, Qt::KeyboardModifiers modifiers) {
    QPointer<QObject> control(obj);
    auto w = qobject_cast<QWidget *>(obj);
    auto view = qobject_cast<QAbstractItemView *>(obj);
    auto combo = qobject_cast<QComboBox *>(obj);
    auto tabs = qobject_cast<QTabBar *>(obj);
    auto button = qobject_cast<QAbstractButton *>(obj);
    auto action = qobject_cast<QAction *>(obj);
    if (op == WorkspaceOp::Activate && action) {
        if (auto active = qobject_cast<QMenu *>(root);
            active && active->actions().contains(action)) {
            active->setActiveAction(action);
            QKeyEvent press(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
            QApplication::sendEvent(active, &press);
        } else if (auto menu = action->menu())
            menu->popup(root->mapToGlobal(QPoint(0, 0)));
        else
            action->trigger();
    } else if (op == WorkspaceOp::Activate && button) {
        const int repeat = command.contains("count") ? command["count"].toInt(-1) : 1;
        if (repeat < 1 || repeat > 5000)
            throw Error("activate count must be an integer in 1..5000");
        QPointer<QAbstractButton> btnGuard(button);
        for (int i = 0; i < repeat; ++i) {
            if (!btnGuard || !btnGuard->isEnabled() || !btnGuard->isVisible())
                break;
            btnGuard->click();
        }
    } else if (op == WorkspaceOp::Activate && qobject_cast<QMenu *>(obj))
        qobject_cast<QMenu *>(obj)->popup(w->mapToGlobal(QPoint(0, 0)));
    else if (op == WorkspaceOp::Select && (combo || tabs)) {
        const int count = combo ? combo->count() : tabs->count();
        int n = command["index"].toInt(-1);
        if (command["text"].isString()) {
            n = -1;
            for (int i = 0; i < count; ++i)
                if ((combo ? combo->itemText(i) : tabs->tabText(i)) == command["text"].toString()) {
                    n = i;
                    break;
                }
        }
        if (n < 0 || n >= count || (tabs && !tabs->isTabEnabled(n)))
            throw Error("Unavailable item");
        if (combo) {
            if (!(combo->model()->flags(
                      combo->model()->index(n, combo->modelColumn(), combo->rootModelIndex())) &
                  Qt::ItemIsEnabled))
                throw Error("This choice is disabled");
            QPointer<QComboBox> guard(combo);
            combo->setCurrentIndex(n);
            if (guard && guard->currentIndex() == n)
                emit guard->activated(n);
            if (guard && guard->currentIndex() != n)
                throw Error("The editor rejected the selection. Resolve pending edits first.");
        } else {
            tabs->setCurrentIndex(n);
            if (tabs->currentIndex() != n)
                throw Error("The editor rejected the tab change. Resolve pending edits first.");
        }
    } else if (view && (op == WorkspaceOp::Select || op == WorkspaceOp::Expand ||
                        op == WorkspaceOp::Edit)) {
        auto path = rowPathFromCommand(command);
        if (op == WorkspaceOp::Select && path.isEmpty() && command["text"].isString() &&
            view->model()) {
            const int col = command["column"].toInt(0);
            const QString want = command["text"].toString();
            const QModelIndex rootIdx = view->rootIndex();
            auto *listView = qobject_cast<QListView *>(view);
            auto *tableView = qobject_cast<QTableView *>(view);
            auto *treeView = qobject_cast<QTreeView *>(view);
            auto rowHidden = [&](int r) {
                if (listView)
                    return listView->isRowHidden(r);
                if (tableView)
                    return tableView->isRowHidden(r);
                if (treeView)
                    return treeView->isRowHidden(r, rootIdx);
                return false;
            };
            int exactRow = -1, ciRow = -1, subRow = -1, subMatches = 0;
            for (int r = 0; r < view->model()->rowCount(rootIdx); ++r) {
                if (rowHidden(r))
                    continue;
                const QString text = view->model()->index(r, col, rootIdx).data().toString();
                if (text == want) {
                    exactRow = r;
                    break;
                }
                if (ciRow < 0 && text.compare(want, Qt::CaseInsensitive) == 0)
                    ciRow = r;
                if (text.contains(want, Qt::CaseInsensitive)) {
                    subRow = r;
                    ++subMatches;
                }
            }
            const int matched = exactRow >= 0     ? exactRow
                                : ciRow >= 0      ? ciRow
                                : subMatches == 1 ? subRow
                                                  : -1;
            if (matched < 0)
                throw Error("No visible item matching text: " + want);
            path = QJsonArray{matched};
        }
        const auto index = modelIndex(view, path, command["column"].toInt());
        if (!index.isValid())
            throw Error(invalidRowPathMessage(view));
        if (op == WorkspaceOp::Expand) {
            auto tree = qobject_cast<QTreeView *>(view);
            if (!tree)
                throw Error("Expected a tree");
            tree->setExpanded(index, command["expanded"].toBool(true));
        } else if (op == WorkspaceOp::Edit) {
            if (!(index.flags() & Qt::ItemIsEditable) || !(index.flags() & Qt::ItemIsEnabled) ||
                !view->model()->setData(index, command["value"].toVariant(), Qt::EditRole))
                throw Error("Cell rejected edit");
        } else {
            if (!(index.flags() & Qt::ItemIsEnabled) || !(index.flags() & Qt::ItemIsSelectable))
                throw Error("Cell is not selectable");
            if (command["extend"].toBool()) {
                if (view->selectionMode() == QAbstractItemView::SingleSelection ||
                    view->selectionMode() == QAbstractItemView::NoSelection)
                    throw Error("View requires single selection");
                auto flags = QItemSelectionModel::Select;
                view->selectionModel()->setCurrentIndex(
                    index, view->selectionBehavior() == QAbstractItemView::SelectRows
                               ? flags | QItemSelectionModel::Rows
                               : QItemSelectionModel::SelectionFlags(flags));
            } else if (auto *listWidget = qobject_cast<QListWidget *>(view)) {
                listWidget->setCurrentRow(index.row());
            } else {
                view->setCurrentIndex(index);
            }
            if (!control || view->currentIndex() != index)
                throw Error("The editor rejected the selection. Resolve pending edits first.");
            view->scrollTo(index);
            if (view->objectName() == "sceneActionList" || view->objectName() == "cutsceneScenes") {
                for (auto *preview : root->findChildren<ScenePreview *>())
                    if (preview->isVisible())
                        preview->waitForSeekComplete();
            }
        }
    } else if (op == WorkspaceOp::Set && w) {
        const auto value = command["value"];
        // Forms can commit on editingFinished instead of valueChanged. Give
        // these controls the focus transition of a completed desktop edit.
        QPointer<QWidget> editControl =
            (qobject_cast<QAbstractSpinBox *>(w) || qobject_cast<QLineEdit *>(w)) ? w : nullptr;
        bool finished = false;
        QObject observer;
        if (auto spin = qobject_cast<QAbstractSpinBox *>(w))
            QObject::connect(spin, &QAbstractSpinBox::editingFinished, &observer,
                             [&] { finished = true; });
        if (auto line = qobject_cast<QLineEdit *>(w))
            QObject::connect(line, &QLineEdit::editingFinished, &observer,
                             [&] { finished = true; });
        if (editControl)
            editControl->setFocus(Qt::OtherFocusReason);
        if (auto input = qobject_cast<QLineEdit *>(w)) {
            if (input->isReadOnly() || !value.isString())
                throw Error("Expected editable text");
            input->setFocus();
            input->selectAll();
            input->insert(value.toString());
        } else if (auto text = qobject_cast<QTextEdit *>(w)) {
            if (text->isReadOnly() || !value.isString())
                throw Error("Expected editable text");
            text->setPlainText(value.toString());
        } else if (auto plain = qobject_cast<QPlainTextEdit *>(w)) {
            if (plain->isReadOnly() || !value.isString())
                throw Error("Expected editable text");
            plain->setPlainText(value.toString());
        } else if (auto spin = qobject_cast<QSpinBox *>(w)) {
            if (!value.isDouble() || value.toDouble() != value.toInt() ||
                value.toInt() < spin->minimum() || value.toInt() > spin->maximum())
                throw Error("Integer outside the control range");
            ScenePreview *preview = nullptr;
            if (spin->objectName() == "scenePosition") {
                for (QWidget *cur = spin->parentWidget(); cur; cur = cur->parentWidget())
                    if ((preview = qobject_cast<ScenePreview *>(cur)))
                        break;
            }
            if (preview) {
                const bool accepted = command["autoAdvance"].toBool(true)
                                          ? preview->scrubToUpdate(value.toInt())
                                          : preview->seekToUpdate(value.toInt());
                if (!accepted)
                    throw Error("Stage rejected the seek. Check the scene and pending edits.");
                preview->waitForSeekComplete();
            } else {
                spin->setValue(value.toInt());
            }
        } else if (auto decimal = qobject_cast<QDoubleSpinBox *>(w)) {
            if (!value.isDouble() || value.toDouble() < decimal->minimum() ||
                value.toDouble() > decimal->maximum())
                throw Error("Number outside the control range");
            decimal->setValue(value.toDouble());
        } else if (auto slider = qobject_cast<QAbstractSlider *>(w)) {
            if (!value.isDouble() || value.toDouble() != value.toInt() ||
                value.toInt() < slider->minimum() || value.toInt() > slider->maximum())
                throw Error("Integer outside the slider range");
            slider->setValue(value.toInt());
        } else if (button && button->isCheckable()) {
            if (!value.isBool())
                throw Error("Expected a boolean value");
            if (value.toBool() != button->isChecked())
                button->click();
        } else
            throw Error("Use items/select, key or pointer for this control");
        if (editControl && command["commit"].toBool(true)) {
            editControl->clearFocus();
            if (auto line = qobject_cast<QLineEdit *>(editControl.data());
                line && !line->hasAcceptableInput())
                throw Error("This field has not accepted the input");
            // The offscreen platform may leave focus on an earlier, closed
            // dialog. In that case clearFocus does not deliver a focus-out.
            if (editControl && !finished)
                QMetaObject::invokeMethod(editControl, "editingFinished", Qt::DirectConnection);
        }
    } else if (op == WorkspaceOp::File && qobject_cast<QFileDialog *>(obj)) {
        auto dialog = qobject_cast<QFileDialog *>(obj);
        const auto mode = dialog->fileMode();
        auto paths = command["paths"].toArray();
        if (command.contains("path")) {
            if (!paths.isEmpty())
                throw Error("Choose either path or paths");
            paths.append(command["path"]);
        }
        if (paths.isEmpty() || (paths.size() > 1 && mode != QFileDialog::ExistingFiles))
            throw Error("Choose the number of files supported by this dialog");
        QStringList names;
        for (const auto &value : paths) {
            const auto path = value.toString();
            if (path.isEmpty() || path.contains('"'))
                throw Error("Choose a file or directory");
            const QFileInfo file(path);
            if ((mode == QFileDialog::ExistingFile || mode == QFileDialog::ExistingFiles) &&
                !file.isFile())
                throw Error("File does not exist: " + path);
            if (mode == QFileDialog::Directory && !file.isDir())
                throw Error("Directory does not exist: " + path);
            if (dialog->acceptMode() == QFileDialog::AcceptOpen && file.isFile())
                inputs_ << file.absoluteFilePath();
            names << (paths.size() == 1 ? file.absoluteFilePath()
                                        : '"' + file.absoluteFilePath() + '"');
        }
        auto line = dialog->findChild<QLineEdit *>("fileNameEdit");
        if (!line)
            throw Error("This file chooser does not expose its filename control");
        line->setFocus();
        line->selectAll();
        line->insert(names.join(' '));
        QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
    } else if (op == WorkspaceOp::Reject && qobject_cast<QDialog *>(obj))
        qobject_cast<QDialog *>(obj)->reject();
    else if (op == WorkspaceOp::Focus && w)
        w->setFocus();
    else if (op == WorkspaceOp::Key && w) {
        const QKeySequence seq(command["key"].toString(), QKeySequence::PortableText);
        if (seq.isEmpty() || seq.count() != 1)
            throw Error("Supply one portable key combination");
        auto *target = obj == root && root->focusWidget() ? root->focusWidget() : w;
        QPointer<QWidget> targetGuard(target);
        for (auto type : {QEvent::KeyPress, QEvent::KeyRelease}) {
            if (!targetGuard)
                break;
            QKeyEvent e(type, seq[0].key(), seq[0].keyboardModifiers(), command["text"].toString());
            QApplication::sendEvent(targetGuard, &e);
        }
    } else if (op == WorkspaceOp::Wheel && w) {
        const QPoint at(command["x"].toInt(), command["y"].toInt());
        QWheelEvent e(QPointF(at), QPointF(w->mapToGlobal(at)), {},
                      QPoint(command["dx"].toInt(), command["dy"].toInt()), held_, modifiers,
                      Qt::NoScrollPhase, false);
        QApplication::sendEvent(w, &e);
    } else if ((op == WorkspaceOp::Drop || op == WorkspaceOp::Transfer) && w) {
        QMimeData mime;
        std::unique_ptr<QMimeData> internal;
        if (op == WorkspaceOp::Transfer) {
            const int sourceId = command["from"].toInt(-1);
            auto source = sourceId >= 0 && sourceId < objects_.size()
                              ? qobject_cast<QAbstractItemView *>(objects_[sourceId].data())
                              : nullptr;
            if (!source || !source->isVisible() || !source->isEnabled() ||
                !root->isAncestorOf(source) || !source->model())
                throw Error("Choose a visible source view");
            const auto at =
                modelIndex(source, command["index"].toArray(), command["column"].toInt());
            if (!at.isValid() || !(at.flags() & Qt::ItemIsDragEnabled))
                throw Error("This row cannot be dragged");
            source->setCurrentIndex(at);
            internal.reset(source->model()->mimeData({at}));
            if (!internal)
                throw Error("The source did not supply drag data");
        }
        QList<QUrl> urls;
        for (const auto &f : command["paths"].toArray())
            urls.append(QUrl::fromLocalFile(f.toString()));
        if (!urls.isEmpty())
            mime.setUrls(urls);
        if (command.contains("text"))
            mime.setText(command["text"].toString());
        if (command.contains("mime"))
            mime.setData(command["mime"].toString(),
                         QByteArray::fromBase64(command["base64"].toString().toLatin1()));
        const QPoint at(command["x"].toInt(), command["y"].toInt());
        auto data = internal ? internal.get() : &mime;
        const auto dropAction = command["action"].toString(internal ? "move" : "copy");
        if (dropAction != "move" && dropAction != "copy")
            throw Error("Choose move or copy for a drop");
        const auto mode = dropAction == "move" ? Qt::MoveAction : Qt::CopyAction;
        QDragEnterEvent enter(QPointF(at), mode, data, Qt::LeftButton, modifiers);
        QDragMoveEvent move(QPointF(at), mode, data, Qt::LeftButton, modifiers);
        QDropEvent drop(QPointF(at), mode, data, Qt::LeftButton, modifiers);
        auto dropView = qobject_cast<QAbstractItemView *>(w->parentWidget());
        auto handler =
            dropView && dropView->viewport() == w ? dynamic_cast<ViewDrop *>(dropView) : nullptr;
        if (handler) {
            handler->dispatchDrop(enter, move, drop);
        } else {
            QApplication::sendEvent(w, &enter);
            if (enter.isAccepted()) {
                QApplication::sendEvent(w, &move);
                QApplication::sendEvent(w, &drop);
            }
        }
        if (!enter.isAccepted() || !drop.isAccepted())
            throw Error("The control rejected the drop");
    } else if (op == WorkspaceOp::Pointer && w) {
        const QPoint at(command["x"].toInt(), command["y"].toInt());
        const auto event =
            command.contains("event") ? command["event"].toString() : command["action"].toString();
        const auto buttonName = command["button"].toString("left");
        auto b = buttonName == "right"    ? Qt::RightButton
                 : buttonName == "middle" ? Qt::MiddleButton
                                          : Qt::LeftButton;
        auto type = event == "press"     ? QEvent::MouseButtonPress
                    : event == "release" ? QEvent::MouseButtonRelease
                    : event == "move"    ? QEvent::MouseMove
                    : event == "double"  ? QEvent::MouseButtonDblClick
                                         : QEvent::None;
        if (event == "context") {
            QContextMenuEvent e(QContextMenuEvent::Mouse, at, w->mapToGlobal(at));
            QApplication::sendEvent(w, &e);
        } else if (event == "click") {
            held_ |= b;
            QMouseEvent press(QEvent::MouseButtonPress, QPointF(at), QPointF(w->mapToGlobal(at)), b,
                              held_, modifiers);
            QApplication::sendEvent(w, &press);
            held_ &= ~b;
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(at),
                                QPointF(w->mapToGlobal(at)), b, held_, modifiers);
            QApplication::sendEvent(w, &release);
        } else {
            if (type == QEvent::None)
                throw Error("Expected press, release, click, move, double or context");
            if (type == QEvent::MouseButtonPress || type == QEvent::MouseButtonDblClick)
                held_ |= b;
            if (type == QEvent::MouseButtonRelease)
                held_ &= ~b;
            QMouseEvent e(type, QPointF(at), QPointF(w->mapToGlobal(at)),
                          type == QEvent::MouseMove ? Qt::NoButton : b, held_, modifiers);
            QApplication::sendEvent(w, &e);
        }
    } else
        throw Error("Unsupported workspace operation for this control: " +
                    command["op"].toString());
    if (op == WorkspaceOp::Set && command["readBack"].toBool()) {
        if (!control)
            throw Error("Edit rebuilt this control; inspect the form again");
        return describe(control);
    }
    return true;
}
} // namespace lordly
