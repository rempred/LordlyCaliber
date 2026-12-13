#pragma once
#include <QDir>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QVector>
#include <memory>

namespace lordly {
struct AgentOwnership {
    struct Part {
        int owner;
        qint64 romOffset, address, size;
        QString symbol;
    };

    struct Binding {
        int owner;
        QString name;
        QJsonValue address;
    };

    QJsonObject catalog, index;
    QJsonArray imports, owners;
    QVector<Binding> bindings;
    QHash<QString, int> ownerBySourcePath;
    QStringList searchTexts;

    QMap<int, Part> partsAt(qint64 address, const QString &space) const;

    enum Use { Search, Symbols };
    static QString cacheKey(const QDir &root);
    static std::shared_ptr<const AgentOwnership> load(const QDir &root, Use use);

  private:
    QVector<Part> parts_;
};
} // namespace lordly
