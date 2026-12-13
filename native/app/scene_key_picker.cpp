#include "app/filtered_list.h"
#include "app/scene_key_picker.h"
#include "engine/class_data.h"
#include "engine/pose_preview.h"
#include "engine/scene_actions.h"
#include "engine/text.h"
#include <QComboBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QTabWidget>
#include <QtConcurrent>
#include <QCheckBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QSignalBlocker>
#include <type_traits>
namespace lordly {
namespace {
QImage frameImage(const Rom &rom,const ActorArt &art,int frame,int variant,const QByteArray &material,const ActorArtworkEdits &edits) {
    if(frame<0)return {};
    const auto frameLayers = art.isBody()
                                 ? art.bodyFrame(rom, frame, art.defaultAppearance(rom), 0,
                                                 edits.value(art.descriptorKey()))
                                 : art.frame(rom, frame, variant, 0, {},
                                             edits.value(art.descriptorKey()));
    const auto layers=posePreviewLayers(frameLayers,0,0,material);
    QRectF bounds;for(const auto &layer:layers)bounds|=layer.bounds();
    if(bounds.isEmpty())return {};
    auto image=paintPosePreview(layers,bounds.toAlignedRect());
    for(int y=0;y<image.height();++y)for(int x=0;x<image.width();++x)if(qAlpha(image.pixel(x,y)))return image;
    return {};
}
template<class Player> QImage visibleFrame(const Rom &rom,const ActorArt &art,Player player,int variant,const ActorArtworkEdits &edits){
    QSet<QString> visited;QSet<QByteArray> drawn;
    for(int tick=0;tick<16384;++tick){
        if(player.advance()!=LORDLY_POSE_OK)throw Error(player.error());
        const auto &pose=[&]() -> const auto & {if constexpr(std::is_same_v<Player,ActorPosePlayer>)return player.actor();else return player.sprite();}();
        const auto opacity=[&]{if constexpr(std::is_same_v<Player,ActorPosePlayer>)return QByteArray(reinterpret_cast<const char *>(pose.material),16);else return QByteArray(reinterpret_cast<const char *>(pose.color),16);}();
        const auto step=QString("%1/%2/%3/%4").arg(pose.state).arg(pose.cursor).arg(pose.delay).arg(QString::fromLatin1(opacity.toHex()));
        if(visited.contains(step))break;visited.insert(step);
        const auto visual=QByteArray::number(pose.frame)+":"+opacity;
        if(!drawn.contains(visual)){drawn.insert(visual);auto image=frameImage(rom,art,pose.frame,variant,opacity,edits);if(!image.isNull())return image;}
        if(player.result()==0)break;
    }
    return {};
}
QImage keyImage(const Rom &rom, const ActorArt &art, bool sprite, int state, int variant, const ActorArtworkEdits &edits) {
    if (sprite) return visibleFrame(rom, art, SpritePosePlayer(rom,art,state,variant), variant, edits);
    ActorPosePlayer actor(rom,art,state,variant);
    actor.setLinkedObjectKnownAbsent(true);
    return visibleFrame(rom,art,actor,variant,edits);
}
QImage appearanceImage(const Rom &rom, const ActorArt &art, bool sprite, int variant, const ActorArtworkEdits &edits) {
    if (art.isBody()) {
        for (int state = 0; state < art.poses().size(); ++state) {
            try {
                auto image = keyImage(rom, art, false, state, variant, edits);
                if (!image.isNull())
                    return image.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation);
            } catch (const std::exception &) {
                continue;
            }
        }
        return {};
    }
    for (const auto &key : art.selections()) {
        try {
            auto image = keyImage(rom,art,sprite,key.state,variant,edits);
            if (!image.isNull()) return image.scaled(64,64,Qt::KeepAspectRatio,Qt::FastTransformation);
        } catch (const std::exception &) { continue; }
    }
    return {};
}
struct KeyFrames { int count; bool loops; };
template<class Player> KeyFrames countFrames(Player player) {
    QSet<int> frames;QSet<QString> visited;
    for(int tick=0;tick<16384;++tick){
        if(player.advance()!=LORDLY_POSE_OK)throw Error(player.error());
        const auto &pose=[&]() -> const auto & {if constexpr(std::is_same_v<Player,ActorPosePlayer>)return player.actor();else return player.sprite();}();
        const auto step=QString("%1/%2/%3").arg(pose.state).arg(pose.cursor).arg(pose.delay);
        if(visited.contains(step))return {int(frames.size()),true};
        visited.insert(step);if(pose.frame>=0)frames.insert(pose.frame);
        if(player.result()==0)return {int(frames.size()),false};
    }
    throw Error("Frame count requires more than 16384 animation updates");
}
QString bodyPoseLabel(int state) {
    switch (state) {
    case 0:
        return "Pose 0 · Idle";
    case 5:
        return "Pose 5 · Advance";
    case 17:
        return "Pose 17 · Hit";
    default:
        return QString("Pose %1").arg(state);
    }
}
}
SceneKeyPicker::SceneKeyPicker(const Rom &rom,QWidget *parent):QWidget(parent),rom_(rom) {
    setObjectName("sceneKeyPicker");auto layout=new QVBoxLayout(this);
    kind_=new QComboBox;kind_->setObjectName("sceneKeyKind");kind_->addItems({"Actor","Sprite","Class body"});
    banks_=new QComboBox;banks_->setObjectName("sceneKeyBank");
    variants_=new QComboBox;variants_->setObjectName("sceneKeyAppearance");variants_->setIconSize({40,40});
    variants_->setToolTip("Artwork appearance used by the game within this bank. Applies to previews and placement.");
    auto typeRow = new QHBoxLayout;
    typeRow->addWidget(new QLabel("Type"));
    typeRow->addWidget(kind_);
    actorSearch_ = new QLineEdit;
    actorSearch_->setObjectName("sceneActorSearch");
    actorSearch_->setPlaceholderText("Find actor / class (e.g. Townsperson, Knight, Soldier)…");
    actorSearch_->setClearButtonEnabled(true);
    typeRow->addWidget(actorSearch_, 1);
    layout->addLayout(typeRow);
    pages_ = new QTabWidget;
    pages_->setObjectName("sceneArtworkPages");
    layout->addWidget(pages_,1);
    gallery_ = new QListWidget;
    gallery_->setObjectName("sceneArtworkGallery");
    gallery_->setViewMode(QListView::IconMode);
    gallery_->setResizeMode(QListView::Adjust);
    gallery_->setMovement(QListView::Static);
    gallery_->setIconSize({64,64});
    gallery_->setGridSize({118,108});
    gallery_->setUniformItemSizes(true);
    pages_->addTab(gallery_,"Artwork");
    auto animations = new QWidget;
    auto animationLayout = new QVBoxLayout(animations);
    pages_->addTab(animations,"Animation");
    pages_->setCurrentWidget(animations);
    auto filters = new QHBoxLayout;
    bankLabel_ = new QLabel("Bank");
    filters->addWidget(bankLabel_);
    filters->addWidget(banks_, 1);
    variantLabel_ = new QLabel("Appearance");
    filters->addWidget(variantLabel_);
    filters->addWidget(variants_,1);
    animationLayout->addLayout(filters);
    auto keyFilters = new QHBoxLayout;
    facingFilter_ = new QComboBox;
    facingFilter_->setObjectName("sceneKeyFacingFilter");
    facingFilter_->addItem("All facings", -1);
    static const char *const kCompassLabels[4] = {
        "SE · Front-Right (0)", "NE · Back-Right (1)", "NW · Back-Left (2)", "SW · Front-Left (3)"};
    for (int f = 0; f <= 3; ++f)
        facingFilter_->addItem(QString::fromUtf8(kCompassLabels[f]), f);
    motionFilter_ = new QComboBox;
    motionFilter_->setObjectName("sceneKeyMotionFilter");
    motionFilter_->addItem("All motions", -1);
    motionFilter_->addItem("One-shot", 0);
    motionFilter_->addItem("Looping", 1);
    keySearch_ = new QLineEdit;
    keySearch_->setObjectName("sceneKeySearch");
    keySearch_->setPlaceholderText("Filter key #…");
    keySearch_->setClearButtonEnabled(true);
    keyFilters->addWidget(facingFilter_);
    keyFilters->addWidget(motionFilter_);
    keyFilters->addWidget(keySearch_, 1);
    animationLayout->addLayout(keyFilters);
    keys_=new QListWidget;keys_->setObjectName("sceneKeyGrid");keys_->setViewMode(QListView::IconMode);
    keys_->setResizeMode(QListView::Adjust);keys_->setMovement(QListView::Static);
    keys_->setIconSize({64,64});keys_->setGridSize({130,158});keys_->setMinimumHeight(168);keys_->setUniformItemSizes(true);keys_->setWordWrap(true);keys_->setSpacing(4);keys_->setTextElideMode(Qt::ElideNone);
    animationLayout->addWidget(keys_,1);setMinimumWidth(240);
    audition_=new QWidget(this);audition_->setObjectName("sceneKeyAudition");
    auto auditionLayout=new QHBoxLayout(audition_);image_=new QLabel;image_->setObjectName("sceneKeyPreviewImage");image_->setAlignment(Qt::AlignCenter);
    image_->setMinimumSize(150,120);image_->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Ignored);
    auditionLayout->addWidget(image_,1);auto controls=new QVBoxLayout;
    status_=new QLabel("Select an animation key to preview and place.");status_->setWordWrap(true);controls->addWidget(status_);
    play_=new QPushButton("Pause preview");play_->setCheckable(true);play_->setChecked(true);controls->addWidget(play_);
    loop_=new QCheckBox("Loop");loop_->setObjectName("sceneKeyLoop");controls->addWidget(loop_);
    auditionLayout->addLayout(controls,1);audition_->setMinimumHeight(135);
    timer_=new QTimer(this);timer_->setInterval(33);timer_->setTimerType(Qt::PreciseTimer);
    connect(timer_,&QTimer::timeout,this,&SceneKeyPicker::step);
    connect(play_,&QPushButton::toggled,this,[this](bool play){play_->setText(play?"Pause preview":"Play preview");if(play){if(finished_)restart();timer_->start();}else timer_->stop();});
    populateSourceChoices();
    connect(banks_,&QComboBox::currentIndexChanged,this,&SceneKeyPicker::loadBank);
    connect(kind_, &QComboBox::currentIndexChanged, this, [this] {
        populateSourceChoices();
        resetGallery();
        loadBank();
    });
    connect(facingFilter_, &QComboBox::currentIndexChanged, this, &SceneKeyPicker::applyKeyFilters);
    connect(motionFilter_, &QComboBox::currentIndexChanged, this, &SceneKeyPicker::applyKeyFilters);
    connect(keySearch_, &QLineEdit::textChanged, this, &SceneKeyPicker::applyKeyFilters);
    auto applyActorFilter = [this] {
        const QString q = actorSearch_ ? actorSearch_->text().trimmed() : QString{};
        if (gallery_) {
            for (int i = 0; i < gallery_->count(); ++i) {
                auto *tile = gallery_->item(i);
                const QString hay = tile->text() + " " + tile->toolTip() + " " +
                                    tile->data(Qt::UserRole + 2).toString();
                tile->setHidden(!q.isEmpty() && !hay.contains(q, Qt::CaseInsensitive));
            }
        }
        clearHiddenSelection(gallery_);
        if (!q.isEmpty() && banks_) {
            for (int i = 0; i < banks_->count(); ++i) {
                const QString hay = banks_->itemText(i) + " " +
                                    banks_->itemData(i, Qt::UserRole + 2).toString();
                if (hay.contains(q, Qt::CaseInsensitive)) {
                    if (banks_->currentIndex() != i)
                        banks_->setCurrentIndex(i);
                    break;
                }
            }
        }
    };
    connect(actorSearch_, &QLineEdit::textChanged, this, applyActorFilter);
    galleryLoader_ = new QFutureWatcher<GalleryBank>(this);
    connect(pages_, &QTabWidget::currentChanged, this, &SceneKeyPicker::loadNextGalleryBank);
    connect(galleryLoader_, &QFutureWatcher<GalleryBank>::finished, this, [this, applyActorFilter] {
        const auto result = galleryLoader_->result();
        loadingBank_ = false;
        if (result.generation == galleryGeneration_) {
            const QSignalBlocker block(gallery_);
            const auto fullSummary =
                kind_->currentIndex() == 0 ? SceneActions::bankCharacterSummary(rom_, result.bank) : QString{};
            const int sep = fullSummary.indexOf(" · ");
            const auto castSummary = sep >= 0 ? fullSummary.mid(sep + 3) : QString{};
            const QString aliasKeywords =
                castSummary.contains("Commoner", Qt::CaseInsensitive)
                    ? QStringLiteral("Townsperson Villager Citizen Civilian")
                    : QString{};
            for (int child = 0; child < result.thumbnails.size(); ++child) {
                const auto &image = result.thumbnails[child];
                if (image.isNull()) continue;
                const auto caption = castSummary.isEmpty()
                                         ? tr("Bank %1 · %2").arg(result.bank).arg(child)
                                         : tr("Bank %1 · %2\n%3").arg(result.bank).arg(child).arg(castSummary);
                auto tile = new QListWidgetItem(QIcon(QPixmap::fromImage(image)), caption, gallery_);
                tile->setToolTip(castSummary.isEmpty()
                                     ? tr("Bank %1, appearance %2").arg(result.bank).arg(child)
                                     : tr("Bank %1 (%2), appearance %3").arg(result.bank).arg(castSummary).arg(child));
                tile->setData(Qt::UserRole,result.bank);
                tile->setData(Qt::UserRole+1,child);
                tile->setData(Qt::UserRole+2,aliasKeywords);
                if (result.bank == banks_->currentData().toInt() && child == variants_->currentData().toInt())
                    gallery_->setCurrentItem(tile);
            }
            applyActorFilter();
        }
        loadNextGalleryBank();
    });
    connect(gallery_, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *item) {
        if (!item) return;
        banks_->setCurrentIndex(banks_->findData(item->data(Qt::UserRole)));
        variants_->setCurrentIndex(variants_->findData(item->data(Qt::UserRole+1)));
        selectFirstVisibleKey();
    });
    connect(variants_,&QComboBox::currentIndexChanged,this,[this]{
        if (kind_->currentIndex() == 2) {
            const int cls = banks_->currentData().toInt();
            const int flags = variants_->currentData().toInt();
            try {
                art_ = ActorArt::loadBody(rom_, cls, cls, flags & 1, (flags >> 1) & 1, bodyAnimations_);
            } catch (const std::exception &e) {
                art_.reset();
                keys_->clear();
                status_->setText(QString::fromUtf8(e.what()));
                return;
            }
        }
        loadKeys();
    });
    connect(keys_,&QListWidget::currentRowChanged,this,&SceneKeyPicker::selectKey);
    loadBank();
}
void SceneKeyPicker::populateSourceChoices() {
    const QSignalBlocker block(banks_);
    const int previous = banks_->currentData().toInt();
    banks_->clear();
    const bool body = kind_->currentIndex() == 2;
    if (bankLabel_)
        bankLabel_->setText(body ? "Class" : "Bank");
    if (variantLabel_)
        variantLabel_->setText(body ? "Body flags" : "Appearance");
    if (facingFilter_)
        facingFilter_->setEnabled(!body);
    if (pages_)
        pages_->setTabEnabled(0, !body);
    if (body) {
        if (pages_ && pages_->currentIndex() == 0)
            pages_->setCurrentIndex(1);
        const auto classes = bodyAnimations_ ? bodyAnimations_->classes() : ClassData::load(rom_);
        for (int id = 1; id < classes.entries().size(); ++id) {
            const auto name = decodeText(classes.entries()[id].name).simplified();
            banks_->addItem(name.isEmpty() ? QString("Class %1").arg(id)
                                           : QString("%1 · %2").arg(id).arg(name),
                            id);
        }
        const int idx = banks_->findData(previous > 0 ? previous : 1);
        banks_->setCurrentIndex(qMax(0, idx));
        return;
    }
    const bool actor = kind_->currentIndex() == 0;
    const int count = ActorArt::bankCount(rom_);
    for (int bank = 1; bank <= count; ++bank) {
        const auto summary = actor ? SceneActions::bankCharacterSummary(rom_, bank) : QString{};
        banks_->addItem(summary.isEmpty() ? QString("Bank %1").arg(bank) : summary, bank);
        if (summary.contains("Commoner", Qt::CaseInsensitive))
            banks_->setItemData(banks_->count() - 1,
                                QStringLiteral("Townsperson Villager Citizen Civilian"),
                                Qt::UserRole + 2);
    }
    const int idx = banks_->findData(previous > 0 ? previous : 1);
    banks_->setCurrentIndex(qMax(0, idx));
}
void SceneKeyPicker::applyKeyFilters() {
    if (!keys_)
        return;
    const bool body = kind_->currentIndex() == 2;
    const int wantedFacing = (!body && facingFilter_) ? facingFilter_->currentData().toInt() : -1;
    const int wantedMotion = motionFilter_ ? motionFilter_->currentData().toInt() : -1;
    const auto query = keySearch_ ? keySearch_->text().trimmed() : QString{};
    for (int i = 0; i < keys_->count(); ++i) {
        auto *item = keys_->item(i);
        bool match = true;
        if (wantedFacing >= 0 && item->data(Qt::UserRole + 2).toInt() != wantedFacing)
            match = false;
        if (wantedMotion >= 0) {
            const bool loops = item->data(Qt::UserRole + 4).toBool();
            if ((wantedMotion == 1) != loops)
                match = false;
        }
        if (!query.isEmpty() && !item->text().contains(query, Qt::CaseInsensitive) &&
            QString::number(item->data(Qt::UserRole + 1).toInt()) != query)
            match = false;
        item->setHidden(!match);
    }
    clearHiddenSelection(keys_);
}
void SceneKeyPicker::selectFirstVisibleKey() {
    for (int i = 0; i < keys_->count(); ++i)
        if (!keys_->item(i)->isHidden() && keys_->item(i)->data(Qt::UserRole + 5).toBool()) {
            keys_->setCurrentRow(i);
            return;
        }
}
void SceneKeyPicker::openLibrary(bool browseArtwork) {
    if (kind_->currentIndex() == 2)
        browseArtwork = false;
    if (!visibleSelectedItem(keys_)) selectFirstVisibleKey();
    pages_->setCurrentIndex(browseArtwork ? 0 : 1);
    if (browseArtwork) {
        const QSignalBlocker block(gallery_);
        for (int i=0;i<gallery_->count();++i) {
            const auto item=gallery_->item(i);
            if (item->data(Qt::UserRole).toInt()==banks_->currentData().toInt()
                && item->data(Qt::UserRole+1).toInt()==variants_->currentData().toInt()) {
                gallery_->setCurrentItem(item);
                gallery_->scrollToItem(item);
                break;
            }
        }
    }
}
void SceneKeyPicker::resetGallery() {
    ++galleryGeneration_;
    nextBank_ = 1;
    gallery_->clear();
    loadNextGalleryBank();
}
void SceneKeyPicker::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    loadNextGalleryBank();
}
void SceneKeyPicker::loadNextGalleryBank() {
    if (kind_->currentIndex() == 2)
        return;
    if (loadingBank_ || !isVisible() || pages_->currentWidget() != gallery_ || nextBank_ > banks_->count()) return;
    loadingBank_ = true;
    galleryLoader_->setFuture(QtConcurrent::run([bank=nextBank_++, generation=galleryGeneration_,
            rom=rom_, edits=artwork_, sprite=kind_->currentIndex()==1] {
        GalleryBank result{generation,bank,{}};
        try {
            const auto art = ActorArt::load(rom,bank);
            const auto count = art.variantCount(rom,edits.value(art.descriptorKey()));
            for (int variant=0;variant<count;++variant)
                result.thumbnails << appearanceImage(rom,art,sprite,variant,edits);
        } catch (const std::exception &) { /* The bank still appears in the numeric selector. */ }
        return result;
    }));
}
void SceneKeyPicker::setArtwork(const ActorArtworkEdits &a){if(artwork_==a)return;artwork_=a;resetGallery();loadBank();}
void SceneKeyPicker::setBodyAnimations(BodyAnimationData::Pointer b) {
    bodyAnimations_ = std::move(b);
    if (kind_->currentIndex() == 2) {
        populateSourceChoices();
        loadBank();
    }
}
void SceneKeyPicker::hideEvent(QHideEvent *event){timer_->stop();play_->setChecked(false);QWidget::hideEvent(event);}
QVector<int> SceneKeyPicker::selectedKey()const{
    const auto item = visibleSelectedItem(keys_);
    if (!item) return {};
    return {kind_->currentIndex(),banks_->currentData().toInt(),item->data(Qt::UserRole+1).toInt(),item->data(Qt::UserRole+2).toInt(),variants_->currentData().toInt()};
}
bool SceneKeyPicker::selectedKeyLoops() const {
    const auto item = visibleSelectedItem(keys_);
    return item ? item->data(Qt::UserRole + 4).toBool() : false;
}
void SceneKeyPicker::selectArtwork(int bank,int appearance,int animation,int facing) {
    if (kind_->currentIndex() == 2)
        kind_->setCurrentIndex(0);
    const int index = banks_->findData(bank);
    if (index < 0) return;
    banks_->setCurrentIndex(index);
    const int child = variants_->findData(appearance);
    if (child >= 0)
        variants_->setCurrentIndex(child);
    for (int i = 0; i < keys_->count(); ++i) {
        const auto item = keys_->item(i);
        if (item->data(Qt::UserRole+1).toInt() == animation && item->data(Qt::UserRole+2).toInt() == facing) {
            if (item->isHidden()) {
                if (facingFilter_) facingFilter_->setCurrentIndex(0);
                if (motionFilter_) motionFilter_->setCurrentIndex(0);
                if (keySearch_) keySearch_->clear();
                applyKeyFilters();
            }
            keys_->setCurrentItem(item);
            keys_->scrollToItem(item);
            return;
        }
    }
}
void SceneKeyPicker::selectBodyPose(int primaryClass, int bodyFlags, int pose) {
    if (kind_->currentIndex() != 2)
        kind_->setCurrentIndex(2);
    const int index = banks_->findData(primaryClass);
    if (index >= 0)
        banks_->setCurrentIndex(index);
    const int child = variants_->findData(bodyFlags & 3);
    if (child >= 0)
        variants_->setCurrentIndex(child);
    for (int i = 0; i < keys_->count(); ++i) {
        const auto item = keys_->item(i);
        if (item->data(Qt::UserRole + 1).toInt() == pose) {
            if (item->isHidden()) {
                if (motionFilter_) motionFilter_->setCurrentIndex(0);
                if (keySearch_) keySearch_->clear();
                applyKeyFilters();
            }
            keys_->setCurrentItem(item);
            keys_->scrollToItem(item);
            return;
        }
    }
}
QImage SceneKeyPicker::firstFrame(int state,int variant)const{
    return keyImage(rom_,*art_,kind_->currentIndex()==1,state,variant,artwork_);
}
void SceneKeyPicker::loadBank(){
    emit placementCancelled();
    timer_->stop();player_=std::monostate{};state_=-1;
    const int previousVariant = variants_->currentData().toInt();
    const QSignalBlocker guard(variants_);variants_->clear();
    try{
        if (kind_->currentIndex() == 2) {
            const int cls = banks_->currentData().toInt();
            const int initialFlags = (previousVariant >= 0 && previousVariant <= 3) ? previousVariant : 0;
            for (int flags = 0; flags < 4; ++flags)
                variants_->addItem(QString("Flags %1 / %2").arg(flags & 1).arg((flags >> 1) & 1), flags);
            variants_->setCurrentIndex(initialFlags);
            art_ = ActorArt::loadBody(rom_, cls, cls, initialFlags & 1, (initialFlags >> 1) & 1, bodyAnimations_);
            loadKeys();
            return;
        }
        art_=ActorArt::load(rom_,banks_->currentData().toInt());
        const auto count=art_->variantCount(rom_,artwork_.value(art_->descriptorKey()));int firstVisible=-1;
        for(int variant=0;variant<count;++variant){
            const auto thumbnail=appearanceImage(rom_,*art_,kind_->currentIndex()==1,variant,artwork_);
            variants_->addItem(QIcon(QPixmap::fromImage(thumbnail)),QString("Appearance %1%2").arg(variant).arg(thumbnail.isNull()?" · empty":""),variant);
            if(firstVisible<0&&!thumbnail.isNull())firstVisible=variant;
        }
        variants_->setCurrentIndex(qMax(0,firstVisible));loadKeys();
    }catch(const std::exception &e){art_.reset();keys_->clear();status_->setText(QString::fromUtf8(e.what()));}
}
void SceneKeyPicker::loadKeys(){
    emit placementCancelled();timer_->stop();player_=std::monostate{};state_=-1;image_->clear();
    QSignalBlocker guard(keys_);keys_->clear();
    try{
        if(!art_)return;QMap<int,KeyFrames> counts;const int variant=variants_->currentData().toInt();
        if (art_->isBody()) {
            for (int state = 0; state < art_->poses().size(); ++state) {
                auto item = new QListWidgetItem(bodyPoseLabel(state), keys_);
                item->setData(Qt::UserRole, state);
                item->setData(Qt::UserRole + 1, state);
                item->setData(Qt::UserRole + 2, 0);
                try {
                    const auto image = firstFrame(state, 0);
                    if (!image.isNull())
                        item->setIcon(QPixmap::fromImage(image.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation)));
                    item->setData(Qt::UserRole + 5, !image.isNull());
                    ActorPosePlayer player(rom_, *art_, state);
                    player.setLinkedObjectKnownAbsent(true);
                    const auto count = countFrames(player);
                    item->setData(Qt::UserRole + 3, count.count);
                    item->setData(Qt::UserRole + 4, count.loops);
                    item->setText(item->text() + QString("\n%1 frame%2%3")
                                                     .arg(count.count)
                                                     .arg(count.count == 1 ? "" : "s")
                                                     .arg(count.loops ? " · loop" : ""));
                } catch (const std::exception &e) {
                    item->setText(item->text() + "\nCount unavailable");
                    item->setToolTip(QString::fromUtf8(e.what()));
                }
            }
            applyKeyFilters();
            status_->setText(QString("Class %1 · %2 body poses. Choose a pose to preview it.")
                                 .arg(art_->sourceClass())
                                 .arg(keys_->count()));
        } else {
            for(const auto &key:art_->selections()){
                auto item=new QListWidgetItem(QString("Key %1\nFacing %2").arg(key.animation).arg(key.facing),keys_);
                item->setData(Qt::UserRole,key.state);item->setData(Qt::UserRole+1,key.animation);item->setData(Qt::UserRole+2,key.facing);
                try{const auto image=firstFrame(key.state,variant);if(!image.isNull())item->setIcon(QPixmap::fromImage(image.scaled(64,64,Qt::KeepAspectRatio,Qt::FastTransformation)));
                    item->setData(Qt::UserRole+5,!image.isNull());
                    if(!counts.contains(key.state)){
                        if(kind_->currentIndex()==1)counts[key.state]=countFrames(SpritePosePlayer(rom_,*art_,key.state));
                        else {ActorPosePlayer player(rom_,*art_,key.state);player.setLinkedObjectKnownAbsent(true);counts[key.state]=countFrames(player);}
                    }
                    const auto count=counts[key.state];item->setData(Qt::UserRole+3,count.count);item->setData(Qt::UserRole+4,count.loops);
                    item->setText(item->text()+QString("\n%1 frame%2%3").arg(count.count).arg(count.count==1?"":"s").arg(count.loops?" · loop":""));
                    item->setToolTip(QString("%1 distinct artwork frames reached by this animation, including linked states. %2").arg(count.count).arg(count.loops?"The animation loops.":"The animation finishes."));
                    if(image.isNull()){item->setText(item->text()+"\nEmpty appearance");item->setToolTip(item->toolTip()+" No visible artwork in this appearance; select another appearance above.");}
                }
                catch(const std::exception &e){item->setText(item->text()+"\nCount unavailable");item->setToolTip(QString::fromUtf8(e.what()));}
            }
            applyKeyFilters();
            status_->setText(QString("Bank %1 · %2 keys. Choose an animation to preview it.").arg(art_->bank()).arg(keys_->count()));
        }
    }catch(const std::exception &e){art_.reset();status_->setText(QString::fromUtf8(e.what()));}
    image_->clear();
    guard.unblock();
    if (pages_->currentWidget() == gallery_ && isVisible()) selectFirstVisibleKey();
}
void SceneKeyPicker::selectKey(){
    const auto item = visibleSelectedItem(keys_);
    if (!art_ || !item) {
        timer_->stop();
        play_->setChecked(false);
        player_ = std::monostate{};
        state_ = -1;
        image_->clear();
        emit placementCancelled();
        return;
    }
    state_=item->data(Qt::UserRole).toInt();
    {const QSignalBlocker guard(play_);play_->setChecked(true);play_->setText("Pause preview");}
    restart();
    emit keySelected(kind_->currentIndex()==1,banks_->currentData().toInt(),item->data(Qt::UserRole+1).toInt(),item->data(Qt::UserRole+2).toInt(),variants_->currentData().toInt());
}
void SceneKeyPicker::restart(){
    timer_->stop();ticks_=0;finished_=false;visited_.clear();try{
        const int variant=variants_->currentData().toInt();
        if(kind_->currentIndex()==1)player_.emplace<SpritePosePlayer>(rom_,*art_,state_,variant);
        else {player_.emplace<ActorPosePlayer>(rom_,*art_,state_,art_->isBody()?art_->bodyVariant():variant);std::get<ActorPosePlayer>(player_).setLinkedObjectKnownAbsent(true);}
        step();if(play_->isChecked())timer_->start();
    }catch(const std::exception &e){player_=std::monostate{};status_->setText(QString::fromUtf8(e.what()));}
}
void SceneKeyPicker::step(){
    try{
        if(finished_){if(loop_->isChecked()){restart();return;}play_->setChecked(false);return;}
        QString signature;int command=-1;
        if(auto p=std::get_if<ActorPosePlayer>(&player_)){p->advance();if(p->suspended())throw Error(p->error());}
        else if(auto sprite=std::get_if<SpritePosePlayer>(&player_)){sprite->advance();if(sprite->suspended())throw Error(sprite->error());}
        else return;
        if(auto p=std::get_if<ActorPosePlayer>(&player_)){const auto &a=p->actor();signature=QString("%1/%2/%3").arg(a.state).arg(a.cursor).arg(a.delay);command=p->query();}
        if(auto p=std::get_if<SpritePosePlayer>(&player_)){const auto &a=p->sprite();signature=QString("%1/%2/%3").arg(a.state).arg(a.cursor).arg(a.delay);command=p->query();}
        finished_=command==0||visited_.contains(signature);visited_.insert(signature);
        ++ticks_;draw();if(finished_&&!loop_->isChecked())play_->setChecked(false);
    }catch(const std::exception &e){timer_->stop();status_->setText(QString::fromUtf8(e.what()));}
}
void SceneKeyPicker::draw(){
    QImage image;
    const int variant=variants_->currentData().toInt();
    if(auto p=std::get_if<ActorPosePlayer>(&player_))image=frameImage(rom_,*art_,p->actor().frame,variant,QByteArray(reinterpret_cast<const char *>(p->actor().material),16),artwork_);
    if(auto p=std::get_if<SpritePosePlayer>(&player_))image=frameImage(rom_,*art_,p->sprite().frame,variant,QByteArray(reinterpret_cast<const char *>(p->sprite().color),16),artwork_);
    image_->setPixmap(image.isNull()?QPixmap{}:QPixmap::fromImage(image.scaled(image_->size(),Qt::KeepAspectRatio,Qt::FastTransformation)));
    const auto item=keys_->currentItem();
    if (item && art_) {
        if (art_->isBody()) {
            status_->setText(QString("Class body · Class %1 · pose %2\nFlags %3/%4 · %5 s%6")
                                 .arg(art_->sourceClass())
                                 .arg(item->data(Qt::UserRole + 1).toInt())
                                 .arg(variant & 1)
                                 .arg((variant >> 1) & 1)
                                 .arg(ticks_ / 30., 0, 'f', 2)
                                 .arg(item->data(Qt::UserRole + 5).toBool() ? "" : " · no visible artwork"));
        } else {
            status_->setText(QString("%1 · Bank %2 · key %3 · facing %4\nAppearance %5 · %6 s%7")
                                 .arg(kind_->currentText())
                                 .arg(art_->bank())
                                 .arg(item->data(Qt::UserRole + 1).toInt())
                                 .arg(item->data(Qt::UserRole + 2).toInt())
                                 .arg(variant)
                                 .arg(ticks_ / 30., 0, 'f', 2)
                                 .arg(item->data(Qt::UserRole + 5).toBool() ? "" : " · no visible artwork"));
        }
    }
}
}
