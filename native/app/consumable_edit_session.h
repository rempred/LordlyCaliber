#pragma once
#include "engine/project.h"
#include <QUndoStack>

namespace lordly {
class ConsumableEditSession {
  public:
    ConsumableEditSession(Project *project, QUndoStack *undo) : project_(project), undo_(undo) {}
    struct Draft {
        QString key;
        QJsonObject source, values;
        bool description;
    };
    const QMap<int, Draft> &drafts() const { return drafts_; }
    void remember(int item, const QString &key, const QJsonObject &values, bool description);
    void discard(int item = -1);
    Project draftCandidate() const;
    void apply(int item = -1);
    void restoreAmount(int item, const QString &key, bool description);
    void restoreTree(int item);
    void commit(Project next, int item = -1, int step = -1);
    Project &project() const { return *project_; }

  private:
    Project *project_;
    QUndoStack *undo_;
    QMap<int, Draft> drafts_;
};
} // namespace lordly
