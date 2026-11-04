#include "SCAlbumCover.h"
#include "core/theme/ThemeManager.h"
#include "core/image/ImageLoader.h"

// ★ 移除静态成员定义（s_themeManager / s_imageLoader），
//    改为构造注入，符合 DI 原则

void SCAlbumCover::loadFromUrl(const QString& url)
{
    // ★ 防串图：先更新 m_currentUrl，回调时校验
    m_currentUrl = url;
    if (url.isEmpty() || !m_imageLoader) return;

    QSize targetSize = size();
    if (targetSize.isEmpty()) {
        targetSize = QSize(52, 52);
    }

    // ★ 捕获 this 而非裸指针，配合 m_currentUrl 校验避免悬空与串图
    m_imageLoader->loadCover(url, [this, url](const QPixmap& pix) {
        // 控件已被复用绑定到其他 URL，丢弃此次回调
        if (m_currentUrl != url) return;
        if (!pix.isNull()) {
            m_raw = pix;
            updateScaled();
        }
    }, targetSize);
}

void SCAlbumCover::updateScaled()
{
    if (m_raw.isNull()) return;
    const int w = width(), h = height();
    if (w <= 0 || h <= 0) return;
    QPixmap scaled = m_raw.scaled(w, h, Qt::KeepAspectRatioByExpanding,
                                  Qt::SmoothTransformation);
    QPixmap rounded(w, h);
    rounded.fill(Qt::transparent);
    QPainter p(&rounded);
    p.setRenderHint(QPainter::Antialiasing);
    int r = m_themeManager ? m_themeManager->radiusToken("md") : 8;
    QPainterPath path;
    path.addRoundedRect(rect(), r, r);
    p.setClipPath(path);
    p.drawPixmap(0, 0, scaled);
    QLabel::setPixmap(rounded);
}
