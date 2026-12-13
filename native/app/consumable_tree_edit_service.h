#pragma once
#include "app/consumable_tree_model.h"

namespace lordly {
// Apply to a copy. Publish it only after validating the complete program.
class ConsumableTreeEditService {
  public:
    explicit ConsumableTreeEditService(ConsumableTreeModel &model) : model_(model) {}
    enum class Keep { Then, Else, Neither };
    int add(int selected, bool condition);
    int replace(int id, const QJsonObject &fields);
    int move(int id, int branch, int position = -1);
    int wrap(int id);
    int unwrap(int id, Keep keep);
    int remove(int id);

  private:
    ConsumableTreeModel &model_;
};
} // namespace lordly
