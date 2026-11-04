/**
 * @file PlaylistDelegate.h
 * @brief 歌单列表自定义委托，负责歌曲条目的绘制和交互
 *
 * 职责：
 *   - 绘制歌曲列表项的封面、标题、艺术家、时长等信息
 *   - 处理播放状态高亮和 hover 效果
 *   - 异步加载封面图片，支持缓存机制
 *   - 响应主题切换，动态调整颜色
 *
 * 设计模式：
 *   - Delegate Pattern：自定义 QStyledItemDelegate 实现列表项渲染
 *   - Observer Pattern：监听 ThemeManager::themeChanged 信号
 */

#pragma once

#include <QStyledItemDelegate>
#include <QHash>
#include <QCache>
#include <QColor>

class ImageLoader;
class PlayerController;
class ThemeManager;

/**
 * @class PlaylistDelegate
 * @brief 歌单列表自定义委托
 *
 * 负责 QListView 中歌曲条目的绘制，包括：
 * - 封面图片（带圆角裁剪）
 * - 歌曲名称和艺术家信息
 * - 时长显示
 * - 播放状态高亮
 * - Hover 效果（封面放大、播放按钮）
 * - 列表分割线
 */
class PlaylistDelegate : public QStyledItemDelegate
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistDelegate)

public:
    /**
     * @brief 构造函数
     * @param imageLoader 图片加载器（必非空）
     * @param controller 播放器控制器（可选，用于判断播放状态）
     * @param themeManager 主题管理器（可选，用于主题切换）
     * @param parent 父对象
     */
    explicit PlaylistDelegate(ImageLoader* imageLoader, PlayerController* controller = nullptr,
                              ThemeManager* themeManager = nullptr, QObject* parent = nullptr);

    /** @brief 析构函数 */
    ~PlaylistDelegate() override;

    /**
     * @brief 绘制列表项
     * @param painter 绘制器
     * @param option 样式选项（包含选中/hover状态）
     * @param index 模型索引
     */
    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

    /**
     * @brief 获取列表项尺寸
     * @param option 样式选项
     * @param index 模型索引
     * @return 项尺寸（固定高度 68px）
     */
    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override;

    /** @brief 清空封面缓存 */
    void clearCache();

    /** @brief 应用主题样式，从 ThemeManager 获取颜色 token */
    void applyTheme();

signals:
    /**
     * @brief 封面加载完成信号
     * @param url 封面 URL
     */
    void coverReady(const QString& url);

    /**
     * @brief 请求加载封面信号（用于将加载逻辑从 paint() 中解耦）
     * @param index 模型索引
     */
    void requestCoverLoad(const QModelIndex& index);

private slots:
    /**
     * @brief 处理封面加载请求
     * @param index 模型索引
     */
    void onCoverLoadRequested(const QModelIndex& index);

private:
    /**
     * @brief 格式化时长显示
     * @param ms 毫秒数
     * @return 格式化后的字符串（如 "3:45"）
     */
    QString formatDuration(int ms) const;

    /**
     * @brief 判断当前索引是否为正在播放的歌曲
     * @param index 模型索引
     * @return true 表示正在播放
     */
    bool isCurrentPlaying(const QModelIndex& index) const;

    ImageLoader* m_imageLoader = nullptr;       ///< 图片加载器
    PlayerController* m_controller = nullptr;   ///< 播放器控制器
    ThemeManager* m_themeManager = nullptr;    ///< 主题管理器
    mutable QCache<QString, QPixmap> m_coverCache;    ///< 封面缓存（2MB 容量）
    mutable QHash<QString, bool> m_loadingUrls;       ///< 正在加载的 URL 集合（去重）

    QColor m_colorText;          ///< 主题文字颜色
    QColor m_colorTextMuted;     ///< 主题次要文字颜色
    QColor m_colorTextDim;       ///< 主题暗淡文字颜色
    QColor m_colorBgElevated;    ///< 主题抬高背景色
    QColor m_colorBrandOrange;   ///< 主题品牌橙色
    QColor m_colorDivider;       ///< 主题分割线颜色

    mutable QFont m_nameFont;     ///< 歌曲名称字体（14px, DemiBold）
    mutable QFont m_artistFont;  ///< 艺术家字体（12px）
    mutable QFont m_durationFont; ///< 时长字体（12px, UI）
    mutable QFont m_iconFont;    ///< 图标字体（14px, Bold）
};