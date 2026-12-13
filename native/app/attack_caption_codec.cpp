#include "app/attack_caption_codec.h"
#include "engine/attack_data.h"
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <climits>
namespace lordly::AttackCaptionCodec {
QVector<QColor> palette() {
    return {Qt::transparent, Qt::black, QColor("#789880"), QColor("#ccffcc")};
}
QImage render(const QByteArray &pixels) {
    const auto pal = palette();
    QImage image(90, 15, QImage::Format_ARGB32);
    image.fill(Qt::transparent);
    if (pixels.size() < 90 * 15)
        return image;
    for (int y = 0; y < 15; ++y)
        for (int x = 0; x < 90; ++x)
            image.setPixelColor(x, y, pal.value(u8(pixels, y * 90 + x), Qt::transparent));
    return image;
}
QByteArray quantize(const QImage &image) {
    if (image.isNull() || image.size() != QSize(90, 15))
        throw Error("Import a 90 × 15 PNG");
    QByteArray out(1350, 0);
    const auto pal = palette();
    for (int y = 0; y < 15; ++y)
        for (int x = 0; x < 90; ++x) {
            const auto c = image.pixelColor(x, y);
            int best = 0, score = INT_MAX;
            if (c.alpha() >= 128)
                for (int i = 1; i < 4; ++i) {
                    const int d = qAbs(c.red() - pal[i].red()) + qAbs(c.green() - pal[i].green()) +
                                  qAbs(c.blue() - pal[i].blue());
                    if (d < score) {
                        score = d;
                        best = i;
                    }
                }
            out[y * 90 + x] = char(best);
        }
    return out;
}

void importImage(AttackData &data, int id, const QImage &image) {
    auto attack = data.entry(id);
    attack.caption = quantize(image);
    data.set(id, attack);
}
bool rename(QWidget *parent, AttackData &data, int id, const QString &name, bool shared) {
    auto candidate = data;
    candidate.rename(id, name, shared);
    const auto affected = shared ? data.sharingName(id) : QVector<int>{id};
    QVector<int> painted;
    for (int target : affected) {
        const auto &a = data.entry(target);
        // Generated captions have no separate provenance in the project format.
        if (a.caption.isEmpty())
            continue;
        try {
            if (a.caption == data.generateCaption(a.name))
                continue;
        } catch (const Error &) {
            // Some source names use symbols that cannot be generated.
        }
        painted.append(target);
    }
    if (!painted.isEmpty()) {
        QDialog dialog(parent);
        dialog.setObjectName("attackRenameArtwork");
        dialog.setWindowTitle("Battle banner artwork");
        auto layout = new QVBoxLayout(&dialog);
        auto count = new QLabel(QString("This rename affects %1 custom %2 across %3 %4.")
                                    .arg(painted.size())
                                    .arg(painted.size() == 1 ? "banner" : "banners")
                                    .arg(affected.size())
                                    .arg(affected.size() == 1 ? "attack" : "attacks"));
        count->setObjectName("attackCustomBannerCount");
        layout->addWidget(count);
        auto preview = new QLabel;
        preview->setObjectName("attackGeneratedArtwork");
        preview->setAlignment(Qt::AlignCenter);
        layout->addWidget(preview);
        preview->hide();
        auto action = [&](const QString &label, const char *key) {
            auto button = new QPushButton(label);
            button->setObjectName(key);
            layout->addWidget(button);
            return button;
        };
        auto keep = action("Keep existing artwork", "keepAttackArtwork");
        keep->setDefault(true);
        auto generate = action("Generate artwork from new name", "generateAttackArtwork");
        auto show = action("Preview generated artwork", "previewAttackArtwork");
        auto cancel = action("Cancel", "cancelAttackRename");
        QObject::connect(show, &QPushButton::clicked, &dialog, [&] {
            preview->setPixmap(
                QPixmap::fromImage(render(candidate.entry(id).caption)).scaled(360, 60));
            preview->show();
            dialog.adjustSize();
        });
        bool preserve = false;
        QObject::connect(keep, &QPushButton::clicked, &dialog, [&] {
            preserve = true;
            dialog.accept();
        });
        QObject::connect(generate, &QPushButton::clicked, &dialog, &QDialog::accept);
        QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted)
            return false;
        if (preserve)
            for (int target : painted) {
                auto a = candidate.entry(target);
                a.caption = data.entry(target).caption;
                candidate.set(target, a);
            }
    }
    data = std::move(candidate);
    return true;
}
} // namespace lordly::AttackCaptionCodec
