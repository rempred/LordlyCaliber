#pragma once
#include <QListWidget>

namespace lordly {
inline QListWidgetItem *visibleSelectedItem(const QListWidget *list) {
    auto item = list ? list->currentItem() : nullptr;
    return item && !item->isHidden() ? item : nullptr;
}

inline void clearHiddenSelection(QListWidget *list) {
    if (list->currentItem() && !visibleSelectedItem(list))
        list->setCurrentItem(nullptr);
}
} // namespace lordly
