#pragma once
#include "app/agent_workspace.h"
#include <QJsonArray>
#include <QHash>
#include <QModelIndex>
#include <QPointer>
#include <QWidget>

class QAbstractItemView;

namespace lordly {
class MainWindow;

class AgentWorkspace {
  public:
    AgentWorkspace(MainWindow &window, QStringList inputs, const QString &tools);
    QJsonValue handle(const QJsonObject &command);

  private:
    QJsonValue controlCommand(WorkspaceOp op, const QJsonObject &command, QWidget *root);
    QJsonValue interact(WorkspaceOp op, const QJsonObject &command, QWidget *root, QObject *obj,
                        Qt::KeyboardModifiers modifiers);
    int id(QObject *o);
    QJsonObject describe(QObject *o);
    static QJsonArray rowPathFromCommand(const QJsonObject &command);
    static QString invalidRowPathMessage(QAbstractItemView *view);
    static QModelIndex modelIndex(QAbstractItemView *view, const QJsonArray &path, int column = 0);

    MainWindow &window_;
    QStringList inputs_;
    QString tools_;
    QPointer<QWidget> preferred_;
    QVector<QPointer<QObject>> objects_;
    QHash<QObject *, int> ids_;
    Qt::MouseButtons held_;
};
} // namespace lordly
