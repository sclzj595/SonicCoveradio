/**
 * @file LyricCanvas.h
 * @brief 高性能歌词渲染画布
 *
 * 职责：
 *   - 渲染歌词文本，支持多行显示
 *   - 当前歌词行高亮 + 呼吸动画效果
 *   - 预渲染缓存优化（静态歌词缓存 + 外发光缓存）
 *   - 点击歌词跳转播放进度
 *   - 响应主题切换，动态调整颜色
 *
 * 性能优化：
 *   - 静态歌词预渲染到 m_cache，避免重复绘制
 *   - 当前活动行单独绘制，只更新 dirty rect
 *   - 外发光预渲染到 m_glowCache，减少 drawText 次数
 *   - 呼吸动画定时器间隔 80ms，条件启动（仅播放时）
 *   - 非活动行字体逐级缩小，减少渲染开销
 *
 * 设计模式：
 *   - Observer Pattern：监听 ThemeManager::themeChanged 信号
 *   - Strategy Pattern：不同状态行使用不同字体和颜色策略
 */

#pragma once

#include <QWidget>
#include <QList>
#include <QTimer>
#include <QPixmap>
#include <QColor>
#include "core/lyric/LyricParser.h"

class ThemeManager;

/**
 * @class LyricCanvas
 * @brief 高性能歌词渲染画布
 *
 * 核心特性：
 * - 多行歌词同时显示，当前行居中高亮
 * - 呼吸动画效果（80ms 间隔，条件启动）
 * - 外发光效果（预渲染缓存）
 * - 点击跳转（根据点击位置计算时间）
 * - 主题感知颜色（accent、text、text.dim）
 * - 字体大小分级（当前行 20px，近行 17px，其他 15px）
 */
class LyricCanvas : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LyricCanvas)
    Q_PROPERTY(int currentLine READ currentLine WRITE setCurrentLine)
    Q_PROPERTY(double breathPhase READ breathPhase NOTIFY breathable)

public:
    /**
     * @brief 构造函数
     * @param themeManager 主题管理器（必非空）
     * @param parent 父对象
     */
    explicit LyricCanvas(ThemeManager* themeManager, QWidget* parent = nullptr);

    /** @brief 析构函数 */
    ~LyricCanvas() override;

    /**
     * @brief 设置歌词行列表
     * @param lines 歌词行列表
     */
    void setLyricLines(const QList<LyricLine>& lines);

    /**
     * @brief 设置当前歌词行
     * @param line 行索引
     */
    void setCurrentLine(int line);

    /** @brief 获取当前歌词行 */
    int  currentLine() const { return m_currentLine; }

    /**
     * @brief 设置播放进度
     * @param currentTimeSec 当前时间（秒）
     */
    void setProgress(double currentTimeSec);

    /**
     * @brief 设置播放状态（影响呼吸动画）
     * @param playing 是否正在播放
     */
    void setPlaying(bool playing);

    /** @brief 应用主题样式，从 ThemeManager 获取颜色 token */
    void applyTheme();

    /** @brief 获取当前行垂直中心位置 */
    double currentLineYCenter() const;

    /** @brief 获取呼吸动画相位 */
    double breathPhase() const { return m_breathPhase; }

signals:
    /**
     * @brief 请求跳转进度
     * @param timeSec 目标时间（秒）
     */
    void seekRequested(double timeSec);

    /** @brief 呼吸动画相位变化信号 */
    void breathable();

protected:
    /**
     * @brief 绘制事件
     * @param e 绘制事件
     */
    void paintEvent(QPaintEvent* e) override;

    /**
     * @brief 尺寸变化事件（触发缓存重建）
     * @param e 尺寸变化事件
     */
    void resizeEvent(QResizeEvent* e) override;

    /**
     * @brief 鼠标点击事件（跳转进度）
     * @param e 鼠标事件
     */
    void mousePressEvent(QMouseEvent* e) override;

    /**
     * @brief 隐藏事件（停止呼吸动画）
     * @param e 隐藏事件
     */
    void hideEvent(QHideEvent*) override;

    /**
     * @brief 显示事件（启动呼吸动画）
     * @param e 显示事件
     */
    void showEvent(QShowEvent*) override;

private:
    /** @brief 重建渲染缓存 */
    void rebuildCache();

    /** @brief 呼吸动画定时器回调 */
    void onBreathTick();

    QColor m_colorAccent;    ///< 主题强调色（当前行高亮）
    QColor m_colorText;      ///< 主题文字颜色
    QColor m_colorTextDim;   ///< 主题暗淡文字颜色（非活动行）
    QFont  m_fontActive;     ///< 当前行字体（20px）
    QFont  m_fontNear;       ///< 近行字体（17px）
    QFont  m_fontOther;      ///< 其他行字体（15px）

    QList<LyricLine> m_lines;         ///< 歌词行列表
    int    m_currentLine = -1;        ///< 当前歌词行索引
    double m_progressSec = 0.0;       ///< 当前播放进度（秒）
    bool   m_isPlaying = false;       ///< 是否正在播放

    QPixmap m_cache;                  ///< 静态歌词渲染缓存
    QPixmap m_glowCache;              ///< 当前行外发光预渲染缓存
    bool    m_cacheDirty = true;      ///< 缓存是否需要重建
    bool    m_glowCacheDirty = true;  ///< 外发光缓存是否需要重建

    /**
     * @struct LineLayout
     * @brief 单行歌词布局信息
     */
    struct LineLayout {
        QRectF textRect;    ///< 文本边界
        QRectF drawRect;    ///< 绘制边界
        double totalHeight; ///< 总高度（含间距）
        int    fontSize;    ///< 字体大小
    };
    QList<LineLayout> m_layoutCache;  ///< 布局缓存

    QTimer* m_breathTimer = nullptr;  ///< 呼吸动画定时器
    double  m_breathPhase = 0.0;      ///< 呼吸动画相位（0~2π）

    static constexpr double kBreathSpeed = 0.07;        ///< 呼吸动画速度
    static constexpr std::chrono::milliseconds kBreathInterval{80};     ///< 呼吸动画定时器间隔
    static constexpr double kBreathOpMin = 0.92;        ///< 呼吸动画最小透明度
    static constexpr double kBreathOpMax = 1.0;         ///< 呼吸动画最大透明度

    static constexpr int    kActiveFontPx = 20;         ///< 当前行字体大小（px）
    static constexpr int    kNearFontPx   = 17;         ///< 近行字体大小（px）
    static constexpr int    kOtherFontPx  = 15;         ///< 其他行字体大小（px）

    static constexpr double kNearOpacity = 0.85;        ///< 近行透明度

private:
    ThemeManager* m_themeManager = nullptr;  ///< 主题管理器
};