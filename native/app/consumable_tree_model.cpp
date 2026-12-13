#include "app/consumable_tree_model.h"

namespace lordly {
ConsumableTreeModel::ConsumableTreeModel(const QJsonArray &steps) {
    insert(-1, 0, {});
    for (const auto &step : steps)
        insert(0, node(0).children.size(), step.toObject());
}

int ConsumableTreeModel::insert(int parent, int position, QJsonObject fields) {
    const int id = nextId_++;
    const bool condition = fields.value("type") == "if";
    const auto yes = fields.take("then").toArray();
    const auto no = fields.take("else").toArray();
    nodes_.insert(id, {parent, fields, {}});
    if (parent >= 0)
        nodes_[parent].children.insert(position, id);
    if (condition) {
        for (const auto &arm : {yes, no}) {
            const int branch = insert(id, node(id).children.size(), {});
            for (const auto &step : arm)
                insert(branch, node(branch).children.size(), step.toObject());
        }
    }
    return id;
}

void ConsumableTreeModel::erase(int id) {
    const auto removed = nodes_.take(id);
    for (int child : removed.children)
        erase(child);
}

int ConsumableTreeModel::index(int id) const {
    return id ? node(node(id).parent).children.indexOf(id) : -1;
}

QList<int> ConsumableTreeModel::path(int id) const {
    QList<int> result;
    for (; id > 0; id = node(id).parent)
        result.prepend(index(id));
    return result;
}

int ConsumableTreeModel::at(const QList<int> &path) const {
    int id = 0;
    for (int index : path) {
        id = node(id).children.value(index, -1);
        if (id < 0)
            return -1;
    }
    return id;
}

int ConsumableTreeModel::initialSelection() const {
    const int effect = at({0, 0, 0});
    return effect < 0 ? node(0).children.value(0) : effect;
}

QJsonArray ConsumableTreeModel::steps(int branch) const {
    QJsonArray result;
    for (int id : node(branch).children) {
        const auto &step = node(id);
        auto fields = step.fields;
        if (step.condition()) {
            fields["then"] = steps(step.children[0]);
            fields["else"] = steps(step.children[1]);
        }
        result.append(fields);
    }
    return result;
}

int ConsumableTreeModel::stepCount(int id) const {
    int count = node(id).branch() ? 0 : 1;
    for (int child : node(id).children)
        count += stepCount(child);
    return count;
}

int ConsumableTreeModel::insertionBranch(int selected, bool addIf) const {
    const auto &current = node(selected);
    if (current.condition())
        return current.children.first();
    if (!current.branch())
        return current.parent;
    if (!selected && !addIf)
        for (int child : current.children)
            if (node(child).condition())
                return node(child).children.first();
    return selected;
}
bool ConsumableTreeModel::isEffect(int id) const {
    return nodes_.contains(id) && !node(id).branch() && !node(id).condition();
}

QList<int> ConsumableTreeModel::destinations(int effect) const {
    QList<int> result;
    if (!isEffect(effect))
        return result;
    for (auto it = nodes_.cbegin(); it != nodes_.cend(); ++it) {
        if (!it->branch() || it.key() == node(effect).parent)
            continue;
        if (it.key() == 0 && insertionBranch(0, false) != 0)
            continue;
        result.append(it.key());
    }
    return result;
}
} // namespace lordly
