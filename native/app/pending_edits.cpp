#include "app/pending_edits.h"
#include "app/workspace_registry.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <algorithm>

namespace lordly {
EditStatusRegistry::EditStatusRegistry(QWidget *root) {
    for (auto panel : root->findChildren<PendingEdits *>()) {
        if (!panel->entries)
            continue;
        const auto issues = panel->entries();
        if (!issues.isEmpty()) {
            panels.append(panel);
            entries += issues;
        }
    }
    std::stable_partition(entries.begin(), entries.end(), [](const auto &entry) {
        return entry.kind == EditStatusKind::Invalid;
    });
}

QString EditStatusRegistry::applyAll(int &failedRow) const {
    if (!entries.isEmpty() && entries.first().kind == EditStatusKind::Invalid)
        return "Invalid edit in " + entries.first().label + ". " + entries.first().explanation;
    QStringList errors, applied;
    int row = 0;
    for (auto panel : panels) {
        const auto drafts = panel->entries();
        QString error;
        try {
            if (!panel->apply)
                error = "Complete this draft in its editor.";
            else if (panel->validate)
                error = panel->validate();
        } catch (const std::exception &e) {
            error = QString::fromUtf8(e.what());
        }
        if (!error.isEmpty()) {
            if (errors.isEmpty()) failedRow = row;
            errors << drafts.first().label + " · " + error;
        }
        row += drafts.size();
    }
    if (!errors.isEmpty())
        return "No changes applied. " + errors.join("\n");
    for (auto panel : panels) {
        QStringList labels;
        for (const auto &draft : panel->entries()) labels << draft.label;
        QString failure;
        try {
            if (!panel->apply())
                failure = "Review the draft in its editor.";
        } catch (const std::exception &e) {
            failure = QString::fromUtf8(e.what());
        }
        if (!failure.isEmpty()) {
            const auto result = applied.isEmpty() ? QString("No changes applied.")
                : "Applied " + applied.join(", ") + ".";
            return result + " Could not apply " + labels.join(", ") + ". " +
                   failure;
        }
        applied += labels;
    }
    return {};
}

QVector<PendingEdit> pendingEdits(QWidget *root) {
    auto entries = EditStatusRegistry(root).entries;
    entries.removeIf([](const auto &entry) { return entry.kind != EditStatusKind::Pending; });
    return entries;
}

bool resolvePendingEdits(QWidget *root, const QString &operation,
                         const std::function<void(const EditLocation &)> &navigate,
                         const EditLocation &preferred) {
    EditStatusRegistry status(root);
    if (status.entries.isEmpty())
        return true;
    QDialog dialog(root);
    dialog.setObjectName("pendingEditsDialog");
    dialog.setWindowTitle("Pending changes");
    dialog.resize(680, 360);
    auto layout = new QVBoxLayout(&dialog);
    auto help = new QLabel("Review or resolve these edits before " + operation + ".");
    help->setWordWrap(true);
    layout->addWidget(help);
    auto list = new QListWidget;
    list->setObjectName("pendingEditsList");
    list->setWordWrap(true);
    layout->addWidget(list);
    auto notice = new QLabel;
    notice->setTextFormat(Qt::PlainText);
    notice->setWordWrap(true);
    layout->addWidget(notice);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto apply = buttons->addButton("Apply all", QDialogButtonBox::AcceptRole);
    apply->setObjectName("pendingApplyAll");
    auto discard = buttons->addButton("Discard all", QDialogButtonBox::DestructiveRole);
    discard->setObjectName("pendingDiscardAll");
    auto review = buttons->addButton("Review selected", QDialogButtonBox::ActionRole);
    review->setObjectName("pendingReview");
    layout->addWidget(buttons);
    auto populate = [&] {
        list->clear();
        for (const auto &entry : status.entries) {
            QString text = entry.kind == EditStatusKind::Invalid ? "Invalid · " : "Pending · ";
            text += entry.label;
            if (!entry.fieldLabel.isEmpty()) text += " · " + entry.fieldLabel;
            if (!entry.explanation.isEmpty()) text += "\n" + entry.explanation;
            list->addItem(text);
        }
        int selected = 0;
        for (int i = 0; i < status.entries.size(); ++i) {
            const auto &where = status.entries[i].location;
            if (where.editor == preferred.editor && where.id == preferred.id) {
                selected = i;
                break;
            }
        }
        list->setCurrentRow(selected);
        apply->setEnabled(!status.entries.isEmpty() && status.entries.first().kind != EditStatusKind::Invalid);
        discard->setEnabled(std::all_of(status.panels.begin(), status.panels.end(),
                                        [](auto panel) { return bool(panel->discard); }));
    };
    populate();
    int reviewRow = -1;
    QObject::connect(review, &QPushButton::clicked, &dialog, [&] {
        reviewRow = list->currentRow();
        dialog.reject();
    });
    QObject::connect(list, &QListWidget::itemActivated, review, &QPushButton::click);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(apply, &QPushButton::clicked, &dialog, [&] {
        int failedRow = -1;
        const auto error = status.applyAll(failedRow);
        if (!error.isEmpty()) {
            status = EditStatusRegistry(root);
            populate();
            if (failedRow >= 0)
                list->setCurrentRow(failedRow);
            notice->setText(error);
            return;
        }
        if (EditStatusRegistry(root).entries.isEmpty())
            dialog.accept();
    });
    QObject::connect(discard, &QPushButton::clicked, &dialog, [&] {
        for (auto panel : status.panels)
            panel->discard();
        status = EditStatusRegistry(root);
        if (status.entries.isEmpty())
            dialog.accept();
        else
            populate();
    });
    const bool resolved = dialog.exec() == QDialog::Accepted;
    if (reviewRow >= 0 && reviewRow < status.entries.size()) {
        const auto &entry = status.entries[reviewRow];
        navigate(entry.location);
        if (entry.field)
            WorkspaceRegistry::reveal(entry.field);
    }
    return resolved;
}
} // namespace lordly
