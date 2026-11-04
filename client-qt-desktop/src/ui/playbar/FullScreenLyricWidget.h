/**
 * @file FullScreenLyricWidget.h
 * @brief 全屏歌词窗口
 *
 * 职责：
 *   - 全屏显示歌词（使用 LyricCanvas 渲染）
 *   - 封面展示 + 黑胶旋转动画
 *   - 播放控制（播放/暂停、上一首、下一首、播放模式）
 *   - 进度条（带 hover 时间浮窗）
 *   - 动态背景（根据封面提取主色调）
 *   - 推荐歌曲面板
 *   - 收藏功能
 *   - 进入/退出动画
 *   - 响应主题切换
 *
 * 设计模式：
 *   - MVC Pattern：LyricCanvas（View）+ LyricParser（Model）
 *   - Observer Pattern：监听多个 Service 的信号
 *   - Facade Pattern：作为全屏歌词功能的统一入口
 */

#pragma once

#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimer>
#include <QPropertyAnimation>
#include <QGraphicsBlurEffect>
#include <QList>
#include "core/lyric/LyricParser.h"
#include "ui/widgets/SCGlassWidget.h"

class NetworkService;
class LyricCanvas;
class ThemeManager;
class ImageLoader;
class PlaybackStatsService;
class QVBoxLayout;

/**
 * @class FullScreenLyricWidget
 * @brief 全屏歌词窗口
 *
 * 核心特性：
 * - 全屏歌词显示（使用高性能 LyricCanvas）
 * - 黑胶旋转动画（根据播放状态动态调整速度）
 * - 动态背景（从封面提取主色调，渐变效果）
 * - 封面过渡动画（歌曲切换时平滑过渡）
 * - 进度条（带 hover 时间浮窗）
 * - 播放控制（播放/暂停、上一首、下一首、播放模式）
 * - 收藏按钮（带状态切换）
 * - 进入/退出动画（滑入滑出）
 * - 控制栏自动隐藏（鼠标不动时渐隐）
 * - 推荐歌曲面板
 * - 主题感知颜色
 */
class FullScreenLyricWidget : public SCGlassWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(FullScreenLyricWidget)
    Q_PROPERTY(double slideOffset READ slideOffset WRITE setSlideOffset)
    Q_PROPERTY(double ctrlBarOpacity READ ctrlBarOpacity WRITE setCtrlBarOpacity)

public:
    /**
     * @brief 构造函数
     * @param net 网络服务（用于歌词获取）
     * @param themeManager 主题管理器（必非空）
     * @param imageLoader 图片加载器（用于封面加载）
     * @param statsService 播放统计服务（用于收藏计数）
     * @param parent 父对象
     */
    explicit FullScreenLyricWidget(NetworkService* net, ThemeManager* themeManager,
                                   ImageLoader* imageLoader, PlaybackStatsService* statsService,
                                   QWidget* parent = nullptr);

    /** @brief 析构函数 */
    ~FullScreenLyricWidget() override;

    /**
     * @brief 加载歌曲数据
     * @param song 歌曲 JSON
     */
    void loadSong(const QJsonObject& song);

    /**
     * @brief 设置播放队列
     * @param queue 播放队列
     * @param currentIndex 当前索引
     */
    void setQueue(const QJsonArray& queue, int currentIndex);

    /**
     * @brief 设置歌词文本（含翻译）
     * @param lrc 歌词文本
     * @param trans 翻译文本（可选）
     */
    void setLyric(const QString& lrc, const QString& trans = {});

    /** @brief 显示窗口（带动画） */
    void showAnimated();

    /** @brief 隐藏窗口（带动画） */
    void hideAnimated();

    /**
     * @brief 更新播放进度
     * @param currentTime 当前时间（秒）
     * @param duration 总时长（秒）
     * @param isPlaying 是否正在播放
     */
    void updateProgress(double currentTime, double duration, bool isPlaying);

    /**
     * @brief 应用主题样式
     * @param theme 主题名称（"light" 或 "dark"）
     */
    void applyTheme(const QString& theme);

signals:
    /** @brief 窗口显示动画开始信号 */
    void showing();

    /** @brief 窗口隐藏动画开始信号 */
    void hiding();

    /** @brief 窗口关闭信号 */
    void closed();

    /** @brief 播放/暂停切换请求 */
    void playToggled();

    /** @brief 下一首请求 */
    void nextRequested();

    /** @brief 上一首请求 */
    void prevRequested();

    /** @brief 播放模式切换请求 */
    void modeToggled();

    /**
     * @brief 跳转进度请求
     * @param fraction 进度比例（0.0 ~ 1.0）
     */
    void seekRequested(double fraction);

    /**
     * @brief 收藏请求
     * @param song 当前歌曲
     */
    void favoriteRequested(const QJsonObject& song);

protected:
    /**
     * @brief 绘制事件（绘制背景渐变）
     * @param e 绘制事件
     */
    void paintEvent(QPaintEvent* e) override;

    /**
     * @brief 键盘事件（Esc 关闭，空格播放/暂停）
     * @param e 键盘事件
     */
    void keyPressEvent(QKeyEvent* e) override;

    /**
     * @brief 事件过滤器（处理进度条 hover、按钮 proximity 等）
     * @param obj 目标对象
     * @param e 事件
     * @return true 表示已处理
     */
    bool eventFilter(QObject* obj, QEvent* e) override;

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /** @brief 设置顶部栏（标题、艺术家） */
    void setupTopBar(QVBoxLayout* root);

    /** @brief 设置主区域（封面、歌词） */
    void setupMainArea(QVBoxLayout* root);

    /** @brief 设置控制栏（播放按钮、进度条） */
    void setupControlBar(QVBoxLayout* root);

    /** @brief 设置推荐面板 */
    void setupRecommendPanel(QVBoxLayout* root);

    /**
     * @brief 获取歌词
     * @param musicId 歌曲 ID
     */
    void fetchLyric(qint64 musicId);

    /** @brief 刷新歌词行列表 */
    void refreshLyricLines();

    /** @brief 更新黑胶旋转动画 */
    void updateVinylAnimation();

    /**
     * @brief 更新按钮 proximity 效果
     * @param mousePos 鼠标位置
     */
    void updateButtonProximity(const QPoint& mousePos);

    /** @brief 重置按钮 proximity 效果 */
    void resetButtonProximity();

    /**
     * @brief 更新进度条 tooltip
     * @param pos 鼠标位置
     */
    void updateProgressTooltip(const QPoint& pos);

    /**
     * @brief 控制栏淡入淡出
     * @param show true 显示，false 隐藏
     */
    void fadeControls(bool show);

    /** @brief 显示推荐歌曲面板 */
    void showRecommendations();

    /**
     * @brief 提取图片主色调
     * @param px 图片
     * @return 主色调
     */
    QColor extractDominantColor(const QPixmap& px);

    /**
     * @brief 应用背景渐变
     * @param dominant 主色调
     */
    void applyBackgroundGradient(const QColor& dominant);

    /** @brief 启动封面过渡动画 */
    void startCoverTransition();

    QList<LyricLine> m_lines;            ///< 歌词行列表
    int m_currentLine = -1;              ///< 当前歌词行索引

    SCGlassWidget* m_body = nullptr;     ///< 主体容器
    QLabel* m_title = nullptr;           ///< 歌曲标题
    QLabel* m_artist = nullptr;          ///< 艺术家名称
    LyricCanvas* m_lyricCanvas = nullptr; ///< 歌词渲染画布
    QLabel* m_coverLabel = nullptr;      ///< 封面标签
    QPushButton* m_favBtn = nullptr;     ///< 收藏按钮
    QPushButton* m_playBtn = nullptr;    ///< 播放按钮
    QPushButton* m_prevBtn = nullptr;    ///< 上一首按钮
    QPushButton* m_nextBtn = nullptr;    ///< 下一首按钮
    QPushButton* m_modeBtn = nullptr;    ///< 播放模式按钮
    QPushButton* m_closeBtn = nullptr;   ///< 关闭按钮
    QSlider* m_progressSlider = nullptr; ///< 进度条
    QLabel* m_progressTip = nullptr;     ///< 进度条 hover 时间浮窗
    QWidget* m_ctrlBar = nullptr;        ///< 控制栏
    QPixmap m_coverPix;                  ///< 当前封面

    QTimer* m_vinylTimer = nullptr;      ///< 黑胶旋转定时器
    double m_vinylAngle = 0;             ///< 黑胶旋转角度
    double m_targetVinylSpeed = 1.5;     ///< 目标旋转速度
    double m_currentVinylSpeed = 0;      ///< 当前旋转速度（平滑过渡）
    double m_vinylBreathPhase = 0;       ///< 黑胶呼吸动画相位
    double m_vinylBreathSpeed = 0.00349; ///< 黑胶呼吸动画速度
    bool m_isPlaying = false;            ///< 是否正在播放

    QPropertyAnimation* m_slideAnim = nullptr;       ///< 滑入滑出动画
    double m_slideOffset = 1.0;                     ///< 滑动偏移量

    QTimer* m_hideTimer = nullptr;                  ///< 控制栏自动隐藏定时器
    QPropertyAnimation* m_ctrlBarOpacityAnim = nullptr; ///< 控制栏透明度动画
    double m_ctrlBarOpacity = 1.0;                  ///< 控制栏透明度
    bool m_ctrlBarVisible = true;                   ///< 控制栏是否可见
    double m_currentDuration = 0.0;                 ///< 当前歌曲总时长

    QPixmap m_coverOldPix;                          ///< 旧封面（用于过渡）
    QLabel* m_coverOverlayLabel = nullptr;          ///< 封面过渡覆盖层
    QColor m_bgColor;                               ///< 背景颜色
    QPropertyAnimation* m_coverTransitionAnim = nullptr; ///< 封面过渡动画

    QWidget* m_recommendPanel = nullptr;            ///< 推荐面板
    QList<QPushButton*> m_proximityButtons;         ///< Proximity 按钮列表
    QJsonObject m_currentSong;                      ///< 当前歌曲
    QJsonArray m_queue;                             ///< 播放队列
    int m_queueIndex = -1;                          ///< 当前队列索引

    /** @brief 获取滑动偏移量 */
    double slideOffset() const { return m_slideOffset; }

    /** @brief 设置滑动偏移量 */
    void setSlideOffset(double v);

    /** @brief 获取控制栏透明度 */
    double ctrlBarOpacity() const { return m_ctrlBarOpacity; }

    /** @brief 设置控制栏透明度 */
    void setCtrlBarOpacity(double v);

    NetworkService* m_net = nullptr;               ///< 网络服务
    ThemeManager* m_themeManager = nullptr;        ///< 主题管理器
    ImageLoader* m_imageLoader = nullptr;          ///< 图片加载器
    PlaybackStatsService* m_statsService = nullptr; ///< 播放统计服务
};