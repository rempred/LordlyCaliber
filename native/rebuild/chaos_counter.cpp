#include "rebuild/chaos_counter.h"
#include "engine/chaos_counter.h"
#include "engine/rom.h"
#include "engine/tool_artwork.h"
#include "rebuild/display_tools.h"
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace lordly {
void rebuildChaosCounter(const Project &project, const Compiler &compiler, const QString &directory,
                         BuildResult &result) {
    if (!project.tools()) return;
    const auto &setting = project.tools()->chaosCounter();
    if (!setting.enabled() && !setting.modified()) return;
    const auto original = ChaosCounter::load(project.rom());
    if (!original.available()) throw Error(original.unavailableReason());
    const auto sites = ChaosCounter::sites();
    const auto module = sites.last().toObject();
    QByteArray title;
    if (setting.enabled())
        title = original.enabled() ? project.rom().bytes().mid(module["rom"].toInt() + 0x700, 384)
                                   : chaosFrameTitle(Rom::fromBytes(result.image));
    for (const auto &value : sites) {
        const auto site = value.toObject();
        const int at = site["rom"].toInt(), size = site["size"].toInt();
        if (result.image.mid(at, size) != project.rom().bytes().mid(at, size))
            throw Error("Another rebuild owner overlaps the Chaos Frame counter");
        const auto bytes = site["name"] == "native-hook"
            ? compiler.compileQualifiedOwner(ChaosCounter::callOwner()[setting.enabled() ? "active" : "retail"].toObject(),
                                              directory, "chaos_task").code
            : compileDisplaySite(compiler, directory, "chaos", site, module, title, setting.enabled());
        ChaosCounter::validateCompiled(site, bytes, setting.enabled());
        result.image.replace(at, size, bytes);
    }
    const auto rebuilt = ChaosCounter::load(Rom::fromBytes(result.image));
    if (!rebuilt.available() || rebuilt.enabled() != setting.enabled())
        throw Error("Chaos Frame counter failed readback");
    result.report << (setting.enabled() ? "Compiled Chaos Frame counter and current-ROM label (Expansion Pak)"
                                       : "Restored native task submission");
}
} // namespace lordly
