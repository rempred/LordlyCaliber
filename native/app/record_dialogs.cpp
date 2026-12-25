#include "app/record_dialogs.h"
#include "app/record_model.h"
#include "engine/project.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>

namespace lordly {
bool showRenameClassDialog(QWidget *parent, const Project &project, RecordModel &model, int id) {
    if (id < 0 || id >= model.rowCount())
        return false;
    QDialog dialog(parent);
    dialog.setObjectName("renameClassDialog");
    dialog.setWindowTitle("Rename class");
    dialog.resize(480, 270);
    auto body = new QVBoxLayout(&dialog);
    auto selectedClass = new QLabel(
        QString("Class %1 · %2")
            .arg(QString::number(id, 16).toUpper().rightJustified(2, '0'),
                 project.record(Table::Classes, id).name.simplified()));
    selectedClass->setTextFormat(Qt::PlainText);
    selectedClass->setWordWrap(true);
    body->addWidget(selectedClass);
    auto label = new QLabel("In-game class name (up to two lines)");
    auto name = new QPlainTextEdit(decodeText(project.classNameBytes(id)));
    name->setObjectName("renameClassName");
    name->setTabChangesFocus(true);
    label->setBuddy(name);
    body->addWidget(label);
    body->addWidget(name);
    auto error = new QLabel;
    error->setObjectName("renameClassError");
    error->setWordWrap(true);
    body->addWidget(error);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    body->addWidget(buttons);
    auto validate = [name, error, buttons] {
        try {
            encodeClassName(name->toPlainText());
            error->clear();
            buttons->button(QDialogButtonBox::Save)->setEnabled(true);
        } catch (const Error &e) {
            error->setText(QString::fromUtf8(e.what()));
            buttons->button(QDialogButtonBox::Save)->setEnabled(false);
        }
    };
    QObject::connect(name, &QPlainTextEdit::textChanged, &dialog, validate);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        const auto index = model.index(id, 1);
        if (name->toPlainText() == index.data(Qt::EditRole).toString() ||
            model.setData(index, name->toPlainText(), Qt::EditRole))
            dialog.accept();
    });
    validate();
    name->selectAll();
    name->setFocus();
    return dialog.exec() == QDialog::Accepted;
}

int showNewClassDialog(QWidget *parent, RecordModel &model) {
    bool accepted = false;
    const auto name = QInputDialog::getText(
        parent, "New class",
        "New class name\nStarts with 1 HP and 1 in each base stat, "
        "no equipment, attacks or family."
        "\nCharacter compatibility starts as None; assign a Class family and compatibility in Promotion."
        "\nKnight artwork and animations are assigned initially; "
        "review them in the class Overview.",
        QLineEdit::Normal, "New class", &accepted);
    if (!accepted)
        return -1;
    return model.createClass(name);
}

int showCopyClassDialog(QWidget *parent, const Project &project, RecordModel &model, int sourceId) {
    if (sourceId < 1)
        return -1;
    QDialog dialog(parent);
    dialog.setObjectName("copyClassDialog");
    dialog.setWindowTitle("Copy class");
    dialog.resize(460, 240);
    auto body = new QVBoxLayout(&dialog);
    auto nameLabel = new QLabel("New class name");
    auto nameEdit = new QLineEdit(
        decodeText(project.classNameBytes(sourceId)).replace('\n', ' ') + " copy");
    nameEdit->setObjectName("copyClassName");
    nameLabel->setBuddy(nameEdit);
    body->addWidget(nameLabel);
    body->addWidget(nameEdit);
    auto promotable = new QCheckBox(
        "Allow generic units to promote into this class (Class Change)");
    promotable->setObjectName("copyClassPromotable");
    promotable->setChecked(false);
    body->addWidget(promotable);
    auto equipmentSet = new QCheckBox(
        "Show in Buy Equipment Set menu");
    equipmentSet->setObjectName("copyClassEquipmentSet");
    equipmentSet->setChecked(false);
    body->addWidget(equipmentSet);
    QObject::connect(promotable, &QCheckBox::toggled, &dialog, [equipmentSet](bool checked) {
        equipmentSet->setChecked(checked);
    });
    auto hint = new QLabel(
        "Leave both unchecked for unique characters, bosses, or enemy-only variants so "
        "generic soldiers cannot promote into them and they stay out of the Buy Equipment Set menu.");
    hint->setWordWrap(true);
    hint->setStyleSheet("color: #6a5233;");
    body->addWidget(hint);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    body->addWidget(buttons);
    nameEdit->selectAll();
    nameEdit->setFocus();
    if (dialog.exec() != QDialog::Accepted)
        return -1;
    return model.appendClass(sourceId, nameEdit->text(), promotable->isChecked(),
                             equipmentSet->isChecked());
}

bool showRenameItemDialog(QWidget *parent, const Project &project, RecordModel &model, int id) {
    if (id < 0 || id >= model.rowCount())
        return false;
    const auto original = project.itemNameBytes(id);
    QDialog dialog(parent);
    dialog.setObjectName("renameItemDialog");
    dialog.setWindowTitle("Rename item");
    dialog.resize(460, 260);
    auto body = new QVBoxLayout(&dialog);
    auto title = new QLabel(
        QString("Item %1 · %2")
            .arg(QString::number(id, 16).toUpper().rightJustified(2, '0'),
                 decodeText(original).simplified()));
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    body->addWidget(title);
    auto form = new QFormLayout;
    auto name = new QPlainTextEdit(decodeText(original));
    name->setObjectName("renameItemName");
    name->setTabChangesFocus(true);
    name->setMaximumHeight(80);
    form->addRow("In-game name", name);
    auto font = new QComboBox;
    font->setObjectName("renameItemFont");
    font->addItem("Normal", int(ItemNameFont::Normal));
    font->addItem("Small", int(ItemNameFont::Small));
    font->setCurrentIndex(font->findData(int(itemNameFont(original))));
    form->addRow("In-game font", font);
    body->addLayout(form);
    auto help = new QLabel("Small fits more text and supports two lines. "
                           "Normal uses one line. Up to 32 characters; space varies by game screen.");
    help->setWordWrap(true);
    body->addWidget(help);
    auto error = new QLabel;
    error->setObjectName("renameItemError");
    error->setWordWrap(true);
    body->addWidget(error);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    body->addWidget(buttons);
    auto validate = [name, font, error, buttons, original] {
        try {
            if (name->toPlainText() != decodeText(original) ||
                font->currentData().toInt() != int(itemNameFont(original)))
                encodeItemName(name->toPlainText(), ItemNameFont(font->currentData().toInt()));
            error->clear();
            buttons->button(QDialogButtonBox::Save)->setEnabled(true);
        } catch (const Error &e) {
            error->setText(QString::fromUtf8(e.what()));
            buttons->button(QDialogButtonBox::Save)->setEnabled(false);
        }
    };
    QObject::connect(name, &QPlainTextEdit::textChanged, &dialog, validate);
    QObject::connect(font, &QComboBox::currentIndexChanged, &dialog, [font, name, validate] {
        if (font->currentData().toInt() == int(ItemNameFont::Normal))
            name->setPlainText(name->toPlainText().replace('\n', ' '));
        validate();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (model.renameItem(id, name->toPlainText(), ItemNameFont(font->currentData().toInt())))
            dialog.accept();
    });
    validate();
    name->selectAll();
    name->setFocus();
    return dialog.exec() == QDialog::Accepted;
}

int showNewItemDialog(QWidget *parent, RecordModel &model) {
    bool accepted = false;
    const auto name = QInputDialog::getText(parent, "New item", "Item name", QLineEdit::Normal,
                                            "New item", &accepted);
    if (!accepted)
        return -1;
    return model.createItem(name);
}

int showCopyItemDialog(QWidget *parent, const Project &project, RecordModel &model, int sourceId) {
    if (sourceId < 1)
        return -1;
    bool accepted = false;
    const auto name = QInputDialog::getText(
        parent, "Copy item", "New item name", QLineEdit::Normal,
        project.record(Table::Items, sourceId).name.simplified() + " copy", &accepted);
    if (!accepted)
        return -1;
    return model.appendItem(sourceId, name);
}

int showCreateWeaponTypeDialog(QWidget *parent, RecordModel &model, int itemId) {
    bool accepted = false;
    const auto name = QInputDialog::getText(
        parent, "Create weapon type",
        QString("Weapon type name (for example, Golem Arms)\n"
                "Classes accept weapons matching their default weapon's type.\n"
                "For golem-only weapons, use a new item and make it the golem's default weapon.\n") +
            (itemId >= 1 ? "The selected item will use this new type."
                         : "Choose this type on an item after creating it."),
        QLineEdit::Normal, {}, &accepted);
    if (!accepted)
        return -1;
    return model.createWeaponType(name, itemId);
}

bool showRenameConsumableDialog(QWidget *parent, Project &project, RecordModel &model, int id) {
    if (id < 1 || id >= model.rowCount())
        return false;
    if (!project.hasConsumableData()) {
        if (id >= 45)
            return false;
        project.loadNameTables();
        const int cap = project.nameTables()->consumableCapacity(id);
        bool accepted = false;
        const QString cur = project.record(Table::Consumables, id).name;
        const QString nextName = QInputDialog::getText(
            parent, "Rename consumable",
            QString("In-game consumable name (up to %1 characters):").arg(cap),
            QLineEdit::Normal, cur, &accepted);
        if (!accepted || nextName == cur)
            return false;
        return model.setData(model.index(id, 1), nextName, Qt::EditRole);
    }
    const auto original = project.consumableNameBytes(id);
    QDialog dialog(parent);
    dialog.setObjectName("renameConsumableDialog");
    dialog.setWindowTitle("Rename consumable");
    dialog.resize(460, 260);
    auto body = new QVBoxLayout(&dialog);
    auto title = new QLabel(
        QString("Consumable %1 · %2")
            .arg(QString::number(id, 16).toUpper().rightJustified(2, '0'),
                 decodeText(original).simplified()));
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    body->addWidget(title);
    auto form = new QFormLayout;
    auto name = new QPlainTextEdit(decodeText(original));
    name->setObjectName("renameConsumableName");
    name->setTabChangesFocus(true);
    name->setMaximumHeight(80);
    form->addRow("In-game name", name);
    auto font = new QComboBox;
    font->setObjectName("renameConsumableFont");
    font->addItem("Normal", int(ItemNameFont::Normal));
    font->addItem("Small", int(ItemNameFont::Small));
    font->setCurrentIndex(font->findData(int(itemNameFont(original))));
    form->addRow("In-game font", font);
    body->addLayout(form);
    auto help = new QLabel("Small fits more text and supports two lines. "
                           "Normal uses one line. Up to 32 characters; space varies by game screen.");
    help->setWordWrap(true);
    body->addWidget(help);
    auto error = new QLabel;
    error->setObjectName("renameConsumableError");
    error->setWordWrap(true);
    body->addWidget(error);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    body->addWidget(buttons);
    auto validate = [name, font, error, buttons, original] {
        try {
            if (name->toPlainText() != decodeText(original) ||
                font->currentData().toInt() != int(itemNameFont(original)))
                encodeItemName(name->toPlainText(), ItemNameFont(font->currentData().toInt()));
            error->clear();
            buttons->button(QDialogButtonBox::Save)->setEnabled(true);
        } catch (const Error &e) {
            error->setText(QString::fromUtf8(e.what()));
            buttons->button(QDialogButtonBox::Save)->setEnabled(false);
        }
    };
    QObject::connect(name, &QPlainTextEdit::textChanged, &dialog, validate);
    QObject::connect(font, &QComboBox::currentIndexChanged, &dialog, [font, name, validate] {
        if (font->currentData().toInt() == int(ItemNameFont::Normal))
            name->setPlainText(name->toPlainText().replace('\n', ' '));
        validate();
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        if (model.renameConsumable(id, name->toPlainText(),
                                   ItemNameFont(font->currentData().toInt())))
            dialog.accept();
    });
    validate();
    name->selectAll();
    name->setFocus();
    return dialog.exec() == QDialog::Accepted;
}

int showNewConsumableDialog(QWidget *parent, RecordModel &model) {
    bool accepted = false;
    const auto name = QInputDialog::getText(
        parent, "New consumable",
        "Consumable name\nStarts with a starter Heal 100 HP effect, 100 Goth price, "
        "and Heal Leaf icon. Edit its effects, icon, description, and price after creation.",
        QLineEdit::Normal, "New consumable", &accepted);
    if (!accepted)
        return -1;
    return model.createConsumable(name);
}

int showCopyConsumableDialog(QWidget *parent, const Project &project, RecordModel &model,
                             int sourceId) {
    if (sourceId < 1)
        return -1;
    bool accepted = false;
    const auto name = QInputDialog::getText(
        parent, "Copy consumable", "New consumable name", QLineEdit::Normal,
        project.record(Table::Consumables, sourceId).name.simplified() + " copy", &accepted);
    if (!accepted)
        return -1;
    return model.appendConsumable(sourceId, name);
}
} // namespace lordly
