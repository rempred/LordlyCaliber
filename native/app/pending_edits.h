#pragma once
#include "engine/change_report.h"
#include <QPointer>
#include <QWidget>
#include <functional>

namespace lordly {
enum class EditStatusKind { Pending, Invalid };
struct EditStatusEntry {
    QString label;
    EditLocation location;
    EditStatusKind kind = EditStatusKind::Pending;
    QString fieldLabel;
    QString explanation;
    QPointer<QWidget> field;
};
using PendingEdit = EditStatusEntry;

// Ownership follows the editor. The registry collects only live panels under the project.
class PendingEdits final : public QObject {
    Q_OBJECT
  public:
    explicit PendingEdits(QWidget *owner) : QObject(owner) {}
    std::function<QVector<EditStatusEntry>()> entries;
    std::function<QString()> validate;
    std::function<bool()> apply;
    std::function<void()> discard;
    void notify() { emit changed(); }
  signals:
    void changed();
};

struct EditStatusRegistry {
    explicit EditStatusRegistry(QWidget *root);
    QString applyAll(int &failedRow) const;
    QVector<EditStatusEntry> entries;
    QVector<PendingEdits *> panels;
};

QVector<PendingEdit> pendingEdits(QWidget *root);
bool resolvePendingEdits(QWidget *root, const QString &operation,
                         const std::function<void(const EditLocation &)> &navigate,
                         const EditLocation &preferred = {});
} // namespace lordly
