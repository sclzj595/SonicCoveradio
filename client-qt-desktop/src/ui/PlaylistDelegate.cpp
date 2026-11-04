#include "PlaylistDelegate.h"
#include "core/image/ImageLoader.h"
#include "application/PlayerController.h"
#include "core/theme/ThemeManager.h"
#include "utils/Logger.hpp"
#include <QPainter>
#include <QApplication>
#include <QStyle>
#include <QPainterPath>
#include <QMetaObject>

namespace {
constexpr int kRowHeight = 68;
constexpr int kCoverSize = 48;
constexpr int kSpacing = 12;
constexpr int kDurationWidth = 42;
constexpr int kCacheMaxBytes = 2 * 1024 * 1024;
constexpr int kCoverRadius = 8;
}

PlaylistDelegate::PlaylistDelegate(ImageLoader* imageLoader, PlayerController* controller,
                                   ThemeManager* themeManager, QObject* parent)
    : QStyledItemDelegate(parent)
    , m_imageLoader(imageLoader)
    , m_controller(controller)
    , m_themeManager(themeManager)
{
    m_coverCache.setMaxCost(kCacheMaxBytes);
    
    m_nameFont = QFont("Microsoft YaHei");
    m_nameFont.setPixelSize(14);
    m_nameFont.setWeight(QFont::DemiBold);
    
    m_artistFont = QFont("Microsoft YaHei");
    m_artistFont.setPixelSize(12);
    
    m_durationFont = QFont("Microsoft YaHei UI");
    m_durationFont.setPixelSize(12);
    
    m_iconFont = QFont("Microsoft YaHei");
    m_iconFont.setPixelSize(14);
    m_iconFont.setWeight(QFont::Bold);

    connect(this, &PlaylistDelegate::requestCoverLoad,
            this, &PlaylistDelegate::onCoverLoadRequested,
            Qt::QueuedConnection);

    if (m_themeManager) {
        connect(m_themeManager, &ThemeManager::themeChanged,
                this, &PlaylistDelegate::applyTheme);
    }

    applyTheme();
}

PlaylistDelegate::~PlaylistDelegate()
{
    clearCache();
}

void PlaylistDelegate::clearCache()
{
    m_coverCache.clear();
    m_loadingUrls.clear();
}

void PlaylistDelegate::applyTheme()
{
    QColor accent = m_themeManager ? m_themeManager->token("brand.orange") : QColor(255, 107, 53);
    m_colorBrandOrange = accent;

    QColor text = m_themeManager ? m_themeManager->token("text") : QColor(245, 242, 250);
    m_colorText = text;

    QColor textMuted = m_themeManager ? m_themeManager->token("text.muted") : QColor(163, 155, 176);
    m_colorTextMuted = textMuted;

    QColor textDim = m_themeManager ? m_themeManager->token("text.dim") : QColor(107, 100, 120);
    m_colorTextDim = textDim;

    QColor bgElevated = m_themeManager ? m_themeManager->token("bg.elevated") : QColor(20, 16, 28);
    m_colorBgElevated = bgElevated;

    QColor divider = m_themeManager ? m_themeManager->token("divider") : QColor(35, 30, 45);
    m_colorDivider = divider;
}

QSize PlaylistDelegate::sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const
{
    return QSize(0, kRowHeight);
}

bool PlaylistDelegate::isCurrentPlaying(const QModelIndex& index) const
{
    if (!m_controller) return false;
    QJsonObject current = m_controller->currentSong();
    if (current.isEmpty()) return false;
    qint64 currentId = current["musicId"].toVariant().toLongLong();
    qint64 trackId = index.data(Qt::UserRole + 5).toLongLong();
    return currentId == trackId && currentId > 0;
}

void PlaylistDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                             const QModelIndex& index) const
{
    painter->save();

    const QString name = index.data(Qt::UserRole + 1).toString();
    const QString artist = index.data(Qt::UserRole + 2).toString();
    const QString coverUrl = index.data(Qt::UserRole + 3).toString();
    const int duration = index.data(Qt::UserRole + 4).toInt();

    QRect rect = option.rect;
    bool isSelected = option.state & QStyle::State_Selected;
    bool isHovered = option.state & QStyle::State_MouseOver;
    bool isActive = isCurrentPlaying(index);

    if (isActive) {
        painter->fillRect(rect, QColor(m_colorBrandOrange.red(), m_colorBrandOrange.green(), m_colorBrandOrange.blue(), 18));
    } else if (isSelected || isHovered) {
        painter->fillRect(rect, QColor(m_colorBrandOrange.red(), m_colorBrandOrange.green(), m_colorBrandOrange.blue(), 13));
    }

    int x = rect.left() + kSpacing;

    QRect coverRect(x, rect.top() + (rect.height() - kCoverSize) / 2, kCoverSize, kCoverSize);

    QPainterPath coverPath;
    coverPath.addRoundedRect(coverRect, kCoverRadius, kCoverRadius);
    painter->setClipPath(coverPath);

    if (!coverUrl.isEmpty()) {
        if (m_coverCache.contains(coverUrl)) {
            QPixmap* pix = m_coverCache[coverUrl];
            if (pix) {
                painter->drawPixmap(coverRect, *pix);
            } else {
                painter->fillRect(coverRect, m_colorBgElevated);
            }
        } else {
            painter->fillRect(coverRect, m_colorBgElevated);
            if (!m_loadingUrls.contains(coverUrl)) {
                m_loadingUrls.insert(coverUrl, true);
                QMetaObject::invokeMethod(const_cast<PlaylistDelegate*>(this),
                                          "requestCoverLoad",
                                          Qt::QueuedConnection,
                                          Q_ARG(QModelIndex, index));
            }
        }
    } else {
        painter->fillRect(coverRect, m_colorBgElevated);
        painter->setPen(m_colorTextDim);
        painter->setFont(m_iconFont);
        painter->drawText(coverRect, Qt::AlignCenter, QString::fromUtf8("\xE2\x99\xAB"));
    }

    painter->setClipping(false);

    if (isHovered) {
        painter->setOpacity(0.9);
        QPainterPath overlayPath;
        overlayPath.addRoundedRect(coverRect, kCoverRadius, kCoverRadius);
        painter->fillPath(overlayPath, QColor(m_colorBrandOrange.red(), m_colorBrandOrange.green(), m_colorBrandOrange.blue(), 88));

        painter->setPen(m_colorText);
        painter->setOpacity(1.0);
        QFont playFont = m_iconFont;
        playFont.setPixelSize(18);
        painter->setFont(playFont);
        painter->drawText(coverRect, Qt::AlignCenter, QString::fromUtf8("\xE2\x96\xB6"));
    }

    x += kCoverSize + kSpacing;

    int infoWidth = rect.width() - x - kDurationWidth - kSpacing;
    QRect nameRect(x, rect.top() + 8, infoWidth, 18);

    painter->setFont(m_nameFont);
    painter->setPen(isActive ? m_colorBrandOrange : m_colorText);
    painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignTop, name);

    QRect artistRect(x, rect.top() + 28, infoWidth, 14);
    painter->setFont(m_artistFont);
    painter->setPen(m_colorTextMuted);
    painter->drawText(artistRect, Qt::AlignLeft | Qt::AlignTop, artist);

    if (duration > 0) {
        QString durStr = formatDuration(duration);
        painter->setFont(m_durationFont);
        painter->setPen(m_colorTextDim);
        painter->drawText(QRect(rect.right() - kDurationWidth - kSpacing, rect.top(),
                                kDurationWidth, rect.height()),
                          Qt::AlignRight | Qt::AlignVCenter, durStr);
    }

    painter->setPen(m_colorDivider);
    painter->drawLine(rect.left() + kSpacing, rect.bottom() - 1, rect.right() - kSpacing, rect.bottom() - 1);

    painter->restore();
}

void PlaylistDelegate::onCoverLoadRequested(const QModelIndex& index)
{
    QString url = index.data(Qt::UserRole + 3).toString();
    if (url.isEmpty())
        return;

    m_imageLoader->loadCover(url, [this, url](const QPixmap& pix) {
        if (!pix.isNull()) {
            QPixmap rounded(pix.size());
            rounded.fill(Qt::transparent);
            QPainter p(&rounded);
            p.setRenderHint(QPainter::Antialiasing);
            QPainterPath path;
            path.addRoundedRect(0, 0, pix.width(), pix.height(), kCoverRadius, kCoverRadius);
            p.setClipPath(path);
            p.drawPixmap(0, 0, pix);
            p.end();

            int cost = rounded.width() * rounded.height() * 4;
            m_coverCache.insert(url, new QPixmap(rounded), cost);
            emit coverReady(url);
        }
        m_loadingUrls.remove(url);
    }, kCoverSize);
}

QString PlaylistDelegate::formatDuration(int ms) const
{
    int seconds = ms / 1000;
    int mins = seconds / 60;
    int secs = seconds % 60;
    return QString("%1:%2").arg(mins, 1).arg(secs, 2, 10, QChar('0'));
}