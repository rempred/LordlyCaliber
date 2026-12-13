#pragma once
#include "engine/dialogues.h"
#include <QJsonObject>

namespace lordly {
Dialogues::Table parseDialogueTable(const QJsonObject &o);
bool hasDialoguePayload(const QJsonObject &obj);
QByteArray encodeDialoguePayload(const QJsonObject &obj, const Dialogues &dlg, Dialogues::Table tbl,
                                 int arc, int existingEntry);
} // namespace lordly
