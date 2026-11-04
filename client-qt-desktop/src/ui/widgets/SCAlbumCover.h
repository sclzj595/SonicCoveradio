#pragma once

#include <QLabel>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>

class ThemeManager;
class ImageLoader;

/**
 * @brief 圆角专辑封面 Label
 *
 * 职责：
 *  - 异步加载封面 URL，自动圆角处理
 *  - 自适应尺寸变化（resizeEvent 触发重绘）
 *
 * ★ DI 原则：构造注入 ThemeManager/ImageLoader，不再使用静态 setter
 *   使用方通过 ApplicationContext 获取 ThemeManager/ImageLoader 并构造注入
 *
 * 防串图：loadFromUrl 内部捕获 this 并校验 m_currentUrl，控件复用时丢弃过期回调
 */
class SCAlbumCover : public QLabel
{
    Q_OBJECT
public:
    /**
     * @brief 构造 SCAlbumCover
     * @param themeManager 主题管理器（用于圆角半径，可空）
     * @param imageLoader  图片加载器（必非空）
     * @param parent       父控件
     */
    explicit SCAlbumCover(ThemeManager* themeManager, ImageLoader* imageLoader,
                          QWidget* parent = nullptr)
        : QLabel(parent)
        , m_themeManager(themeManager)
        , m_imageLoader(imageLoader)
    {
        setObjectName("scAlbumCover");
        setAttribute(Qt::WA_StyledBackground, true);
        setAlignment(Qt::AlignCenter);
        setText("");
    }

    void loadFromUrl(const QString& url);

    void setPixmap(const QPixmap& pix)
    {
        if (pix.isNull()) return;
        m_raw = pix;
        updateScaled();
    }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QLabel::resizeEvent(e);
        if (!m_raw.isNull()) updateScaled();
    }

private:
    void updateScaled();

private:
    ThemeManager* m_themeManager;
    ImageLoader*  m_imageLoader;
    QPixmap       m_raw;
    QString       m_currentUrl;  ///< 防串图：当前绑定的 URL
};
