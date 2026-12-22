#include "app/scene_frame_renderer.h"
#include <QGraphicsScene>
#include <QPainter>

namespace lordly {
SceneFrameRenderer::SceneFrameRenderer(const ScenePreviewSession &session)
    : session_(session), renderer_(session.rom), spriteRenderer_(session.rom),
      stageRenderer_(session.rom), objectRenderer_(session.rom) {}

void SceneFrameRenderer::setPortraitProvider(DialogueDrawing::PortraitProvider provider) {
    portraits_ = std::move(provider);
    if (dialogueDrawing_)
        dialogueDrawing_->setPortraitProvider(portraits_);
}
void SceneFrameRenderer::setArtwork(const ActorArtworkEdits &edits) {
    renderer_.setArtwork(edits);
    spriteRenderer_.setArtwork(edits);
    stageRenderer_.setArtwork(edits);
    objectRenderer_.setArtwork(edits);
}

QImage SceneFrameRenderer::present(QGraphicsScene &canvas, const Snapshot *snapshot) {
    canvas.clear();
    canvas.setSceneRect(0, 0, 320, 240);
    if (!snapshot)
        return {};
    auto frame = snapshot->playback.display().present(snapshot->frame);
    canvas.addPixmap(QPixmap::fromImage(frame));
    return frame;
}

int SceneFrameRenderer::activeChannels(const Snapshot &next) {
    if (next.playback.iris())
        return next.playback.iris()->count();
    int count = next.backgrounds ? next.backgrounds->channelCount() : 0;
    if (next.playback.imagePresentation())
        count = qMax(count, next.playback.imagePresentation()->channelCount());
    if (next.playback.imageControlsEnabled())
        count = qMax(count, 3);
    return count;
}
void SceneFrameRenderer::render(Snapshot &next, bool commitDraw) {
    if (!dialogueDrawing_) {
        dialogueDrawing_.emplace(session_.rom);
        dialogueDrawing_->setPortraitProvider(portraits_);
    }
    auto drawing = next.playback;
    const auto globalColor = session_.activeInputs() ? session_.activeInputs()->globalColor()
                                                     : std::array<qint16, 3>{255, 255, 255};
    const bool omitBackground =
        session_.activeInputs() && session_.activeInputs()->omitBackground();
    if (commitDraw)
        drawing.display().submit();
    if (commitDraw && !drawing.titleScene())
        drawing.crop().draw();
    const bool sepia = drawing.effects().sepia();
    if (session_.mode == 2 && commitDraw && !drawing.schedule().alternate && next.flatProps)
        next.flatProps->advance();
    if (session_.mode == 2 && commitDraw && !drawing.schedule().alternate && next.worldProps)
        next.worldProps->advance();
    for (int slot = 0; slot < 30; ++slot)
        if (const auto sprite = drawing.sprites().sprite(slot)) {
            const auto animation = u16(sprite->record(), 0x44);
            if ((animation == 800 || animation == 801) &&
                (session_.mode != 0 || !drawing.imagePresentation() ||
                 drawing.imagePresentation()->slot() < 0)) {
                ++next.approximatedServiceCount;
                next.lastApproximatedService =
                    QString("Special sprite %1 (no image projection owner)").arg(animation);
                drawing.sprites().clearSlot(slot);
            }
        }
    const auto objects = next.worldProps ? next.worldProps->records() : QVector<QByteArray>{};
    RenderColor environment{0, 0, 0, 0};
    QImage frame(320, 240, QImage::Format_RGBA8888);
    frame.fill(Qt::transparent);
    SceneSelection selection;
    const int channelCount =
        drawing.iris()
            ? drawing.iris()->count()
            : qMax(next.backgrounds ? next.backgrounds->channelCount() : 20, activeChannels(next));
    if (session_.mode == 0)
        drawing.prepareModeZeroDrawing(channelCount);
    else
        drawing.prepareModeTwoDrawing(*drawing.lighting());
    const auto queue = drawing.drawQueue(objects, {0x80300000, 0x80310000});
    {
        QPainter painter(&frame);
        auto overlay = [&](const QImage &image, double opacity = 1., bool coverSelection = true) {
            painter.save();
            painter.setOpacity(opacity);
            painter.drawImage(0, 0, image);
            painter.restore();
            if (coverSelection)
                selection.cover(image, opacity);
        };
        if (session_.mode == 0) {
            const int count = channelCount;
            for (int channel = 0; channel < count; ++channel) {
                const auto parent = drawing.transforms().layerMatrix(channel);
                const auto &color = drawing.effects().colorRecord(channel);
                RenderColor backgroundColor{255, 255, 255, 255};
                if (!color.isEmpty())
                    for (int c = 0; c < 3; ++c)
                        backgroundColor[c] = u8(color, 4 + c);
                const bool presentation =
                    drawing.imagePresentation() && drawing.imagePresentation()->contains(channel);
                const auto resource = drawing.iris() ? drawing.iris()->layers()[channel].resource
                                                     : next.backgroundHandles[channel];
                const bool frozen = resource == SceneIris::CapturedFrame;
                if (presentation || frozen ||
                    (!omitBackground && next.backgroundResources.contains(resource))) {
                    QImage background(320, 240, QImage::Format_RGBA8888);
                    background.fill(Qt::transparent);
                    QVector<ActorRasterLayer> layers;
                    if (presentation)
                        layers = drawing.imagePresentation()->project(
                            channel, *drawing.imageView(), drawing.cameras().actor(), parent);
                    else {
                        const auto source = frozen
                                                ? SceneBackgroundChannel{"Captured frame",
                                                                         {{{-160, -120},
                                                                           drawing.iris()->frame(),
                                                                           {320, 240},
                                                                           2}}}
                                                : next.backgroundResources.value(resource);
                        layers = SceneBackgroundRenderer::project(
                            source, channel, drawing.cameras().actor(), parent, backgroundColor);
                    }
                    ActorRenderer::paint(background, layers);
                    selection.cover(background);
                    if (presentation) {
                        // ROM2B2868 pops the image/last trail matrix before
                        // calling29A930(1,1). Special sprites inherit this
                        // channel's parent, independently of image geometry.
                        const auto specialSprites = spriteRenderer_.project(
                            drawing.sprites(), 1, 1, drawing.cameras().actor(), parent, globalColor,
                            drawing.effects().colorRecord(1), sepia);
                        ActorRenderer::paint(background, specialSprites);
                        selection.sprites(specialSprites);
                        if (!drawing.sprites().draws(1, 1).isEmpty())
                            environment = {0, 0, 0, 1};
                    }
                    overlay(background, 1., false);
                }
                const auto sprites = spriteRenderer_.project(drawing.sprites(), channel, 0,
                                                             drawing.cameras().actor(), parent,
                                                             globalColor, color, sepia);
                if (!sprites.isEmpty()) {
                    QImage spriteFrame(320, 240, QImage::Format_RGBA8888);
                    spriteFrame.fill(Qt::transparent);
                    ActorRenderer::paint(spriteFrame, sprites);
                    selection.sprites(sprites);
                    overlay(spriteFrame, 1., false);
                }
                if (!drawing.sprites().draws(channel, 0).isEmpty())
                    environment = {0, 0, 0, 1};
                auto rendered = renderer_.layered(drawing.actors(), queue, 0, quint8(channel),
                                                  {drawing.cameras().actor(),
                                                   globalColor,
                                                   environment,
                                                   sepia,
                                                   &drawing.effects(),
                                                   {},
                                                   &selection});
                painter.drawImage(0, 0, rendered.image);
                environment = rendered.environment;
                if (drawing.iris() && !drawing.iris()->record().isEmpty() &&
                    u8(drawing.iris()->record(), 21) == channel)
                    overlay(
                        drawing.iris()->render(session_.rom, drawing.cameras().actor(), parent));
            }
        } else {
            const auto camera = SceneCamera::orthographic(SceneWorldDrawing::clipMatrix());
            const auto parent = SceneWorldDrawing::modelMatrix(drawing.projection());
            auto tint = [&](WorldColorPass pass) { return drawing.effects().worldColor(pass); };
            auto drawFlat = [&](int pass) {
                QImage flat(320, 240, QImage::Format_RGBA8888);
                flat.fill(Qt::transparent);
                if (pass == 1 && next.flatProps)
                    ActorRenderer::paint(
                        flat, stageRenderer_.project(*next.flatProps, 1, camera, parent,
                                                     next.foregroundSelector, globalColor,
                                                     tint(WorldColorPass::BeforeForegroundProps),
                                                     false, environment, -5, -905, sepia));
                if (next.backgrounds && !omitBackground)
                    ActorRenderer::paint(flat, next.backgrounds->project(
                                                   pass, camera, parent,
                                                   tint(pass ? WorldColorPass::Foreground
                                                             : WorldColorPass::Background)
                                                       .value_or(RenderColor{255, 255, 255, 255})));
                if (next.flatProps)
                    ActorRenderer::paint(flat, stageRenderer_.project(
                                                   *next.flatProps, pass ? 2 : 0, camera, parent,
                                                   next.foregroundSelector, globalColor,
                                                   tint(pass ? WorldColorPass::AfterForegroundProps
                                                             : WorldColorPass::BackgroundProps),
                                                   false, environment, -5, -905, sepia));
                selection.cover(flat);
                const auto sprites =
                    spriteRenderer_.project(drawing.sprites(), pass, 0, camera, parent, globalColor,
                                            drawing.effects().colorRecord(pass), sepia);
                ActorRenderer::paint(flat, sprites);
                selection.sprites(sprites);
                overlay(flat, 1., false);
                if (!drawing.sprites().draws(pass, 0).isEmpty())
                    environment = {0, 0, 0, 1};
            };
            drawFlat(0);
            const auto worldActorCam = drawing.worldActorCamera();
            const auto rendered = renderer_.world(
                drawing.actors(), queue, objects, {96, 96}, {0, 0, 0, 0, 0, 0},
                {worldActorCam,
                 globalColor,
                 environment,
                 sepia,
                 &drawing.effects(),
                 {},
                 &selection},
                [&](int, int index, QImage &image, ActorRenderState &state) {
                    if (!next.worldProps || index < 0 || index >= next.worldProps->props().size())
                        throw Error("Stage drawing refers to an unavailable object");
                    const auto layers = objectRenderer_.project(
                        next.worldProps->props()[index], index, worldActorCam, camera, parent,
                        globalColor, state, tint(WorldColorPass::Objects), next.texturePhase,
                        sepia);
                    ActorRenderer::paint(image, layers);
                    selection.cover(layers);
                });
            painter.drawImage(0, 0, rendered.image);
            environment = rendered.environment;
            drawFlat(1);
        }
        if (session_.mode == 0 && !drawing.ribbons().empty())
            overlay(drawing.ribbons().render(drawing.cameras().actor(), *drawing.imageView()));
        if (drawing.effects().vignette()) {
            const auto camera = session_.mode == 2
                                    ? SceneCamera::orthographic(SceneWorldDrawing::clipMatrix())
                                    : drawing.cameras().actor();
            const auto parent =
                session_.mode == 2
                    ? SceneWorldDrawing::modelMatrix(SceneProjection{})
                    : drawing.transforms().layerMatrix(
                          (next.backgrounds ? qMax(1, next.backgrounds->channelCount()) : 20) - 1);
            overlay(SceneCapture::vignette(camera, parent));
        }
        if (session_.mode == 2 && !drawing.effects().specialBlackRecord().isEmpty()) {
            const auto special =
                renderer_.special(drawing.actors(), drawing.effects(), {0, 0, 0, 0, 0, 0},
                                  {drawing.worldActorCamera(),
                                   globalColor,
                                   environment,
                                   sepia,
                                   nullptr,
                                   {},
                                   &selection});
            painter.drawImage(0, 0, special.image);
            environment = special.environment;
        }
        const auto &capture = drawing.effects().capture();
        if ((capture.selector() == 2 || capture.selector() == 3) && !capture.frame().isNull()) {
            overlay(capture.frame(), capture.alpha() / 255.);
        }
        const auto clip = drawing.titleScene() ? frame.rect() : drawing.crop().clip();
        painter.save();
        painter.setClipRegion(QRegion(frame.rect()).subtracted(QRegion(clip)));
        painter.fillRect(frame.rect(), Qt::black);
        painter.restore();
        selection.clip(clip);
        if (!drawing.panels().empty() || drawing.titleScene())
            overlay(drawing.panels().render());
        if (drawing.titleScene())
            overlay(drawing.titleReveal().render(drawing.highResolution()));
        if (drawing.chapterCard())
            overlay(drawing.chapterCard()->render());
        if (drawing.fade().present()) {
            const auto rgba = drawing.fade().rgba();
            painter.fillRect(frame.rect(), QColor(rgba[0], rgba[1], rgba[2], rgba[3]));
            selection.cover(rgba[3]);
        }
        if (next.dialogue && drawing.dialogue()) {
            const auto pixels =
                next.dialogue->image(drawing.dialogue()->resources, *dialogueDrawing_);
            const QImage dialogueImage(reinterpret_cast<const uchar *>(pixels.rgba.constData()),
                                       pixels.width, pixels.height, QImage::Format_RGBA8888);
            overlay(dialogueImage.copy()); // Retain owned pixels after the local buffer expires.
        }
    }
    next.frame = std::move(frame);
    next.selection = std::move(selection);
    QSet<quint32> retained;
    for (const auto handle : next.backgroundHandles)
        retained.insert(handle);
    if (drawing.iris())
        retained.unite(drawing.iris()->resources());
    for (auto it = next.backgroundResources.begin(); it != next.backgroundResources.end();)
        if (!retained.contains(it.key()))
            it = next.backgroundResources.erase(it);
        else
            ++it;
    if (commitDraw && session_.mode == 2)
        ++next.texturePhase;
    if (commitDraw)
        drawing.effects().images().finishDraw();
    if (commitDraw) {
        if (session_.mode == 0)
            drawing.finishImageDraw();
        drawing.display().complete();
        next.playback = std::move(drawing);
    }
}

} // namespace lordly
