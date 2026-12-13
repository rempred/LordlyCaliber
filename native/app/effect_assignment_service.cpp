#include "app/effect_assignment_service.h"
#include "app/attack_catalog_model.h"
#include "app/attack_controls.h"
#include "app/attack_effect_assignment.h"
#include "app/custom_content.h"
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QUndoStack>
#include <QVBoxLayout>
namespace lordly {
using attack_controls::note;
int assignComposedEffect(Project *project, QUndoStack *undo, const SpriteAsset &asset, int attack,
                         bool duplicate) {
    auto next = *project;
    next.loadAttacks();
    if (!canAssignAttackEffect(next, attack))
        throw Error("Choose an existing attack or a resolved spell");
    if (duplicate)
        attack = next.createAttack(asset.name, attack);
    auto data = *next.attacks();
    auto row = data.entry(attack);
    row.visual = replaceVisualSource(row.visual, asset);
    data.set(attack, row);
    next.setAttacks(data.json());
    pushContentProject(project, undo, std::move(next), "Assign composed effect");
    return attack;
}
void chooseEffectAttack(Project *project, QUndoStack *undo, const SpriteAsset &asset,
                        QWidget *parent) {
    QDialog dialog(parent);
    dialog.setWindowTitle("Assign effect to an attack");
    dialog.resize(460, 560);
    auto layout = new QVBoxLayout(&dialog);
    auto search = new QLineEdit;
    search->setPlaceholderText("Find an attack…");
    layout->addWidget(search);
    auto list = new QListWidget;
    layout->addWidget(list, 1);

    for (int id : AttackCatalogModel(*project).ids(AttackCatalogModel::Resolved)) {
        auto item = new QListWidgetItem(
            QString("%1 · %2").arg(id).arg(AttackData::displayName(project->attacks()->entry(id))),
            list);
        item->setData(Qt::UserRole, id);
    }
    QObject::connect(search, &QLineEdit::textChanged, &dialog, [list](const QString &text) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setHidden(!list->item(i)->text().contains(text, Qt::CaseInsensitive));
    });
    auto copy = new QCheckBox("Create a new attack from the selected attack");
    copy->setChecked(true);
    layout->addWidget(copy);
    note("A new attack keeps the selected attack's damage, targeting and class animation as its "
         "starting settings. "
         "Uncheck to replace the selected attack's effect for every class using it. Effect copies "
         "stay independent.",
         layout);
    auto appearance = note(visualReplacementNotice, layout);
    QObject::connect(list, &QListWidget::currentItemChanged, &dialog,
                     [project, appearance](QListWidgetItem *item) {
                         const int id = item ? item->data(Qt::UserRole).toInt() : 0;
                         appearance->setVisible(
                             id && project->attacks()->entry(id).visual.nativeEdited());
                     });
    list->setCurrentRow(0);
    auto notice = note({}, layout);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText("Assign effect");
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        try {
            if (!list->currentItem() || list->currentItem()->isHidden())
                throw Error("Select a visible attack");
            assignComposedEffect(project, undo, asset,
                                 list->currentItem()->data(Qt::UserRole).toInt(),
                                 copy->isChecked());
            dialog.accept();
        } catch (const std::exception &e) {
            notice->setText(QString::fromUtf8(e.what()));
        }
    });
    dialog.exec();
}
} // namespace lordly
