#include "rebuild/scenario_rates.h"
namespace lordly {
QByteArray rebuildScenarioRates(const Rom &rom, const ScenarioRates &rates,
                                const EncounterRate &global, const Compiler &compiler,
                                const QString &directory) {
    const auto prior = ScenarioRates::placement(rom);
    EncounterRate::load(rom);
    if (!rates.hasOverrides()) {
        auto image = rom.bytes();
        if (prior) {
            image.replace(ScenarioRates::descriptorOffset, ScenarioRates::descriptorSize,
                          QByteArray(ScenarioRates::descriptorSize, char(-1)));
            if (qsizetype(prior->offset) + ScenarioRates::dataSize == image.size())
                image.truncate(prior->offset);
            else
                image.replace(prior->offset, ScenarioRates::dataSize,
                              QByteArray(ScenarioRates::dataSize, char(-1)));
        }
        return image;
    }
    if (!prior && rom.bytes().mid(ScenarioRates::descriptorOffset, ScenarioRates::descriptorSize) !=
                      QByteArray(ScenarioRates::descriptorSize, char(-1)))
        throw Error("Scenario-rate descriptor allocation is occupied");
    const auto offset = prior ? prior->offset : quint32((rom.bytes().size() + 15) & ~qsizetype(15));
    if (offset < 0x2800000 || quint64(offset) + ScenarioRates::dataSize > 0x4000000)
        throw Error("Scenario rates exceed the cartridge address range");
    const auto expected = rates.bytes(global);
    const auto data = compiler.compileData(expected, directory, "scenario_rates");
    if (data != expected)
        throw Error("Compiled scenario rates disagree with the project");
    auto image = rom.bytes();
    if (qsizetype(offset) + data.size() > image.size())
        image.append(QByteArray(offset + data.size() - image.size(), char(-1)));
    image.replace(offset, data.size(), data);
    QByteArray header(ScenarioRates::descriptorSize, 0);
    header.replace(0, 8, "LC05RATE");
    put32(header, 8, 2); // Wave A: func_0013C060 linked natively in ovl_07
    put32(header, 12, offset);
    put32(header, 16, ScenarioRates::dataSize);
    put32(header, 20, ScenarioRates::count);
    put32(header, 24, ScenarioRates::rowSize);
    put32(header, 28, crc32(data));
    put32(header, 32, 0);
    put32(header, 36, global.divisor());
    put32(header, 40, global.normalPassCount());
    put32(header, 44, global.alternatePassCount());
    put32(header, 60, crc32(header.first(60)));
    image.replace(ScenarioRates::descriptorOffset, header.size(), header);
    const auto rebuilt = Rom::fromBytes(image);
    if (ScenarioRates::load(rebuilt).json() != rates.json() ||
        EncounterRate::load(rebuilt).json() != global.json())
        throw Error("Scenario-rate rebuild failed readback");
    return image;
}
} // namespace lordly
