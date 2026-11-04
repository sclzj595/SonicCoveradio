#pragma once

#include <QMainWindow>
#include <QStackedWidget>
#include <QPushButton>
#include <QLabel>
#include <QString>
#include <QCloseEvent>
#include <QVector>
#include <QPointer>
#include <QElapsedTimer>
#include <memory>  // std::unique_ptr

class UIPerfMonitor;

class LoginWidget;
class SearchWidget;
class PlayerBar;
class TrayManager;
class HotkeyManager;
class LyricOverlay;
class FullScreenLyricWidget;
class ImmersivePlayerWidget;
class PlaylistWidget;
class PlaylistDetailWidget;
class HistoryWidget;
class LikesWidget;
class LocalMusicWidget;
class SettingsWidget;
class HomeWidget;
class NetworkService;
class StartupCoordinator;
class SyncCoordinator;
class ApplicationContext;
class NavigationManager;

/**
 * @brief 主窗口：完整导航栏 + 多页面栈 + 系统托盘 + 全局快捷键 + 悬浮歌词
 *
 * 架构分层：
 *   - 页面通过 QStackedWidget 管理（Login / Home / Search / Playlists ...）
 *   - 顶部 60px 自定义标题栏（FramelessWindowHint），WM_NCHITTEST 做几何判断
 *   - 底部 84px PlayerBar 常驻
 *   - 启动流程由 StartupCoordinator 统一协调
 */
class MainWindow : public QMainWindow
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MainWindow)

public:
    /**
     * @brief 构造主窗口
     * @param appContext 应用上下文（依赖注入）
     * @param parent 父窗口（通常为 nullptr）
     * @note 构造时完成：NetworkService 启动 → 所有 Widget 创建 → DWM 毛玻璃属性
     *       QMediaPlayer 和 LocalSearch 索引初始化已延迟到事件循环
     */
    explicit MainWindow(ApplicationContext* appContext, QWidget* parent = nullptr);
    ~MainWindow();

    /** @brief 页面索引 */
    enum class Page : int { Login, Home, Search, Playlists, PlaylistDetail, History, Likes, LocalMusic, Settings, Immersive };

    /** @brief 切换到指定页面 */
    void switchPage(Page page);
    /** @brief 登录成功后由 showEnteringOverlay 内部调用，显示首页并预热数据 */
    void showSearchPage();
    /** @brief 返回登录页（登出时调用） */
    void showLoginPage();
    /** @brief 显示歌单详情页 */
    void showPlaylistDetail(qint64 playlistId);
    /** @brief 切换明暗主题 */
    void toggleTheme();
    /** @brief 切换悬浮歌词显隐 */
    void toggleLyricOverlay();
    /** @brief 当前主题名称 */
    QString currentTheme() const { return m_theme; }
    /** @brief 底部播放栏 */
    PlayerBar* playerBar() const { return m_playerBar; }

protected:
    void closeEvent(QCloseEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void showEvent(QShowEvent* e) override;   // ★ UI性能诊断：首帧耗时
    void paintEvent(QPaintEvent* e) override;  // ★ UI性能诊断：painting耗时
    bool event(QEvent* e) override;            // ★ UI性能诊断：LayoutRequest/Timer等事件
#ifdef Q_OS_WIN
    /**
     * @brief Windows 原生事件处理（FramelessWindowHint + DWM 定制）
     *
     * WM_NCCALCSIZE: 移除标准非客户区，让 DWM 绘制圆角阴影
     * WM_NCHITTEST:  纯几何判断（m_hitTestVisible 白名单），不依赖 widgetAt()
     */
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
#endif

public slots:
    /** @brief 主题切换回调（更新图标 + DWM 暗色模式） */
    void onThemeChanged(const QString& theme);

private:
    void setupUi();
    void setupFrostedGlass();
    void setupImmersiveConnections();  // ★ 沉浸式 + 全屏歌词 signal wiring

public:
    void updateNavActive(Page page);
    void updateNavVisibility(bool loggedIn);

    /**
     * @brief 登录成功后显示入场 overlay + 启动 StartupCoordinator
     *
     * 策略：
     *   - P0（首屏）：立即发起 HomeWidget 三请求（历史/歌单/推荐）
     *   - P1（后台）：Profile/Bind 延迟 500ms，不阻塞首屏
     *   - 最小展示：1.5s overlay 动画
     *   - 所有门控就绪 + 展示时间满足 → finishEntering()
     */
    void showEnteringOverlay();

    /**
     * @brief 注册标题栏可交互控件到 hit-test 白名单
     *
     * 在 WM_NCHITTEST 中遍历此列表做纯几何包含检测，命中即返回 HTCLIENT。
     * 不依赖 QApplication::widgetAt()，避免首帧布局未稳定时的命中测试不稳定。
     *
     * @param w 标题栏区域内的可交互控件（关闭/导航按钮等）
     */
    void registerHitTestVisible(QWidget* w);
    /** @brief 注销 hit-test 白名单中的控件（控件销毁前调用，避免悬空 QPointer） */
    void unregisterHitTestVisible(QWidget* w);

    // ====== 页面 / 控件 ======
    QStackedWidget* m_stack = nullptr;
    LoginWidget* m_loginWidget = nullptr;
    HomeWidget* m_homeWidget = nullptr;
    SearchWidget* m_searchWidget = nullptr;
    PlaylistWidget* m_playlistWidget = nullptr;
    PlaylistDetailWidget* m_playlistDetailWidget = nullptr;
    HistoryWidget* m_historyWidget = nullptr;
    LikesWidget* m_likesWidget = nullptr;
    LocalMusicWidget* m_localMusicWidget = nullptr;
    SettingsWidget* m_settingsWidget = nullptr;
    PlayerBar* m_playerBar = nullptr;

    /// ★ 防重入：showPlaylistDetail 500ms 内同一 playlistId 只处理一次
    qint64 m_lastDetailPlaylistId = -1;
    QElapsedTimer m_lastDetailTimer;

    QLabel* m_brandIcon = nullptr;

    // 导航按钮
    QPushButton* m_navHome = nullptr;
    QPushButton* m_navSearch = nullptr;
    QPushButton* m_navPlaylists = nullptr;
    QPushButton* m_navLikes = nullptr;
    QPushButton* m_navHistory = nullptr;
    QPushButton* m_navLocalMusic = nullptr;
    QPushButton* m_navSettings = nullptr;
    QPushButton* m_themeBtn = nullptr;
    QPushButton* m_bindNeteaseBtn = nullptr;
    QPushButton* m_logoutBtn = nullptr;

    TrayManager* m_tray = nullptr;
    HotkeyManager* m_hotkey = nullptr;
    LyricOverlay* m_lyricOverlay = nullptr;
    FullScreenLyricWidget* m_fullLyric = nullptr;
    ImmersivePlayerWidget* m_immersiveWidget = nullptr;

    // ====== 基础设施 ======
    ApplicationContext* m_appContext = nullptr;  ///< 应用上下文，管理所有核心组件（外部注入）
    NavigationManager* m_navManager = nullptr;  ///< ★ 导航管理器（分离信号连接和页面切换逻辑）
    NetworkService* m_net = nullptr;  ///< 网络层唯一入口（从 ApplicationContext 获取）
    SyncCoordinator* m_syncCoord = nullptr;  ///< ★ 跨端同步协调器（独立类，避免 God Object）

    QString m_theme = "dark";
    Page m_lastPageBeforeImmersive = Page::Home;  ///< 进入沉浸式前的页面

    // ====== 无边框窗口 hit-test ======
    QVector<QPointer<QWidget>> m_hitTestVisible;  ///< ★ P1修复: QPointer 自动防护悬空指针

    // ====== ★ UI性能诊断（独立工具类） ======
    std::unique_ptr<UIPerfMonitor> m_perf;  // 替代原先 7 个诊断成员

    // ====== 播放辅助 ======
    /** @brief 获取歌单内容并整单播放（首页点击歌单卡片时调用） */
    void playPlaylistContent(int playlistId);
    quint64 m_adHocReqId = 10000;  ///< 临时网络请求 ID 计数器

    // ====== 启动流程 ======
    StartupCoordinator* m_startupCoord = nullptr;  ///< 登录后启动协调器（Ready Gate 模式）
    QWidget* m_enterOverlay = nullptr;             ///< 登录后「正在进入…」全屏遮罩
    bool m_enteringDone = false;                   ///< 防重入：登录→首页流程已完成
    QMetaObject::Connection m_dataReadyConn;       ///< HomeWidget::dataReady 连接句柄（finishEntering 时断开）

    /** @brief 启动条件满足时：隐藏 overlay，显示完整首页 */
    void finishEntering();
};
