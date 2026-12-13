#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>

namespace lordly {
// IDs belong to the editing session only. A branch has children but no fields.
class ConsumableTreeModel {
  public:
    struct Node {
        int parent;
        QJsonObject fields;
        QList<int> children;
        bool branch() const { return fields.isEmpty(); }
        bool condition() const { return fields["type"] == "if"; }
    };
    explicit ConsumableTreeModel(const QJsonArray &steps = {});
    const Node &node(int id) const { return nodes_.constFind(id).value(); }
    int index(int id) const;
    QList<int> path(int id) const;
    int at(const QList<int> &path) const;
    int initialSelection() const;
    QJsonArray steps(int branch = 0) const;
    int stepCount(int id) const;
    int insertionBranch(int selected, bool addIf) const;
    bool isEffect(int id) const;
    QList<int> destinations(int effect) const;

  private:
    friend class ConsumableTreeEditService;
    int insert(int parent, int position, QJsonObject fields);
    void erase(int id);
    QMap<int, Node> nodes_;
    int nextId_ = 0;
};
} // namespace lordly
