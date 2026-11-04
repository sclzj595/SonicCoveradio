#include "SCSongCard.h"
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "utils/IconHelper.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPropertyAnimation>
#include <QAbstractAnimation>
#include <QShowEvent>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>
#include <QClipboard>
#include <QApplication>
#include <QFontMetrics>
#include <QStyle>

namespace {
constexpr int kCoverSize = 40;
constexpr int kPlaylistCoverSize = 100;
}

SCSongCard::SCSongCard(ImageLoader* imageLoader, ThemeManager* themeManager,
                       Mode mode, QWidget* parent)
    : SCCard(parent)
    , m_imageLoader(imageLoader)
    , m_themeManager(themeManager)
    , m_mode(mode)
{
    setVariant(mode == Mode::Ranking ? Variant::Glass : Variant::Default);
    setCursor(Qt::PointingHandCursor);
    buildUi();

    if (m_themeManager) {
        connect(m_themeManager, &ThemeManager::themeChanged,
                this, &SCSongCard::applyTheme);
    }
    applyTheme();
}

void SCSongCard::buildUi()
{
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(8, 6, 8, 6);
    lay->setSpacing(8);

    if (m_mode == Mode::Ranking) {
        m_indexLabel = new QLabel(this);
        m_indexLabel->setObjectName("rkIndex");
        m_indexLabel->setFixedWidth(24);
        m_indexLabel->setAlignment(Qt::AlignCenter);
        m_indexLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        lay->addWidget(m_indexLabel);
    }

    m_coverLabel = new QLabel(this);
    m_coverLabel->setObjectName(m_mode == Mode::Ranking ? "rkCover" : "trackCover");
    m_coverLabel->setFixedSize(kCoverSize, kCoverSize);
    m_coverLabel->setAlignment(Qt::AlignCenter);
    m_coverLabel->setScaledContents(false);
    m_coverLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(kCoverSize, kCoverSize));

    m_coverOpacityEffect = new QGraphicsOpacityEffect(m_coverLabel);
    m_coverOpacityEffect->setOpacity(1.0);
    m_coverLabel->setGraphicsEffect(m_coverOpacityEffect);

    lay->addWidget(m_coverLabel);

    auto* infoCol = new QVBoxLayout;
    infoCol->setSpacing(2);
    infoCol->setAlignment(Qt::AlignVCenter);

    m_nameLabel = new QLabel(QString::fromUtf8("—"), this);
    m_nameLabel->setObjectName(m_mode == Mode::Ranking ? "rkName" : "recentName");
    m_nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    infoCol->addWidget(m_nameLabel);

    m_artistLabel = new QLabel(QString::fromUtf8("—"), this);
    m_artistLabel->setObjectName(m_mode == Mode::Ranking ? "rkCount" : "recentArtist");
    m_artistLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    infoCol->addWidget(m_artistLabel);

    lay->addLayout(infoCol, 1);

    if (m_mode == Mode::Song) {
        m_durationLabel = new QLabel(this);
        m_durationLabel->setObjectName("trackDuration");
        m_durationLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        lay->addWidget(m_durationLabel);
    }
}

void SCSongCard::resetSkeletonStyle()
{
    setGraphicsEffect(nullptr);
    m_nameLabel->setGraphicsEffect(nullptr);

    m_coverLabel->setStyleSheet("");
    m_coverLabel->setObjectName(m_mode == Mode::Ranking ? "rkCover" : "trackCover");

    m_nameLabel->setStyleSheet("");
    m_nameLabel->setObjectName(m_mode == Mode::Ranking ? "rkName" : "recentName");
    m_nameLabel->setMinimumWidth(0);

    m_artistLabel->setStyleSheet("");
    m_artistLabel->setObjectName(m_mode == Mode::Ranking ? "rkCount" : "recentArtist");
    m_artistLabel->setMinimumWidth(0);

    if (m_durationLabel) {
        m_durationLabel->setStyleSheet("");
        m_durationLabel->setObjectName("trackDuration");
        m_durationLabel->setFixedWidth(0);
    }

    if (m_indexLabel) {
        m_indexLabel->setStyleSheet("");
        m_indexLabel->setObjectName("rkIndex");
        m_indexLabel->setFixedWidth(24);
    }

    if (m_coverOpacityEffect) {
        m_coverOpacityEffect->setOpacity(1.0);
        m_coverLabel->setGraphicsEffect(m_coverOpacityEffect);
    }
}

void SCSongCard::setSong(const QJsonObject& song)
{
    resetSkeletonStyle();

    m_song = song;
    QString name = song["name"].toString(QString::fromUtf8("—"));
    QString artist = song["artist"].toString(QString::fromUtf8("—"));
    
    QFontMetrics nameFm(m_nameLabel->font());
    QFontMetrics artistFm(m_artistLabel->font());
    int maxWidth = m_nameLabel->maximumWidth() > 0 ? m_nameLabel->maximumWidth() : 180;
    
    m_nameLabel->setText(nameFm.elidedText(name, Qt::ElideRight, maxWidth));
    m_artistLabel->setText(artistFm.elidedText(artist, Qt::ElideRight, maxWidth));
    
    if (m_durationLabel) {
        m_durationLabel->setText(song["duration"].toString());
    }
    m_coverUrl = song["cover"].toString();
    m_coverLoaded = false;
    m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(kCoverSize, kCoverSize));
    if (m_coverOpacityEffect) m_coverOpacityEffect->setOpacity(0.6);
    setVisible(true);
}

void SCSongCard::setRanking(const QJsonObject& ranking, int index)
{
    resetSkeletonStyle();

    m_song = ranking;
    if (m_indexLabel) {
        m_indexLabel->setText(QString::number(index));
        m_indexLabel->setVisible(index > 0);
        if (index >= 1 && index <= 3) {
            m_indexLabel->setProperty("rank", QString::number(index));
        } else {
            m_indexLabel->setProperty("rank", "");
        }
        m_indexLabel->style()->unpolish(m_indexLabel);
        m_indexLabel->style()->polish(m_indexLabel);
    }
    QFontMetrics nameFm(m_nameLabel->font());
    int maxWidth = m_nameLabel->maximumWidth() > 0 ? m_nameLabel->maximumWidth() : 180;
    m_nameLabel->setText(nameFm.elidedText(ranking["name"].toString(QString::fromUtf8("—")),
                                           Qt::ElideRight, maxWidth));
    m_artistLabel->setText(QString::fromUtf8("%1 首").arg(ranking["trackCount"].toInt(0)));
    if (m_durationLabel) {
        m_durationLabel->clear();
    }
    m_coverUrl = ranking["cover"].toString();
    m_coverLoaded = false;
    m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(kCoverSize, kCoverSize));
    if (m_coverOpacityEffect) m_coverOpacityEffect->setOpacity(0.6);
    setVisible(true);
}

void SCSongCard::setSkeleton()
{
    m_song = QJsonObject();
    m_coverUrl.clear();
    m_coverLoaded = false;
    
    m_coverLabel->clear();
    m_coverLabel->setStyleSheet("border-radius: 8px; background: rgba(255,255,255,0.08);");
    
    m_nameLabel->setText("");
    m_nameLabel->setMinimumWidth(100);
    m_nameLabel->setStyleSheet("height: 14px; min-width: 100px; border-radius: 4px; background: rgba(255,255,255,0.08);");
    
    m_artistLabel->setText("");
    m_artistLabel->setMinimumWidth(80);
    m_artistLabel->setStyleSheet("height: 12px; min-width: 80px; border-radius: 4px; background: rgba(255,255,255,0.05);");
    
    if (m_durationLabel) {
        m_durationLabel->setText("");
        m_durationLabel->setFixedWidth(42);
        m_durationLabel->setStyleSheet("height: 12px; width: 42px; border-radius: 4px; background: rgba(255,255,255,0.05);");
    }
    
    if (m_indexLabel) {
        m_indexLabel->setText("");
        m_indexLabel->setFixedWidth(24);
        m_indexLabel->setStyleSheet("width: 24px; height: 20px; border-radius: 4px; background: rgba(255,255,255,0.06);");
    }
    
    startSkeletonAnimation();
    setVisible(true);
}

void SCSongCard::startSkeletonAnimation()
{
    auto* opacity = new QGraphicsOpacityEffect(m_nameLabel);
    opacity->setOpacity(0.6);
    m_nameLabel->setGraphicsEffect(opacity);
    
    auto* anim = new QPropertyAnimation(opacity, "opacity");
    anim->setDuration(1500);
    anim->setStartValue(0.4);
    anim->setEndValue(0.8);
    anim->setEasingCurve(QEasingCurve::InOutQuad);
    anim->setLoopCount(-1);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

void SCSongCard::clear()
{
    resetSkeletonStyle();

    m_song = QJsonObject();
    m_coverUrl.clear();
    m_coverLoaded = false;
    m_coverLabel->clear();
    m_nameLabel->clear();
    m_artistLabel->clear();
    if (m_durationLabel) m_durationLabel->clear();
    if (m_indexLabel) {
        m_indexLabel->clear();
        m_indexLabel->setProperty("rank", "");
        m_indexLabel->style()->unpolish(m_indexLabel);
        m_indexLabel->style()->polish(m_indexLabel);
    }
    setVisible(false);
}

void SCSongCard::loadCoverIfNeeded()
{
    if (!m_coverLoaded && !m_coverUrl.isEmpty()) {
        loadCover(m_coverUrl);
    }
}

void SCSongCard::loadCover(const QString& url)
{
    if (url.isEmpty() || !m_imageLoader) {
        m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(kCoverSize, kCoverSize));
        m_coverLabel->setStyleSheet("opacity: 0.6;");
        return;
    }
    m_imageLoader->loadCover(url, [this, url](const QPixmap& pix) {
        if (m_coverUrl != url) return;
        if (pix.isNull()) {
            m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(kCoverSize, kCoverSize));
            if (m_coverOpacityEffect) m_coverOpacityEffect->setOpacity(0.6);
        } else {
            m_coverLabel->setPixmap(pix);
            if (m_coverOpacityEffect) {
                m_coverOpacityEffect->setOpacity(0.3);
                QPropertyAnimation* anim = new QPropertyAnimation(m_coverOpacityEffect, "opacity");
                anim->setDuration(350);
                anim->setStartValue(0.3);
                anim->setEndValue(1.0);
                anim->start(QAbstractAnimation::DeleteWhenStopped);
            }
        }
        m_coverLoaded = true;
    }, kCoverSize);
}

void SCSongCard::applyTheme()
{
    if (!m_themeManager) return;

    QColor surface = m_themeManager->token("surface");
    QColor border = m_themeManager->token("border");
    QColor text = m_themeManager->token("text");
    QColor accent = m_themeManager->token("brand.orange");
    QColor divider = m_themeManager->token("divider");

    m_contextMenuStyle = QStringLiteral(
        "QMenu {"
        "   background: rgba(%1, %2, %3, 0.96);"
        "   border: 1px solid rgba(%4, %5, %6, 0.08);"
        "   border-radius: 8px;"
        "   padding: 6px;"
        "   color: rgba(%7, %8, %9, 0.85);"
        "   font-size: 13px;"
        "}"
        "QMenu::item {"
        "   padding: 8px 20px 8px 14px;"
        "   border-radius: 6px;"
        "   min-width: 160px;"
        "}"
        "QMenu::item:selected {"
        "   background: rgba(%10, %11, %12, 0.15);"
        "   color: rgb(%10, %11, %12);"
        "}"
        "QMenu::separator {"
        "   height: 1px;"
        "   background: rgba(%13, %14, %15, 0.06);"
        "   margin: 4px 8px;"
        "}"
    ).arg(surface.red()).arg(surface.green()).arg(surface.blue())
     .arg(border.red()).arg(border.green()).arg(border.blue())
     .arg(text.red()).arg(text.green()).arg(text.blue())
     .arg(accent.red()).arg(accent.green()).arg(accent.blue())
     .arg(divider.red()).arg(divider.green()).arg(divider.blue());
}

void SCSongCard::showEvent(QShowEvent* event)
{
    SCCard::showEvent(event);
}

void SCSongCard::enterEvent(QEnterEvent* event)
{
    SCCard::enterEvent(event);
    m_coverLabel->setScaledContents(true);
    m_coverLabel->setFixedSize(kCoverSize + 4, kCoverSize + 4);
}

void SCSongCard::leaveEvent(QEvent* event)
{
    SCCard::leaveEvent(event);
    m_coverLabel->setFixedSize(kCoverSize, kCoverSize);
    m_coverLabel->setScaledContents(false);
}

void SCSongCard::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_song.isEmpty()) {
        SCCard::contextMenuEvent(event);
        return;
    }

    QMenu menu(this);
    menu.setWindowFlag(Qt::FramelessWindowHint);
    menu.setAttribute(Qt::WA_TranslucentBackground, false);
    menu.setStyleSheet(m_contextMenuStyle);

    QAction* playAct = menu.addAction(QString::fromUtf8("播放"));
    connect(playAct, &QAction::triggered, this, [this]() {
        emit playRequested(m_song);
    });

    QAction* nextAct = menu.addAction(QString::fromUtf8("下一首播放"));
    connect(nextAct, &QAction::triggered, this, [this]() {
        emit playNextRequested(m_song);
    });

    QAction* likeAct = menu.addAction(QString::fromUtf8("收藏"));
    connect(likeAct, &QAction::triggered, this, [this]() {
        emit likeRequested(m_song);
    });

    menu.addSeparator();

    QAction* addAct = menu.addAction(QString::fromUtf8("添加到歌单"));
    connect(addAct, &QAction::triggered, this, [this]() {
        emit addToPlaylistRequested(m_song);
    });

    QAction* albumAct = menu.addAction(QString::fromUtf8("查看专辑"));
    connect(albumAct, &QAction::triggered, this, [this]() {
        emit viewAlbumRequested(m_song);
    });

    menu.addSeparator();

    QAction* copyAct = menu.addAction(QString::fromUtf8("复制歌曲名"));
    connect(copyAct, &QAction::triggered, this, [this]() {
        QString name = m_song["name"].toString();
        emit copySongNameRequested(name);
    });

    menu.exec(event->globalPos());
}
