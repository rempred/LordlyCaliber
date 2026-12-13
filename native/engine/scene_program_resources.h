#pragma once
#include "engine/director.h"
#include <QByteArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QString>
#include <QVector>
#include <optional>
namespace lordly {
struct SceneProgramMember {
    quint32 offset = 0, size = 0;
    QVector<quint32> references;
};
struct AuthoredSceneBuild {
    QString id, name;
    int selector = -1;
    QByteArray program;
};
struct SceneEventBuild {
    QMap<int, QByteArray> rows;
    QMap<QString, int> bindings;
    QJsonObject flags;
};
struct SceneProgramPlacement {
    quint32 offset = 0, allocation = 0;
    QMap<quint32, SceneProgramMember> members;
    QVector<AuthoredSceneBuild> authored;
    QMap<QString, int> eventBindings;
    QSet<int> eventRows;
    QJsonObject eventFlags;
};
class SceneProgramResources {
  public:
    static constexpr int descriptorOffset = 0x27c4700, descriptorSize = 96;
    static constexpr quint32 expandedEventDirectory = 0x27c5800;
    static int eventRowCount(const Rom &);
    static quint32 eventWord(int row);
    static std::optional<SceneProgramPlacement> placement(const Rom &);
    static QByteArray rebuild(const Rom &, const QMap<quint32, QByteArray> &compiled,
                              const std::optional<QVector<AuthoredSceneBuild>> &authored = {},
                              const SceneEventBuild *events = nullptr);
};
} // namespace lordly
