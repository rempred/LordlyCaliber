#pragma once
#include <QByteArray>
namespace lordly {
struct AcceptedRomCoverage {
    int codeRegions = 0;
    int dataRegions = 0;
    int retainedRegions = 0;
};
// The application build compiles and authenticates the complete accepted C
// library. Exports reuse that baseline, retaining project/foreign modifications.
QByteArray acceptedRomBytes(int romOffset, int size);
void restoreAcceptedRomRange(QByteArray &image, quint32 offset, quint32 size);
void restoreAcceptedRomSlice(QByteArray &slice, quint32 romOffset);
AcceptedRomCoverage applyAcceptedRom(QByteArray &image);
}
