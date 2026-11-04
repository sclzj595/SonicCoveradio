/**
 * @file PlayerBar.h
 * @brief 底部播放栏（常驻 UI）
 *
 * 职责：
 *   - 封面 / 歌名 / 歌手展示
 *   - 播放控制按钮（上/下一首、暂停、播放模式、倍速、AB 循环）
 *   - 进度条 + 音量控制
 *   - 播放列表菜单
 *
 * 架构：
 *   - 持有 PlayerController（编排器）和 PlaylistMenu
 *   - 构造函数不初始化 AudioEngine（QMediaPlayer），改为外部调用 initEngine()
 *   - AudioEngine 的 WMF 后端初始化通过 QTimer::singleShot(0) 延迟到事件循环
 *
 * 设计模式：
 *   - Observer Pattern：监听 PlayerController 的各种信号
 *   - Facade Pattern：作为播放控制的统一入口
 */

#pragma once

#include <QPushButton>
#include <QSlider>
#include <QLabel>
#include <QJsonObject>
#include <QJsonArray>

#include "ui/widgets/SCGlassWidget.h"
#include "ui/playbar/PlaylistMenu.h"

class LyricOverlay;
class PlayerController;
class ThemeManager;
class ImageLoader;
class QHBoxLayout;
class SyncClient;
class ContinuePlaybackDialog;
class SyncClient;
class ContinuePlaybackDialog;

/**
 * @class PlayerBar
 * @brief 底部播放栏
 *
 * 作为播放器的核心 UI 组件，提供完整的播放控制功能：
 * - 封面显示（支持主题切换时保持封面）
 * - 歌曲信息展示（歌名、歌手）
 * - 播放控制（播放/暂停、上一首、下一首）
 * - 播放模式（顺序、循环、单曲循环、随机）
 * - 进度条（带 hover 浮窗显示时间）
 * - 音量控制（滑块 + 按钮）
 * - 高级功能（倍速、AB 循环、歌词切换）
 * - 播放列表菜单
 */
class PlayerBar : public SCGlassWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlayerBar)

public:
    /**
     * @brief 构造函数
     * @param controller 播放器控制器（必非空）
     * @param themeManager 主题管理器（必非空）
     * @param imageLoader 图片加载器（必非空）
     * @param parent 父对象
     */
    explicit PlayerBar(PlayerController* controller, ThemeManager* themeManager,
                       ImageLoader* imageLoader, QWidget* parent = nullptr);

    /** @brief 析构清理无父对象的独立 tooltip 窗口 */
    ~PlayerBar() override;

    /**
     * @brief 设置悬浮歌词 overlay 引用
     * @param overlay 悬浮歌词组件
     */
    void setLyricOverlay(LyricOverlay* overlay);

    /**
     * @brief 抑制/恢复由内部播放状态变化触发的 setVisible(true)
     *
     * 当外部（如全屏歌词）需要接管 PlayerBar 的可见性时，应设置为 true，
     * 避免 songChanged 等信号自动把播放栏显示出来；外部释放控制权后恢复 false。
     * @param suppressed true 表示抑制自动显示
     */
    void setVisibilitySuppressed(bool suppressed);

    /**
     * @brief 延迟初始化音频引擎（QMediaPlayer + QAudioOutput）
     *
     * 构造时不创建 QMediaPlayer（WMF 后端可能阻塞主线程），
     * 由 MainWindow 在事件循环启动后通过 QTimer::singleShot(0) 调用。
     */
    void initEngine();
    void setSyncClient(SyncClient* syncClient);

    /** @brief 获取 PlayerController */
    PlayerController* controller() const { return m_controller; }

signals:
    /**
     * @brief 请求打开全屏歌词
     * @param song 当前歌曲 JSON
     */
    void fullLyricRequested(const QJsonObject& song);

    /**
     * @brief 播放进度更新（时间秒、总时长秒、是否播放中）
     * @param currentTime 当前播放时间（秒）
     * @param duration 总时长（秒）
     * @param isPlaying 是否正在播放
     */
    void progressUpdated(double currentTime, double duration, bool isPlaying);

public slots:
    /**
     * @brief 播放单首歌曲
     * @param song 歌曲 JSON
     */
    void playSong(const QJsonObject& song);

    /**
     * @brief 播放歌单
     * @param tracks 歌曲列表
     * @param startIndex 起始索引
     */
    void playPlaylist(const QJsonArray& tracks, int startIndex);

    /** @brief 播放/暂停切换 */
    void togglePlay();

    /** @brief 播放下一首 */
    void playNext();

    /** @brief 播放上一首 */
    void playPrev();

    /**
     * @brief 跳转到指定进度
     * @param fraction 进度比例（0.0 ~ 1.0）
     */
    void seekTo(double fraction);

    /** @brief 切换播放模式 */
    void togglePlayMode();

    /**
     * @brief 设置播放速度
     * @param rate 倍速（如 1.0, 1.5, 2.0）
     */
    void setSpeed(double rate);

    /** @brief 切换 AB 循环 */
    void toggleABRepeat();

    /** @brief 切换悬浮歌词显隐（持久化用户选择） */
    void toggleLyricOverlay();

    /** @brief 音量+（步进 5%） */
    void volumeUp();

    /** @brief 音量-（步进 5%） */
    void volumeDown();

    /** @brief 静音切换 */
    void toggleMute();

    /** @brief 恢复上次播放状态（带 UI 反馈） */
    bool resumeLastPlay();

    /** @brief 静默恢复上次播放状态（不带 UI 反馈） */
    bool resumeLastPlaySilent();

    /** @brief 持久化当前播放状态到 SQLite */
    void savePlayState();

protected:
    /**
     * @brief 事件过滤器（处理进度条 hover 等）
     * @param obj 目标对象
     * @param ev 事件
     * @return true 表示已处理
     */
    bool eventFilter(QObject* obj, QEvent* ev) override;

private slots:
    /**
     * @brief 歌曲切换处理
     * @param song 新歌曲 JSON
     */
    void onSongChanged(const QJsonObject& song);

    /**
     * @brief 播放状态变化处理
     * @param playing 是否正在播放
     */
    void onPlaybackStateChanged(bool playing);

    /**
     * @brief 进度更新处理
     * @param cur 当前时间（秒）
     * @param dur 总时长（秒）
     * @param playing 是否正在播放
     */
    void onProgressUpdated(double cur, double dur, bool playing);

    /**
     * @brief 播放模式变化处理
     * @param mode 新模式（0:顺序, 1:单曲循环, 2:随机）
     */
    void onModeChanged(int mode);

    /**
     * @brief 歌词加载完成处理
     * @param lrc 歌词内容
     */
    void onLyricReady(const QString& lrc);

    /**
     * @brief 状态消息更新处理
     * @param suffix 状态后缀
     */
    void onStatusMessage(const QString& suffix);

    /**
     * @brief 队列变化处理
     * @param tracks 新队列
     * @param index 当前索引
     */
    void onQueueChanged(const QJsonArray& tracks, int index);

    /**
     * @brief 播放列表选择处理
     * @param index 选中索引
     */
    void onPlaylistTrackSelected(int index);
    void onResumeAvailable(const QJsonObject& state);
    void onContinuePlaybackRequested();
    void onSkipPlaybackRequested();

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /** @brief 设置封面区域 */
    void setupCoverArea(QHBoxLayout* layout);

    /** @brief 设置信息区域 */
    void setupInfoSection(QHBoxLayout* layout);

    /** @brief 设置进度条 */
    void setupProgressBar(QHBoxLayout* layout);

    /** @brief 设置传输控制按钮 */
    void setupTransportControls(QHBoxLayout* layout);

    /** @brief 设置高级控制按钮 */
    void setupAdvancedControls(QHBoxLayout* layout);

    /** @brief 设置音量控制 */
    void setupVolumeControl(QHBoxLayout* layout);

    /**
     * @brief 加载封面图片
     * @param url 封面 URL
     */
    void loadCover(const QString& url);

    /**
     * @brief 更新模式按钮图标
     * @param mode 播放模式
     */
    void updateModeBtn(int mode);

    /** @brief 更新所有图标（主题切换时调用） */
    void updateIcons();

    /**
     * @brief 文本截断处理
     * @param lbl 目标标签
     * @param text 原始文本
     * @return 截断后的文本
     */
    QString elideText(QLabel* lbl, const QString& text) const;

    /**
     * @brief 更新进度条 tooltip
     * @param pos 鼠标位置
     */
    void updateProgressTooltip(const QPoint& pos);

    /**
     * @brief 应用歌词可见性设置
     * @param save 是否保存到配置
     */
    void applyLyricVisibility(bool save);

    QPushButton* m_cover = nullptr;       ///< 封面按钮
    QLabel* m_nameLabel = nullptr;        ///< 歌曲名称标签
    QLabel* m_artistLabel = nullptr;      ///< 艺术家标签
    QSlider* m_progress = nullptr;        ///< 进度条
    QSlider* m_volumeSlider = nullptr;    ///< 音量滑块
    QPushButton* m_playBtn = nullptr;     ///< 播放按钮
    QPushButton* m_prevBtn = nullptr;     ///< 上一首按钮
    QPushButton* m_nextBtn = nullptr;     ///< 下一首按钮
    QPushButton* m_modeBtn = nullptr;     ///< 播放模式按钮
    QPushButton* m_speedBtn = nullptr;    ///< 倍速按钮
    QPushButton* m_abBtn = nullptr;       ///< AB 循环按钮
    QPushButton* m_playlistBtn = nullptr; ///< 播放列表按钮
    QLabel* m_progressTip = nullptr;      ///< 进度条 hover 时间浮窗
    QPushButton* m_lyricBtn = nullptr;    ///< 歌词按钮引用（同步 active 状态）
    QPushButton* m_volBtn = nullptr;      ///< 音量按钮引用（主题切换重载图标）
    PlaylistMenu* m_playlistMenu = nullptr; ///< 播放列表菜单

    LyricOverlay* m_lyricOverlay = nullptr;    ///< 悬浮歌词引用
    PlayerController* m_controller = nullptr;  ///< 播放器控制器
    ThemeManager* m_themeManager = nullptr;    ///< 主题管理器
    ImageLoader* m_imageLoader = nullptr;
    SyncClient* m_syncClient = nullptr;
    ContinuePlaybackDialog* m_resumeDialog = nullptr;      ///< 图片加载器

    bool m_sliderPressed = false;          ///< 进度条是否被按下
    bool m_lyricVisible = false;           ///< 用户持久化的歌词显隐状态
    QString m_currentName;                 ///< 当前歌曲名称
    QString m_statusSuffix;                ///< 状态后缀
    QJsonObject m_currentSong;             ///< 当前歌曲 JSON
    QJsonArray m_currentQueue;             ///< 当前播放队列
    int m_currentQueueIndex = -1;          ///< 当前队列索引

    bool m_abActive = false;               ///< AB 循环是否激活
    double m_abPointA = -1;                ///< AB 循环起点
    double m_abPointB = -1;                ///< AB 循环终点

    bool m_isMuted = false;                ///< 是否静音
    int m_lastVolume = 70;                 ///< 静音前音量，用于恢复
    double m_currentDuration = 0.0;        ///< 当前歌曲总时长，用于进度条 hover 浮窗

    bool m_visibilitySuppressed = false;   ///< 外部是否接管可见性（如全屏歌词）

    QPixmap m_currentCover;

    QJsonObject m_pendingResumeState;                ///< 保存当前封面，主题切换时恢复
};




