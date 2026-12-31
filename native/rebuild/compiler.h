#pragma once
#include "engine/project.h"
#include "rebuild/compilation_cache.h"
#include "rebuild/rebuild_pipeline.h"
#include "rebuild/tu_patch_compiler.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QProcessEnvironment>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QtTypes>
#include <QVector>
#include <functional>

namespace lordly {
namespace shift { class Build; }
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
    QMap<quint32, QByteArray> tables; // Rebuilt switch tables by ROM offset.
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
    const QString &toolsRoot() const { return root_; }
    using BindingObserver = std::function<void(quint32, quint32, const QMap<QString, quint32> &)>;
    void observeBindings(BindingObserver observer) { bindingObserver_ = std::move(observer); }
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
    CompiledModule compileTuPatch(const QByteArray &source, const QString &directory,
                                  const QString &name, const TuPatch &patch) const;
    QByteArray assembleOwner(const QByteArray &source, const QString &directory,
                             const QString &name, quint32 address,
                             const QMap<QString, quint32> &symbols = {},
                             bool preserveInstructionPositions = false) const;
    int reusedUnits() const { return cache_.hits(); }
    int compiledUnits() const { return cache_.misses(); }

  private:
    friend class shift::Build;
    QByteArray buildProducerObject(const QString &dir, const QJsonObject &plan, bool projected) const;
    QByteArray buildProducerObjects(const QString &dir, const QJsonObject &plan, bool projected,
                                    QByteArray *splitObjectOut) const;
    CompiledOwner compileTuOwner(const QJsonObject &owner, const QString &directory,
                                 const QString &name) const;
    QByteArray compileAtLayout(const QByteArray &source, const QString &directory,
                               const QString &name, quint32 address, const QString &section,
                               const QMap<QString, QByteArray> &headers,
                               const QMap<QString, quint32> &symbols, bool inlineReadOnlyData,
                               const QJsonObject &fixedLayout,
                               const QString &tuIncludes = {},
                               quint32 retailRomStart = 0) const;
    void run(const QString &tool, const QStringList &args, const QString &directory) const;
    QString root_, nativeRoot_;
    QProcessEnvironment cleanEnv_;
    mutable QJsonObject producerPlans_;
    mutable QMap<QByteArray, QByteArray> linkedProducers_;
    std::function<void(const QString &, int, int)> activity_;
    mutable CompilationCache cache_;
    QMap<QString,QJsonObject> projectModules_;
    mutable QSet<QString> builtProjectModules_;
    BindingObserver bindingObserver_;
    QJsonArray *moduleInventory_ = nullptr;
};
} // namespace lordly
