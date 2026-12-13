#pragma once
#include "engine/expanded_promotion_resource.h"
#include "rebuild/class_menu_layout.h"
#include "rebuild/compiler.h"
#include <QJsonObject>

namespace lordly {
QByteArray classPatchSource(quint32 start);
CompiledModule compilePromotionOwner(const Compiler &, const QString &directory,
                                     const QJsonObject &owner, const ClassMenuLayout *layout = nullptr);

struct PromotionRuntimeBuild {
    ClassMenuLayout layout;
    ClassRuntimeInventory inventory;
    QMap<quint32, QByteArray> owners;
    QByteArray container;
};
// Compiles the menu owners. The normal exporter installs this together with
// class data, description routing and save support.
PromotionRuntimeBuild buildPromotionRuntime(const Rom &source, const ClassDataLayout &classes,
                                            const Promotion &promotion, const Compiler &compiler,
                                            const QString &directory, bool familyTabs = false);
} // namespace lordly
