#include "app/agent_common.h"
#include "app/agent_workspace_session.h"
#include "app/main_window.h"
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAccessible>
#include <QAction>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QSlider>
#include <QSpinBox>
#include <QTabBar>
#include <QTextEdit>
#include <QToolButton>
#include <QTreeView>

namespace lordly {
QJsonValue AgentWorkspace::controlCommand(WorkspaceOp op, const QJsonObject &command,
                                          QWidget *root) {
    QObject *obj = root;
    if (command.contains("id")) {
        auto i = command["id"].toInt(-1);
        obj = i >= 0 && i < objects_.size() ? objects_[i].data() : nullptr;
    } else if (command.contains("name")) {
        const auto name = command["name"].toString();
        obj = nullptr;
        for (auto *candidate : root->findChildren<QObject *>(name)) {
            auto w = qobject_cast<QWidget *>(candidate);
            if (w && !w->isVisible())
                continue;
            if (obj)
                throw Error("Ambiguous control name. Use an id from controls.");
            obj = candidate;
        }
    }
    if (!obj)
        throw Error("Control is absent or has been destroyed");
    auto w = qobject_cast<QWidget *>(obj);
    Qt::KeyboardModifiers modifiers;
    for (const auto &v : command["modifiers"].toArray()) {
        const auto key = v.toString().toLower();
        if (key == "shift")
            modifiers |= Qt::ShiftModifier;
        else if (key == "ctrl")
            modifiers |= Qt::ControlModifier;
        else if (key == "alt")
            modifiers |= Qt::AltModifier;
        else if (key == "meta")
            modifiers |= Qt::MetaModifier;
        else
            throw Error("Unknown keyboard modifier: " + key);
    }
    if (root != &window_ && obj != root && !root->findChildren<QObject *>().contains(obj) &&
        !root->actions().contains(qobject_cast<QAction *>(obj)))
        throw Error("An open dialog or popup owns the current input");
    auto view = qobject_cast<QAbstractItemView *>(obj);
    auto combo = qobject_cast<QComboBox *>(obj);
    auto tabs = qobject_cast<QTabBar *>(obj);
    auto action = qobject_cast<QAction *>(obj);
    if (op == WorkspaceOp::MenuItems && w) {
        QJsonArray items;
        auto menu = qobject_cast<QMenu *>(w);
        if (auto tool = qobject_cast<QToolButton *>(w))
            menu = tool->menu();
        if (!menu && !qobject_cast<QMenuBar *>(w))
            throw Error("Select a menu or a button with a menu");
        for (auto a : (menu ? menu->actions() : w->actions())) {
            if (a->isVisible() && !a->isSeparator())
                items.append(describe(a));
        }
        return items;
    }
    if (op == WorkspaceOp::Inspect) {
        auto state = describe(obj);
        if (root == &window_)
            state["selection"] = window_.workspaceSelection();
        return state;
    }
    if (op == WorkspaceOp::Cell && view) {
        const auto at = modelIndex(view, rowPathFromCommand(command), command["column"].toInt());
        if (!at.isValid())
            throw Error(invalidRowPathMessage(view));
        view->scrollTo(at);
        const auto rect = view->visualRect(at);
        QJsonObject result{
            {"text", at.data().toString()},
            {"tooltip", at.data(Qt::ToolTipRole).toString()},
            {"value", QJsonValue::fromVariant(at.data(Qt::EditRole))},
            {"enabled", bool(at.flags() & Qt::ItemIsEnabled)},
            {"editable", bool(at.flags() & Qt::ItemIsEditable)},
            {"children", view->model()->rowCount(at)},
            {"selected", view->selectionModel()->isSelected(at)},
            {"viewport", id(view->viewport())},
            {"x", rect.center().x()},
            {"y", rect.center().y()},
            {"visible", rect.isValid() && view->viewport()->rect().intersects(rect)}};
        if (command["decoration"].toBool()) {
            const auto icon = at.data(Qt::DecorationRole).value<QIcon>();
            if (!icon.isNull()) {
                const auto size = view->iconSize().isValid() ? view->iconSize() : QSize(32, 32);
                const auto image = icon.pixmap(size).toImage();
                if (!image.isNull())
                    result["png"] = agentPngJson(image)["base64"];
            }
        }
        if (at.flags() & Qt::ItemIsUserCheckable)
            result["checkState"] = at.data(Qt::CheckStateRole).toInt();
        if (auto editor = view->indexWidget(at))
            result["widget"] = id(editor);
        return result;
    }
    if (op == WorkspaceOp::Image && w) {
        const auto savePath =
            command.contains("file") ? command["file"].toString() : command["path"].toString();
        const QImage grabbed = w->grab().toImage();
        AgentStagedWrites files(inputs_);
        const auto result = files.png(grabbed, savePath);
        files.commit();
        return result;
    }
    if (op == WorkspaceOp::Items && (combo || tabs || view)) {
        if (view && !view->model())
            throw Error("This view has no model");
        const auto parent = view ? modelIndex(view, command["parent"].toArray()) : QModelIndex{};
        const int count = combo  ? combo->count()
                          : tabs ? tabs->count()
                                 : view->model()->rowCount(parent);
        const int start = command["start"].toInt(0), limit = command["limit"].toInt(100);
        if (start < 0 || limit < 1 || limit > 4096)
            throw Error("Invalid items page");
        QJsonArray items;
        for (int i = start; i < count && i - start < limit; ++i) {
            if (combo)
                items.append(combo->itemText(i));
            else if (tabs)
                items.append(tabs->tabText(i));
            else {
                QJsonArray cells;
                for (int col = 0; col < view->model()->columnCount(parent); ++col)
                    cells.append(view->model()->index(i, col, parent).data().toString());
                items.append(cells);
            }
        }
        QJsonArray headers;
        if (view)
            for (int col = 0; col < view->model()->columnCount(parent); ++col)
                headers.append(view->model()->headerData(col, Qt::Horizontal).toString());
        return QJsonObject{
            {"count", count}, {"start", start}, {"items", items}, {"headers", headers}};
    }
    if ((w && (!w->isEnabled() || !w->isVisible())) || (action && !action->isEnabled())) {
        if ((op == WorkspaceOp::Select || op == WorkspaceOp::Set) &&
            !window_.workspaceSelection()["canChange"].toBool(true))
            throw Error("Stage rejected the change. Correct or discard the active edit.");
        throw Error("Control is currently unavailable");
    }
    return interact(op, command, root, obj, modifiers);
}

int AgentWorkspace::id(QObject *o) {
    auto i = ids_.value(o, -1);
    if (i >= 0 && objects_[i] == o)
        return i;
    i = int(objects_.size());
    objects_.append(o);
    ids_.insert(o, i);
    return i;
}

QJsonObject AgentWorkspace::describe(QObject *o) {
    QStringList verbs{"inspect"};
    QJsonObject d{{"id", id(o)}, {"type", o->metaObject()->className()}, {"name", o->objectName()}};
    if (auto w = qobject_cast<QWidget *>(o)) {
        if (auto a = QAccessible::queryAccessibleInterface(w))
            d["label"] = a->text(QAccessible::Name);
        if (auto parent = w->parentWidget()) {
            if (auto form = qobject_cast<QFormLayout *>(parent->layout()))
                if (auto label = qobject_cast<QLabel *>(form->labelForField(w)))
                    d["fieldLabel"] = label->text();
        }
        d["enabled"] = w->isEnabled();
        d["width"] = w->width();
        d["height"] = w->height();
        const auto pos = w->mapTo(w->window(), QPoint(0, 0));
        d["x"] = pos.x();
        d["y"] = pos.y();
        if (w->parentWidget())
            d["parent"] = id(w->parentWidget());
        if (auto box = qobject_cast<QGroupBox *>(w))
            d["title"] = box->title();
        if (auto box = qobject_cast<QSpinBox *>(w)) {
            d["minimum"] = box->minimum();
            d["maximum"] = box->maximum();
            d["step"] = box->singleStep();
            d["value"] = box->value();
        } else if (auto decimal = qobject_cast<QDoubleSpinBox *>(w)) {
            d["minimum"] = decimal->minimum();
            d["maximum"] = decimal->maximum();
            d["step"] = decimal->singleStep();
            d["decimals"] = decimal->decimals();
            d["value"] = decimal->value();
        }
        if (auto view = qobject_cast<QAbstractItemView *>(w)) {
            d["viewport"] = id(view->viewport());
            if (view->currentIndex().isValid()) {
                d["currentIndex"] = view->currentIndex().row();
                d["text"] = view->currentIndex().data().toString();
            }
        }
        if (auto combo = qobject_cast<QComboBox *>(w))
            d["index"] = combo->currentIndex();
        if (!w->toolTip().isEmpty())
            d["tooltip"] = w->toolTip();
        if (auto l = qobject_cast<QLabel *>(w))
            d["text"] = l->text();
        else if (auto b = qobject_cast<QAbstractButton *>(w)) {
            d["text"] = b->text();
            d["checked"] = b->isChecked();
        } else if (auto c = qobject_cast<QComboBox *>(w))
            d["text"] = c->currentText();
        else if (auto line = qobject_cast<QLineEdit *>(w))
            d["text"] = line->text();
        else if (auto text = qobject_cast<QTextEdit *>(w))
            d["text"] = text->toPlainText();
        else if (auto plain = qobject_cast<QPlainTextEdit *>(w))
            d["text"] = plain->toPlainText();
        else if (auto tabs = qobject_cast<QTabBar *>(w))
            d["text"] = tabs->tabText(tabs->currentIndex());
        else if (auto s = qobject_cast<QAbstractSpinBox *>(w))
            d["text"] = s->text();
    } else if (auto a = qobject_cast<QAction *>(o)) {
        d["text"] = a->text();
        d["enabled"] = a->isEnabled();
        d["shortcut"] = a->shortcut().toString();
    }
    if (qobject_cast<QWidget *>(o))
        verbs << "image" << "focus" << "pointer" << "wheel" << "key" << "drop" << "transfer";
    if (qobject_cast<QAction *>(o) || qobject_cast<QAbstractButton *>(o))
        verbs << "activate";
    if (qobject_cast<QComboBox *>(o) || qobject_cast<QTabBar *>(o) ||
        qobject_cast<QAbstractItemView *>(o))
        verbs << "items" << "select";
    if (qobject_cast<QTreeView *>(o))
        verbs << "expand";
    if (qobject_cast<QMenu *>(o) || qobject_cast<QMenuBar *>(o) ||
        (qobject_cast<QToolButton *>(o) && qobject_cast<QToolButton *>(o)->menu()))
        verbs << "menuItems";
    if (qobject_cast<QAbstractItemView *>(o))
        verbs << "edit" << "cell";
    if (qobject_cast<QFileDialog *>(o))
        verbs << "file";
    if (qobject_cast<QDialog *>(o))
        verbs << "reject";
    auto button = qobject_cast<QAbstractButton *>(o);
    if (qobject_cast<QLineEdit *>(o) || qobject_cast<QTextEdit *>(o) ||
        qobject_cast<QPlainTextEdit *>(o) || qobject_cast<QAbstractSpinBox *>(o) ||
        qobject_cast<QAbstractSlider *>(o) || (button && button->isCheckable()))
        verbs << "set";
    d["operations"] = QJsonArray::fromStringList(verbs);
    return d;
}

QJsonArray AgentWorkspace::rowPathFromCommand(const QJsonObject &command) {
    if (command.contains("index")) {
        if (command["index"].isArray())
            return command["index"].toArray();
        if (command["index"].isDouble())
            return QJsonArray{command["index"].toInt(-1)};
    }
    if (command.contains("path") && command["path"].isArray())
        return command["path"].toArray();
    if (command.contains("row") && command["row"].isDouble())
        return QJsonArray{command["row"].toInt(-1)};
    return {};
}

QString AgentWorkspace::invalidRowPathMessage(QAbstractItemView *view) {
    const int rows = view && view->model() ? view->model()->rowCount(view->rootIndex()) : 0;
    if (rows <= 0)
        return QStringLiteral(
            "This view currently has 0 rows (expected index: [row] or index: row)");
    return QString("Select a valid row path using index: [row] or index: row (valid rows: 0..%1)")
        .arg(rows - 1);
}

QModelIndex AgentWorkspace::modelIndex(QAbstractItemView *view, const QJsonArray &path,
                                       int column) {
    if (!view->model())
        throw Error("Control has no model");
    if (path.isEmpty())
        return QModelIndex{};
    QModelIndex index = view->rootIndex();
    for (int i = 0; i < path.size(); ++i) {
        index = view->model()->index(path[i].toInt(-1), i + 1 == path.size() ? column : 0, index);
        if (!index.isValid())
            throw Error(invalidRowPathMessage(view));
    }
    return index;
}
} // namespace lordly
