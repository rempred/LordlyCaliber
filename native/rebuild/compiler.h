#pragma once
#include "engine/project.h"
#include "rebuild/compilation_cache.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QVector>
#include <functional>

namespace lordly {
// Delivered on the build's calling thread. Consumers must marshal UI updates.
// Stages measure completed work, not an estimate of remaining time.
struct BuildProgress {
    static constexpr int stageCount = 8;
    int stage = 0;
    QString title;
    QString activity;
    QStringList messages;
    int completed = 0;
    int total = 0; // Zero means the current operation has no measurable total.
};
using BuildProgressCallback = std::function<void(const BuildProgress &)>;
struct CompiledAddressReference {
    QString symbol;
    quint32 highOffset = 0, lowOffset = 0;
    qint32 addend = 0;
};
struct CompiledModule {
    QByteArray bytes;
    quint32 address = 0;
    QMap<QString, quint32> entries;
    QMap<QString, quint32> symbols;
    QMap<QString, QByteArray> dataSections;
    quint32 bssBytes = 0;
    quint32 functionExtent = 0;
    QVector<CompiledAddressReference> addressReferences;
    QByteArray fitOwner(qsizetype size) const;
};
struct CompiledOwner {
    QByteArray code;
    QMap<quint32, QByteArray> tables;
};
class Compiler {
  public:
    explicit Compiler(QString toolsRoot, std::function<void(const QString &, int, int)> activity = {},
                      QString nativeRoot = ":");
    QByteArray compile(const QByteArray &source, const QString &directory, const QString &name,
                       quint32 address, const QString &section,
                       const QMap<QString, QByteArray> &headers = {},
                       const QMap<QString, quint32> &symbols = {},
                       bool inlineReadOnlyData = false) const;
    QByteArray compileData(const QByteArray &bytes, const QString &directory,
                           const QString &name) const;
    CompiledModule compileModule(const QByteArray &source, const QString &directory,
                                 const QString &name, quint32 address,
                                 const QMap<QString, QByteArray> &headers = {},
                                 const QMap<QString, quint32> &symbols = {},
                                 bool inlineReadOnlyData = false) const;
    CompiledModule compileMultiPartModule(const QByteArray &source, const QString &directory,
                                          const QString &name, quint32 address,
                                          const QMap<QString, quint32> &dataSectionAddresses,
                                          const QMap<QString, QByteArray> &headers = {},
                                          const QMap<QString, quint32> &symbols = {}) const;
    CompiledModule compileExpansionModule(const QByteArray &source, const QString &directory,
                                          const QString &name, quint32 address, bool assemblyInput,
                                          const QMap<QString, QByteArray> &headers = {},
                                          const QMap<QString, quint32> &symbols = {}) const;
    void authenticate() const;
    void setProjectModules(const QJsonArray &patches);
    void verifyProjectModules(QStringList &report) const;
    void collectModuleInventory(QJsonArray *target) { moduleInventory_ = target; }
    // Compile authenticated original C at its exact game address; cached output
    // must still pass the original owner checks.
    // Small, separately bounded mod hooks may then be applied by the caller.
    QJsonObject acceptedOwner(quint32 romStart) const;
    QByteArray compileAcceptedOwner(quint32 romStart, const QString &directory,
                                    const QString &name) const;
    // Maintained C adaptation with qualified original allocation and table layout.
    CompiledOwner compileQualifiedOwner(const QJsonObject &owner, const QString &directory,
                                        const QString &name) const;
    QByteArray assembleOwner(const QByteArray &source, const QString &directory,
                             const QString &name, quint32 address,
                             const QMap<QString, quint32> &symbols = {},
                             bool preserveInstructionPositions = false) const;
    int reusedUnits() const { return cache_.hits(); }
    int compiledUnits() const { return cache_.misses(); }

  private:
    CompiledOwner compileTuOwner(const QJsonObject &owner, const QString &directory,
                                 const QString &name) const;
    QByteArray compileAtLayout(const QByteArray &source, const QString &directory,
                               const QString &name, quint32 address, const QString &section,
                               const QMap<QString, QByteArray> &headers,
                               const QMap<QString, quint32> &symbols, bool inlineReadOnlyData,
                               const QJsonObject &fixedLayout) const;
    void run(const QString &tool, const QStringList &args, const QString &directory) const;
    QString root_, nativeRoot_;
    mutable QJsonObject producerPlans_;
    mutable QMap<QByteArray, QByteArray> linkedProducers_;
    std::function<void(const QString &, int, int)> activity_;
    mutable CompilationCache cache_;
    QMap<QString,QJsonObject> projectModules_;
    mutable QSet<QString> builtProjectModules_;
    QJsonArray *moduleInventory_ = nullptr;
};
struct BuildResult {
    QByteArray image;
    QStringList report;
};
BuildResult rebuild(const Project &project, const QString &toolsRoot, const QString &workDirectory,
                    const BuildProgressCallback &progress = {}, QJsonArray *moduleInventory = nullptr,
                    QJsonArray *stepInventory = nullptr);
void exportRom(const Project &project, const BuildResult &build, const QString &path,
               const BuildProgressCallback &progress = {});
} // namespace lordly
