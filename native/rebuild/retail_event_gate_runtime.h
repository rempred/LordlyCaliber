#pragma once
#include "rebuild/compiler.h"
namespace lordly {
CompiledModule buildRetailEventGateRuntime(const Compiler &,const QString &directory,quint32 address);
quint32 eventVmFeatures(const QByteArray &image);
void linkEventVm(QByteArray &image, const Rom &source, const Compiler &compiler,
                 const QString &directory, quint32 gate, quint32 campaign);
}
