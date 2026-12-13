#pragma once
#include <QAbstractTableModel>
#include <QStyledItemDelegate>
class QUndoStack;
namespace lordly {
class Project;
class AttackUsageModel final : public QAbstractTableModel {
    Q_OBJECT
  public:
    AttackUsageModel(Project *, QUndoStack *, QObject *);
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &, int) const override;
    QVariant headerData(int, Qt::Orientation, int) const override;
    Qt::ItemFlags flags(const QModelIndex &) const override;
    bool setData(const QModelIndex &, const QVariant &, int) override;
    bool select(int attack);
    void assign(int id, int rank, int attack, int count);
    int rowFor(int id) const;
    bool indirect(int row) const;

  private:
    Project *project_;
    QUndoStack *undo_;
    struct Row {
        int id;
        bool indirect;
        bool operator==(const Row &) const = default;
    };
    QVector<Row> rows_;
    int attack_ = -1;
};
class AttackUsageDelegate final : public QStyledItemDelegate {
  public:
    AttackUsageDelegate(Project *project, QObject *parent)
        : QStyledItemDelegate(parent), project_(project) {}
    QWidget *createEditor(QWidget *, const QStyleOptionViewItem &,
                          const QModelIndex &) const override;
    void setEditorData(QWidget *, const QModelIndex &) const override;
    void setModelData(QWidget *, QAbstractItemModel *, const QModelIndex &) const override;

  private:
    Project *project_;
};
} // namespace lordly
