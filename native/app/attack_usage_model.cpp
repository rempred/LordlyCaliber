#include "app/attack_usage_model.h"
#include "app/attack_catalog_model.h"
#include "app/content_refresh.h"
#include "engine/project.h"
#include <QComboBox>
#include <QSpinBox>

namespace lordly {
namespace {
class AttackAssignments final : public DomainUndoCommand {
    Project *project_;
    int id_;
    QByteArray before_, after_;

  public:
    AttackAssignments(Project *p, int id, QByteArray before, QByteArray after)
        : DomainUndoCommand("Change class attacks", Domain::Classes), project_(p), id_(id),
          before_(std::move(before)), after_(std::move(after)) {}
    void undo() override {
        project_->replaceBytes(Table::Classes, id_, before_);
    }
    void redo() override {
        project_->replaceBytes(Table::Classes, id_, after_);
    }
};
int classAction(const Project &p, int id, int row) {
    const auto bytes = p.record(Table::Classes, id).bytes;
    int action = u8(bytes, 55 + 2 * row), owner = u8(bytes, 69);
    if (action == 255 && owner && owner < p.records(Table::Classes).size())
        action = u8(p.record(Table::Classes, owner).bytes, 55 + 2 * row);
    return action;
}

QString actionName(const Project &project, int action) {
    if (!action)
        return "None";
    if (action == 255)
        return "Inherit current class";
    if (!AttackCatalogModel(project).accepts(action, AttackCatalogModel::All))
        return QString("Unavailable ID %1").arg(action);
    return QString("%1 · %2").arg(action).arg(
        AttackData::displayName(project.attacks()->entry(action)));
}
} // namespace
AttackUsageModel::AttackUsageModel(Project *p, QUndoStack *undo, QObject *parent)
    : QAbstractTableModel(parent), project_(p), undo_(undo) {}
int AttackUsageModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : rows_.size();
}
int AttackUsageModel::columnCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : 7;
}
QVariant AttackUsageModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal)
        return {};
    return QStringList{"Class", "Front", "Count", "Middle", "Count", "Rear", "Count"}.value(
        section);
}
QVariant AttackUsageModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= rows_.size())
        return {};
    const auto &row = rows_[index.row()];
    if (role == Qt::UserRole)
        return row.id;
    if (role != Qt::DisplayRole && role != Qt::EditRole)
        return {};
    const auto &record = project_->record(Table::Classes, row.id);
    if (!index.column())
        return record.name + (row.indirect ? " (via spell array)" : "");
    const int value = u8(record.bytes, 54 + index.column());
    if (role == Qt::EditRole || !(index.column() % 2))
        return value;
    return actionName(*project_, value);
}
Qt::ItemFlags AttackUsageModel::flags(const QModelIndex &index) const {
    auto flags = QAbstractTableModel::flags(index);
    return index.column() > 0 ? flags | Qt::ItemIsEditable : flags;
}
bool AttackUsageModel::setData(const QModelIndex &index, const QVariant &input, int role) {
    if (role != Qt::EditRole || !index.isValid() || index.model() != this ||
        !(flags(index) & Qt::ItemIsEditable) || index.row() >= rows_.size())
        return false;
    bool ok = false;
    const int value = input.toInt(&ok);
    if (!ok || value < 0 || value > 255)
        return false;
    const int id = rows_[index.row()].id;
    const int rank = (index.column() - 1) / 2;
    const auto &bytes = project_->record(Table::Classes, id).bytes;
    if (index.column() % 2) {
        if (value != 0 && value != 255 &&
            !AttackCatalogModel(*project_).accepts(value, AttackCatalogModel::All))
            return false;
        assign(id, rank, value, u8(bytes, 56 + rank * 2));
    } else
        assign(id, rank, u8(bytes, 55 + rank * 2), value);
    return true;
}
void AttackUsageModel::assign(int id, int rank, int attack, int count) {
    auto before = project_->record(Table::Classes, id).bytes, after = before;
    put8(after, 55 + rank * 2, attack);
    put8(after, 56 + rank * 2, count);
    if (before != after)
        undo_->push(new AttackAssignments(project_, id, before, after));
}
int AttackUsageModel::rowFor(int id) const {
    for (int i = 0; i < rows_.size(); ++i)
        if (rows_[i].id == id)
            return i;
    return -1;
}
bool AttackUsageModel::indirect(int row) const {
    return row >= 0 && rows_[row].indirect;
}
bool AttackUsageModel::select(int attack) {
    const bool switched = attack_ != attack;
    attack_ = attack;
    QVector<Row> rows;
    const AttackCatalogModel catalog(*project_);
    QSet<int> arrays;
    for (int id : catalog.ids(AttackCatalogModel::SpellArrays))
        if (project_->attacks()->resolvedTargets(id).values().contains(attack))
            arrays.insert(id);
    for (const auto &record : project_->records(Table::Classes)) {
        if (!record.id || project_->contentDeleted("classes", record.id))
            continue;
        bool direct = false, via = false;
        for (int rank = 0; rank < 3; ++rank) {
            const int action = classAction(*project_, record.id, rank);
            direct |= action == attack;
            via |= arrays.contains(action);
        }
        if (direct || via)
            rows.append({record.id, via});
    }
    if (rows == rows_) {
        if (!rows.isEmpty())
            emit dataChanged(index(0, 0), index(rowCount() - 1, 6));
        return switched;
    }
    beginResetModel();
    rows_ = std::move(rows);
    endResetModel();
    return true;
}
QWidget *AttackUsageDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                           const QModelIndex &index) const {
    if (index.column() % 2) {
        auto editor = new QComboBox(parent);
        editor->setObjectName("attackClassAction");
        editor->addItem(actionName(*project_, 0), 0);
        for (int id : AttackCatalogModel(*project_).ids(AttackCatalogModel::All))
            editor->addItem(actionName(*project_, id), id);
        editor->addItem(actionName(*project_, 255), 255);
        auto self = const_cast<AttackUsageDelegate *>(this);
        connect(editor, &QComboBox::activated, self, [self, editor] {
            emit self->commitData(editor);
            emit self->closeEditor(editor);
        });
        return editor;
    }
    auto editor = new QSpinBox(parent);
    editor->setObjectName("attackClassCount");
    editor->setRange(0, 255);
    editor->setKeyboardTracking(false);
    return editor;
}
void AttackUsageDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const {
    const int value = index.data(Qt::EditRole).toInt();
    if (auto combo = qobject_cast<QComboBox *>(editor))
        combo->setCurrentIndex(combo->findData(value));
    else
        static_cast<QSpinBox *>(editor)->setValue(value);
}
void AttackUsageDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                       const QModelIndex &index) const {
    if (auto combo = qobject_cast<QComboBox *>(editor))
        model->setData(index, combo->currentData());
    else
        model->setData(index, static_cast<QSpinBox *>(editor)->value());
}
} // namespace lordly
