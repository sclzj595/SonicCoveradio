#include "SCPlaylistCard.h"
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "utils/IconHelper.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QJsonArray>
#include <QPropertyAnimation>
#include <QAbstractAnimation>
#include <QShowEvent>
#include <QMenu>
#include <QAction>
#include <QContextMenuEvent>
#include <QFontMetrics>
#include <QApplication>
#include <QClipboard>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>

SCPlaylistCard::SCPlaylistCard(ImageLoader* imageLoader, ThemeManager* themeManager,
                               QWidget* parent)
    : SCCard(parent)
    , m_imageLoader(imageLoader)
    , m_themeManager(themeManager)
{
    setVariant(Variant::Glass);
    setCursor(Qt::PointingHandCursor);
    buildUi();
}

void SCPlaylistCard::buildUi()
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(8, 8, 8, 8);
    lay->setSpacing(6);

    // ★ 修复独立窗口 Bug：所有子控件必须传递 parent，且必须添加到 layout
    //   parent=nullptr 的 widget 被 setVisible(true) 时会成为顶级窗口

    m_coverLabel = new QLabel(this);
    m_coverLabel->setObjectName("plCover");
    m_coverLabel->setAlignment(Qt::AlignCenter);
    m_coverLabel->setScaledContents(false);
    m_coverLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_coverLabel->setFixedSize(100, 100);
    m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(48, 48));

    m_coverOpacityEffect = new QGraphicsOpacityEffect(m_coverLabel);
    m_coverOpacityEffect->setOpacity(1.0);
    m_coverLabel->setGraphicsEffect(m_coverOpacityEffect);

    lay->addWidget(m_coverLabel, 0, Qt::AlignCenter);

    m_sourceBadge = new QLabel(this);
    m_sourceBadge->setObjectName("sourceBadge");
    m_sourceBadge->setFixedHeight(18);
    m_sourceBadge->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_sourceBadge->setVisible(false);
    lay->addWidget(m_sourceBadge, 0, Qt::AlignCenter);

    auto* nameRow = new QHBoxLayout;
    nameRow->setSpacing(6);
    m_nameLabel = new QLabel(QString::fromUtf8("未命名歌单"), this);
    m_nameLabel->setObjectName("plName");
    m_nameLabel->setWordWrap(true);
    m_nameLabel->setMaximumHeight(40);
    m_nameLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    nameRow->addWidget(m_nameLabel, 1);
    lay->addLayout(nameRow);

    m_countLabel = new QLabel(this);
    m_countLabel->setObjectName("plCount");
    m_countLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_countLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    lay->addWidget(m_countLabel);

    // ★ 修复：按钮必须添加到 layout，否则 setVisible(true) 时成为独立窗口
    auto* btnRow = new QHBoxLayout;
    btnRow->setSpacing(8);
    btnRow->addStretch();

    m_deleteBtn = new QPushButton(this);
    m_deleteBtn->setObjectName("cardDeleteBtn");
    m_deleteBtn->setFixedSize(28, 28);
    m_deleteBtn->setCursor(Qt::PointingHandCursor);
    m_deleteBtn->setVisible(false);
    connect(m_deleteBtn, &QPushButton::clicked, this, [this]() {
        emit deleteRequested(m_playlistId);
    });
    btnRow->addWidget(m_deleteBtn);

    m_copyBtn = new QPushButton(this);
    m_copyBtn->setObjectName("cardCopyBtn");
    m_copyBtn->setFixedSize(28, 28);
    m_copyBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setVisible(false);
    connect(m_copyBtn, &QPushButton::clicked, this, [this]() {
        emit copyLinkRequested(m_playlistId);
    });
    btnRow->addWidget(m_copyBtn);

    lay->addLayout(btnRow);
}

void SCPlaylistCard::resetSkeletonStyle()
{
    setGraphicsEffect(nullptr);
    m_nameLabel->setGraphicsEffect(nullptr);
    m_coverLabel->setStyleSheet("");
    m_coverLabel->setObjectName("plCover");
    m_nameLabel->setStyleSheet("");
    m_nameLabel->setObjectName("plName");
    m_nameLabel->setMinimumWidth(0);
    m_countLabel->setStyleSheet("");
    m_countLabel->setObjectName("plCount");
    m_countLabel->setMinimumWidth(0);
    if (m_coverOpacityEffect) {
        m_coverOpacityEffect->setOpacity(1.0);
        m_coverLabel->setGraphicsEffect(m_coverOpacityEffect);
    }
}

void SCPlaylistCard::setPlaylist(const QJsonObject& playlist, const QString& source)
{
    resetSkeletonStyle();
    m_playlist = playlist;
    m_playlistId = playlist["id"].toInt();
    QString name = playlist["name"].toString(QString::fromUtf8("未命名歌单"));
    m_nameLabel->setText(name);
    int count = playlist["trackCount"].toInt(playlist["tracks"].toArray().size());
    m_countLabel->setText(QString::fromUtf8("%1 首").arg(count));

    QString src = source.isEmpty() ? playlist["source"].toString() : source;
    if (!src.isEmpty()) {
        m_sourceBadge->setText(src == "netease"
                                   ? QString::fromUtf8("网易云")
                                   : QString::fromUtf8("本地"));
        m_sourceBadge->setProperty("source", src);
        m_sourceBadge->setVisible(true);
    } else {
        m_sourceBadge->setVisible(false);
    }

    m_coverUrl = playlist["cover"].toString();
    m_coverLoaded = false;
    m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(48, 48));
    if (m_coverOpacityEffect) m_coverOpacityEffect->setOpacity(0.6);
    setVisible(true);

    m_deleteBtn->setVisible(false);
    m_copyBtn->setVisible(false);

    loadCoverIfNeeded();
}

void SCPlaylistCard::setSkeleton()
{
    m_playlistId = 0;
    m_coverUrl.clear();
    m_coverLoaded = false;
    
    m_coverLabel->clear();
    m_coverLabel->setStyleSheet("border-radius: 8px; background: rgba(255,255,255,0.06);");
    
    m_nameLabel->setText("");
    m_nameLabel->setMinimumWidth(80);
    m_nameLabel->setStyleSheet("height: 14px; min-width: 80px; border-radius: 4px; background: rgba(255,255,255,0.08);");
    
    m_countLabel->setText("");
    m_countLabel->setMinimumWidth(60);
    m_countLabel->setStyleSheet("height: 11px; min-width: 60px; border-radius: 4px; background: rgba(255,255,255,0.05);");
    
    m_sourceBadge->setVisible(false);
    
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
    
    setVisible(true);
}

void SCPlaylistCard::clear()
{
    resetSkeletonStyle();
    m_playlistId = 0;
    m_coverUrl.clear();
    m_coverLoaded = false;
    m_coverLabel->clear();
    m_nameLabel->clear();
    m_countLabel->clear();
    m_sourceBadge->setVisible(false);
    setVisible(false);
}

void SCPlaylistCard::loadCoverIfNeeded()
{
    if (!m_coverLoaded && !m_coverUrl.isEmpty()) {
        loadCover(m_coverUrl);
    }
}

void SCPlaylistCard::loadCover(const QString& url)
{
    if (url.isEmpty() || !m_imageLoader) {
        m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(48, 48));
        m_coverLabel->setStyleSheet("opacity: 0.6;");
        return;
    }

    // ★ 修复：m_coverLabel 已 setFixedSize(100, 100)，用固定常量而非 width()
    //   避免 showEvent 前的 0 → fallback 180 → 请求 3.6× 数据量的大图
    constexpr int kPlaylistCoverLoadSize = 100;
    const int radius = m_themeManager ? m_themeManager->radiusToken("md") : 10;

    m_imageLoader->loadCover(url, [this, url, radius](const QPixmap& pix) {
        if (m_coverUrl != url) return;  // 防串图
        if (pix.isNull()) {
            m_coverLabel->setPixmap(IconHelper::musicNote().pixmap(48, 48));
            if (m_coverOpacityEffect) m_coverOpacityEffect->setOpacity(0.6);
        } else {
            // ★ ImageLoader 已缩放到 kPlaylistCoverLoadSize × kPlaylistCoverLoadSize
            //   主线程仅做一次圆角裁剪（QPixmap 深拷贝从 4 次降到 1 次）
            QPixmap rounded(pix.size());
            rounded.fill(Qt::transparent);
            QPainter p(&rounded);
            p.setRenderHint(QPainter::Antialiasing);
            QPainterPath path;
            path.addRoundedRect(0, 0, pix.width(), pix.height(), radius, radius);
            p.setClipPath(path);
            p.drawPixmap(0, 0, pix);
            p.end();

            m_coverLabel->setPixmap(rounded);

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
    }, kPlaylistCoverLoadSize);
}

void SCPlaylistCard::updateCoverSize()
{
    int coverWidth = m_coverLabel->width();
    if (coverWidth <= 0) return;

    m_sourceBadge->setParent(m_coverLabel);
    m_sourceBadge->move(8, 8);

    m_deleteBtn->setParent(m_coverLabel);
    m_deleteBtn->move(coverWidth - 36, 8);

    m_copyBtn->setParent(m_coverLabel);
    m_copyBtn->move(coverWidth - 72, 8);

    if (m_coverLoaded && !m_coverUrl.isEmpty()) {
        loadCover(m_coverUrl);
    }
}

void SCPlaylistCard::showEvent(QShowEvent* event)
{
    SCCard::showEvent(event);
    updateCoverSize();
}

void SCPlaylistCard::contextMenuEvent(QContextMenuEvent* event)
{
    if (m_playlistId <= 0) {
        SCCard::contextMenuEvent(event);
        return;
    }

    QMenu menu(this);
    menu.setWindowFlag(Qt::FramelessWindowHint);
    menu.setAttribute(Qt::WA_TranslucentBackground, false);
    menu.setStyleSheet(QStringLiteral(
        "QMenu {"
        "   background: rgba(28, 28, 36, 0.96);"
        "   border: 1px solid rgba(255,255,255,0.08);"
        "   border-radius: 8px;"
        "   padding: 6px;"
        "   color: rgba(255,255,255,0.85);"
        "   font-size: 13px;"
        "}"
        "QMenu::item {"
        "   padding: 8px 20px 8px 14px;"
        "   border-radius: 6px;"
        "   min-width: 140px;"
        "}"
        "QMenu::item:selected {"
        "   background: rgba(255, 107, 53, 0.15);"
        "   color: #FF6B35;"
        "}"
        "QMenu::separator {"
        "   height: 1px;"
        "   background: rgba(255,255,255,0.06);"
        "   margin: 4px 8px;"
        "}"
    ));

    QAction* playAct = menu.addAction(QString::fromUtf8("播放"));
    connect(playAct, &QAction::triggered, this, [this]() {
        emit playRequested(m_playlistId);
    });

    QAction* nextAct = menu.addAction(QString::fromUtf8("下一首播放"));
    connect(nextAct, &QAction::triggered, this, [this]() {
        emit playNextRequested(m_playlistId);
    });

    menu.addSeparator();

    QAction* detailAct = menu.addAction(QString::fromUtf8("查看详情"));
    connect(detailAct, &QAction::triggered, this, [this]() {
        emit viewDetailRequested(m_playlistId);
    });

    menu.addSeparator();

    QAction* copyAct = menu.addAction(QString::fromUtf8("复制歌单名称"));
    connect(copyAct, &QAction::triggered, this, [this]() {
        QApplication::clipboard()->setText(m_playlist["name"].toString());
    });

    menu.exec(event->globalPos());
}

void SCPlaylistCard::enterEvent(QEnterEvent* event)
{
    SCCard::enterEvent(event);

    QPropertyAnimation* anim = new QPropertyAnimation(this, "pos");
    anim->setDuration(200);
    anim->setStartValue(pos());
    anim->setEndValue(pos() - QPoint(0, 3));
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);

    setStyleSheet(
        "SCCard#scCard[variant=\"glass\"] {"
        "   background: rgba(48, 48, 58, 0.65);"
        "   border-color: rgba(255, 107, 53, 0.25);"
        "}"
    );

    m_deleteBtn->setVisible(true);
    m_copyBtn->setVisible(true);
}

void SCPlaylistCard::leaveEvent(QEvent* event)
{
    SCCard::leaveEvent(event);

    QPropertyAnimation* anim = new QPropertyAnimation(this, "pos");
    anim->setDuration(200);
    anim->setStartValue(pos());
    anim->setEndValue(pos() + QPoint(0, 3));
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);

    setStyleSheet("");

    m_deleteBtn->setVisible(false);
    m_copyBtn->setVisible(false);
}

void SCPlaylistCard::resizeEvent(QResizeEvent* event)
{
    SCCard::resizeEvent(event);
    updateCoverSize();
}

void SCPlaylistCard::mousePressEvent(QMouseEvent* event)
{
    SCCard::mousePressEvent(event);
    // ★ 修复多弹窗 Bug：单击卡片直接 emit viewDetailRequested（统一入口）
    //   不再 emit clicked()，避免调用方同时连接 clicked + viewDetailRequested 导致双触发
    //   右键菜单"查看详情"也 emit viewDetailRequested，但右键菜单不会触发 mousePressEvent
    //   （contextMenuEvent 是独立事件，且 QAction::triggered 在菜单关闭后才触发）
    if (event->button() == Qt::LeftButton && m_playlistId > 0) {
        emit viewDetailRequested(m_playlistId);
    }
}
