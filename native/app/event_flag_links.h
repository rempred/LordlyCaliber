#pragma once
#include "engine/project_references.h"
#include <functional>
class QUndoStack;
class QWidget;
namespace lordly {
class Project;
QWidget *eventFlagLinks(Project *, int row, int flag,
                        std::function<void(const EditLocation &)> openLocation,
                        QWidget *parent = nullptr);
QWidget *eventFlagLinks(Project *, int row, int flag,
                        std::function<void(int, int)> open, QWidget *parent = nullptr);
bool promptUseFlagInEventRow(Project *project, QUndoStack *undo, int flag, QWidget *parent,
                             std::function<void(const EditLocation &)> navigate = {},
                             std::function<void()> changed = {});
}
