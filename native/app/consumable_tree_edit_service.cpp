#include "app/consumable_tree_edit_service.h"
#include "engine/consumable_tree.h"
#include "engine/project.h"
#include <algorithm>

namespace lordly {
namespace {
QJsonObject emptyIf() {
    return {{"type", "if"}, {"condition", ConsumableTree::condition("alive")}};
}
}

int ConsumableTreeEditService::add(int selected, bool condition) {
    const int branch = model_.insertionBranch(selected, condition);
    const auto &current = model_.node(selected);
    const int position = current.parent == branch ? model_.index(selected) + 1
                                                  : model_.node(branch).children.size();
    return model_.insert(branch, position, condition ? emptyIf() : ConsumableTree::action("heal"));
}

int ConsumableTreeEditService::replace(int id, const QJsonObject &fields) {
    model_.nodes_[id].fields = fields;
    return id;
}

int ConsumableTreeEditService::move(int id, int branch, int position) {
    const int parent = model_.node(id).parent;
    if (model_.node(id).branch() || !model_.node(branch).branch())
        throw Error("Select a step and a destination branch.");
    for (int ancestor = branch; ancestor >= 0; ancestor = model_.node(ancestor).parent)
        if (ancestor == id)
            throw Error("A condition cannot move into its own branch.");
    model_.nodes_[parent].children.removeOne(id);
    auto &children = model_.nodes_[branch].children;
    children.insert(position < 0 ? children.size() : position, id);
    model_.nodes_[id].parent = branch;
    return id;
}

int ConsumableTreeEditService::wrap(int id) {
    const int wrapper = model_.insert(model_.node(id).parent, model_.index(id), emptyIf());
    move(id, model_.node(wrapper).children.first());
    return wrapper;
}

int ConsumableTreeEditService::unwrap(int id, Keep keep) {
    const int parent = model_.node(id).parent;
    int position = model_.index(id);
    QList<int> retained;
    if (keep != Keep::Neither) {
        const int arm = model_.node(id).children[keep == Keep::Then ? 0 : 1];
        retained = model_.node(arm).children;
    }
    for (int child : retained)
        move(child, parent, position++);
    remove(id);
    return retained.value(0, parent);
}

int ConsumableTreeEditService::remove(int id) {
    const int parent = model_.node(id).parent;
    const int position = model_.index(id);
    auto &siblings = model_.nodes_[parent].children;
    siblings.removeAt(position);
    const int next = siblings.value(std::min(position, int(siblings.size()) - 1), parent);
    model_.erase(id);
    return next;
}
} // namespace lordly
