#pragma once
#include "engine/army_artwork.h"
#include "engine/project.h"
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QPixmap>
namespace lordly {
inline QString encounterSquadName(const Project &project, int key) {
    const auto &profiles = project.encounters()->customSquads().profiles();
    const auto found = profiles.constFind(key);
    if (found == profiles.cend() || found->members.isEmpty()) return "Custom squad";
    const int leader = found->members.first().classId;
    int count = 0, number = 0;
    for (auto it = profiles.cbegin(); it != profiles.cend(); ++it)
        if (!it->members.isEmpty() && it->members.first().classId == leader) {
            ++count; if (it.key() == key) number = count;
        }
    return QString(project.record(Table::Classes, leader).name).replace('\n', ' ') +
           " Squad" + (count > 1 ? QString(" %1").arg(number) : QString());
}
inline QPixmap encounterClassPixmap(Project *project, int classId, int box = 28) {
    if (!project || classId <= 0 || classId >= project->records(Table::Classes).size())
        return {};
    try {
        project->loadArmyArtwork();
        const auto classes = project->classData();
        if (classId >= classes.entries().size())
            return {};
        const auto route = ArmyArtwork::characterRoute(classes, classId, classId);
        const QImage sprite = project->armyArtwork()->image(route.lane * 2, route.model);
        if (sprite.isNull())
            return {};
        // Crop transparent margins so small and large sprites both fill the icon box cleanly.
        int minX = sprite.width(), minY = sprite.height(), maxX = -1, maxY = -1;
        for (int y = 0; y < sprite.height(); ++y) {
            const auto *line = reinterpret_cast<const QRgb *>(sprite.constScanLine(y));
            for (int x = 0; x < sprite.width(); ++x) {
                if (qAlpha(line[x]) > 0) {
                    if (x < minX) minX = x;
                    if (y < minY) minY = y;
                    if (x > maxX) maxX = x;
                    if (y > maxY) maxY = y;
                }
            }
        }
        const QImage cropped = (maxX >= minX && maxY >= minY)
                                   ? sprite.copy(minX, minY, maxX - minX + 1, maxY - minY + 1)
                                   : sprite;
        const QImage scaled = cropped.scaled(box, box, Qt::KeepAspectRatio, Qt::FastTransformation);
        QPixmap canvas(box, box);
        canvas.fill(Qt::transparent);
        QPainter p(&canvas);
        p.drawImage((box - scaled.width()) / 2, (box - scaled.height()) / 2, scaled);
        return canvas;
    } catch (...) {
        return {};
    }
}
inline QIcon encounterPairIcon(Project *project, int firstId, int secondId, int box = 28) {
    if (firstId <= 0 && secondId <= 0)
        return {};
    if (firstId == secondId || secondId <= 0)
        return QIcon(encounterClassPixmap(project, firstId, box));
    if (firstId <= 0)
        return QIcon(encounterClassPixmap(project, secondId, box));
    const QPixmap a = encounterClassPixmap(project, firstId, box);
    const QPixmap b = encounterClassPixmap(project, secondId, box);
    if (a.isNull())
        return QIcon(b);
    if (b.isNull())
        return QIcon(a);
    QPixmap combined(box * 2 + 2, box);
    combined.fill(Qt::transparent);
    QPainter p(&combined);
    p.drawPixmap(0, 0, a);
    p.drawPixmap(box + 2, 0, b);
    return QIcon(combined);
}
} // namespace lordly
