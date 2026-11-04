#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWM_SYSTEMBACKDROP_TYPE
typedef enum _DWM_SYSTEMBACKDROP_TYPE {
    DWMSBT_NONE = 0,
    DWMSBT_MAINWINDOW = 2
} DWM_SYSTEMBACKDROP_TYPE;
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

#include <Windows.h>
#include <windowsx.h>
#include <dwmapi.h>

#include <QApplication>
#include <QPixmap>

#include "MainWindow.h"
#include "login/LoginWidget.h"
#include "HomeWidget.h"
#include "SearchWidget.h"
#include "PlaylistWidget.h"
#include "PlaylistDetailWidget.h"
#include "HistoryWidget.h"
#include "LikesWidget.h"
#include "LocalMusicWidget.h"
#include "service/download/DownloadManager.h"
#include "SettingsWidget.h"
#include "playbar/PlayerBar.h"
#include "TrayManager.h"
#include "HotkeyManager.h"
#include "playbar/LyricOverlay.h"
#include "playbar/FullScreenLyricWidget.h"
#include "ImmersivePlayerWidget.h"
#include "core/network/NetworkService.h"
#include "core/network/HttpClient.h"
#include "core/audio/AudioEngine.h"
#include "service/offline/LocalCache.h"
#include "core/theme/ThemeManager.h"
#include "core/startup/StartupCoordinator.h"
#include "ui/widgets/SCGlassWidget.h"
#include "ui/widgets/SCAlbumCover.h"
#include "ui/widgets/SCToastWidget.h"
#include "ui/widgets/NoFocusRectStyle.h"
#include "utils/Logger.hpp"
#include "utils/IconHelper.h"
#include "utils/UIPerfMonitor.h"
#include "core/utils/MemoryMonitor.h"
#include "application/PlayerController.h"
#include "application/SyncCoordinator.h"
#include "application/ApplicationContext.h"
#include "NavigationManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTimer>
#include <QResizeEvent>
#include <QCloseEvent>
#include <QShowEvent>
#include <QPaintEvent>
#include <QWheelEvent>
#include <QStyleFactory>
#include <QLabel>
#include <QElapsedTimer>
#include <memory>

#pragma comment(lib, "dwmapi.lib")

MainWindow::MainWindow(ApplicationContext* appContext, QWidget* parent)
    : QMainWindow(parent)
    , m_appContext(appContext)
{
    m_perf = std::make_unique<UIPerfMonitor>();
    m_perf->startCtorTimer();

    setWindowTitle("SonicCoveradio");
    setWindowIcon(QIcon(":/icon-dark.png"));
    resize(1100, 720);
    setMinimumSize(900, 560);
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);

    // ★ 从 ApplicationContext 获取核心服务引用
    m_net = m_appContext->networkService();

    // ★ SCAlbumCover 已改为构造注入（DI 原则），不再需要全局静态 setter
    // ★ SCToastWidget 仍保留静态 setter（其 API 特殊，详见架构文档）
    SCToastWidget::setThemeManager(m_appContext->themeManager());

    // ★ Phase 2：连接 PlayerController 队列 Toast 提示（D-2-C：去重移动时触发）
    //   独立连接，避免 Toast 依赖耦合到具体 widget
    connect(m_appContext->playerController(), &PlayerController::queueToastRequested,
            this, [](const QString& message) {
        SCToastWidget::info(message);
    }, Qt::QueuedConnection);

    LOG_INFO("[MainWindow]" << "ApplicationContext initialized, NetSvc started, about to setupUi");

    setupUi();
    setupFrostedGlass();

    // 启动下载管理器，恢复未完成任务（由 ApplicationContext 管理）

    // 系统托盘
    m_tray = new TrayManager(this, m_appContext->themeManager(), this);
    connect(m_tray, &TrayManager::playPauseToggled, m_playerBar, [this]() { m_playerBar->togglePlay(); });
    connect(m_tray, &TrayManager::quitRequested, qApp, &QApplication::quit);

    // 全局快捷键
    m_hotkey = new HotkeyManager(this);
    m_hotkey->registerMediaKeys();
    m_hotkey->registerDefaultShortcuts();
    connect(m_hotkey, &HotkeyManager::playPause, m_playerBar, &PlayerBar::togglePlay);
    connect(m_hotkey, &HotkeyManager::next,      m_playerBar, &PlayerBar::playNext);
    connect(m_hotkey, &HotkeyManager::previous,  m_playerBar, &PlayerBar::playPrev);
    connect(m_hotkey, &HotkeyManager::volumeUp,   m_playerBar, &PlayerBar::volumeUp);
    connect(m_hotkey, &HotkeyManager::volumeDown, m_playerBar, &PlayerBar::volumeDown);
    connect(m_hotkey, &HotkeyManager::mute,       m_playerBar, &PlayerBar::toggleMute);
    connect(m_hotkey, &HotkeyManager::toggleLyric, m_playerBar, &PlayerBar::toggleLyricOverlay);
    connect(m_hotkey, &HotkeyManager::openSettings, this, [this]() { switchPage(Page::Settings); });

    // 悬浮歌词
    m_lyricOverlay = new LyricOverlay(m_appContext->themeManager(), nullptr);
    m_playerBar->setLyricOverlay(m_lyricOverlay);

    // 全屏歌词页
    m_fullLyric = new FullScreenLyricWidget(m_net, m_appContext->themeManager(),
                                             m_appContext->imageLoader(),
                                             m_appContext->playbackStatsService(), this);
    m_fullLyric->hide();

    // ★ 导航管理器：分离信号连接和页面切换逻辑，避免 MainWindow 成为 God Object
    m_navManager = new NavigationManager(this, m_stack, m_appContext->themeManager(), this);
    m_navManager->initialize(
        m_loginWidget,
        m_homeWidget,
        m_searchWidget,
        m_playlistWidget,
        m_playlistDetailWidget,
        m_historyWidget,
        m_likesWidget,
        m_localMusicWidget,
        m_settingsWidget,
        m_immersiveWidget,
        m_playerBar
    );

    // 网络就绪信号（保留，不属于导航逻辑）
    connect(m_net, &NetworkService::ready, m_loginWidget, &LoginWidget::onNetworkReady, Qt::QueuedConnection);

    // ★ 网易云式播放：首页整单播放（特殊逻辑，保留在 MainWindow）
    connect(m_homeWidget, &HomeWidget::playlistContentPlayRequested, this, &MainWindow::playPlaylistContent);

    // ====== ★ P0: 跨端同步协调器（独立类，避免 God Object） ======
    m_syncCoord = new SyncCoordinator(m_playerBar, m_net, m_appContext->syncClient(), this);

    // 沉浸式播放器 + 全屏歌词 signal wiring
    setupImmersiveConnections();

    switchPage(Page::Login);

    LOG_INFO("[MainWindow]" << "ctor done, setupUi+connections complete, elapsed="
             << m_perf->elapsedFromCtor() << "ms");
}

MainWindow::~MainWindow()
{
    // ★ ApplicationContext 自动管理所有核心组件的生命周期
    // 析构时会自动调用 shutdown()，无需手动清理
}

void MainWindow::setupImmersiveConnections()
{
    // ★ 沉浸式播放器启动
    connect(m_playerBar, &PlayerBar::fullLyricRequested, this, [this](const QJsonObject& song) {
        m_immersiveWidget->loadSong(song);
        QString lrc = m_playerBar->controller()->currentLyric();
        if (!lrc.isEmpty()) m_immersiveWidget->setLyric(lrc);
        m_lastPageBeforeImmersive = static_cast<Page>(m_stack->currentIndex());
        m_playerBar->setVisible(false);
        switchPage(Page::Immersive);
    });
    connect(m_playerBar->controller(), &PlayerController::songChanged,
            m_immersiveWidget, &ImmersivePlayerWidget::loadSong);
    connect(m_playerBar->controller(), &PlayerController::lyricReady, this,
            [this](const QString& lrc) {
                QString trans = m_playerBar->controller()->currentTranslation();
                m_immersiveWidget->setLyric(lrc, trans);
            });
    connect(m_playerBar, &PlayerBar::progressUpdated,
            m_immersiveWidget, &ImmersivePlayerWidget::updateProgress);
    connect(m_playerBar->controller(), &PlayerController::modeChanged,
            m_immersiveWidget, &ImmersivePlayerWidget::setPlayMode);

    // 沉浸式 → 返回 / 进入全屏
    connect(m_immersiveWidget, &ImmersivePlayerWidget::backRequested, this, [this]() {
        m_playerBar->setVisible(true);
        switchPage(m_lastPageBeforeImmersive);
    });
    connect(m_immersiveWidget, &ImmersivePlayerWidget::enterTrueFullscreen, this, [this]() {
        m_playerBar->setVisible(true);
        m_fullLyric->loadSong(m_immersiveWidget->currentSong());
        QString lrc = m_playerBar->controller()->currentLyric();
        QString trans = m_playerBar->controller()->currentTranslation();
        if (!lrc.isEmpty()) m_fullLyric->setLyric(lrc, trans);
        m_fullLyric->showAnimated();
        switchPage(m_lastPageBeforeImmersive);
    });
    connect(m_immersiveWidget, &ImmersivePlayerWidget::playToggled, m_playerBar, &PlayerBar::togglePlay);
    connect(m_immersiveWidget, &ImmersivePlayerWidget::nextRequested, m_playerBar, &PlayerBar::playNext);
    connect(m_immersiveWidget, &ImmersivePlayerWidget::prevRequested, m_playerBar, &PlayerBar::playPrev);
    connect(m_immersiveWidget, &ImmersivePlayerWidget::modeToggled, m_playerBar, &PlayerBar::togglePlayMode);
    connect(m_immersiveWidget, &ImmersivePlayerWidget::seekRequested, m_playerBar, &PlayerBar::seekTo);

    // ★ 系统级全屏歌词
    connect(m_fullLyric, &FullScreenLyricWidget::closed, this, [this]() { m_fullLyric->hideAnimated(); });
    connect(m_fullLyric, &FullScreenLyricWidget::playToggled, m_playerBar, &PlayerBar::togglePlay);
    connect(m_fullLyric, &FullScreenLyricWidget::nextRequested, m_playerBar, &PlayerBar::playNext);
    connect(m_fullLyric, &FullScreenLyricWidget::prevRequested, m_playerBar, &PlayerBar::playPrev);
    connect(m_fullLyric, &FullScreenLyricWidget::modeToggled, m_playerBar, &PlayerBar::togglePlayMode);
    connect(m_playerBar, &PlayerBar::progressUpdated, m_fullLyric, &FullScreenLyricWidget::updateProgress);
    connect(m_fullLyric, &FullScreenLyricWidget::seekRequested, m_playerBar, &PlayerBar::seekTo);
    connect(m_fullLyric, &FullScreenLyricWidget::showing, this, [this]() {
        m_playerBar->setVisibilitySuppressed(true);
        m_playerBar->hide();
    });
    connect(m_fullLyric, &FullScreenLyricWidget::hiding, this, [this]() {
        m_playerBar->setVisibilitySuppressed(false);
        m_playerBar->show();
    });

    // 全屏歌词切歌修复
    if (m_playerBar->controller()) {
        connect(m_playerBar->controller(), &PlayerController::songChanged,
                m_fullLyric, &FullScreenLyricWidget::loadSong);
    }
}

void MainWindow::registerHitTestVisible(QWidget* w)
{
    if (w && !m_hitTestVisible.contains(w))
        m_hitTestVisible.append(w);
}

void MainWindow::unregisterHitTestVisible(QWidget* w)
{
    if (w)  m_hitTestVisible.removeOne(w);
}

void MainWindow::setupUi()
{
    QPushButton* lyricBtn = nullptr;  // 延迟到 PlayerBar 创建后再连接
    // ★ 使用 SCGlassWidget 作为中央控件，确保 QSS background-color 生效
    SCGlassWidget* centralWidget = new SCGlassWidget(this);
    centralWidget->setObjectName("centralPanel");
    setCentralWidget(centralWidget);

    QVBoxLayout* outer = new QVBoxLayout(centralWidget);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // 导航栏
    SCGlassWidget* topBar = new SCGlassWidget;
    topBar->setObjectName("topBar");
    topBar->setFixedHeight(60);
    QHBoxLayout* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(20, 10, 20, 10);
    topLayout->setSpacing(6);

    // 品牌区：图标 + 标题
    QWidget* brandContainer = new QWidget;
    QHBoxLayout* brandLayout = new QHBoxLayout(brandContainer);
    brandLayout->setContentsMargins(0, 0, 0, 0);
    brandLayout->setSpacing(8);

    m_brandIcon = new QLabel;
    m_brandIcon->setObjectName("brandIcon");
    m_brandIcon->setFixedSize(28, 28);
    m_brandIcon->setScaledContents(true);
    QPixmap iconPixmap(m_appContext->themeManager()->appIconPath());
    m_brandIcon->setPixmap(iconPixmap);
    brandLayout->addWidget(m_brandIcon);

    QLabel* brandTitle = new QLabel("SonicCoveradio");
    brandTitle->setObjectName("brandTitle");
    brandLayout->addWidget(brandTitle);

    topLayout->addWidget(brandContainer);
    topLayout->addSpacing(20);

    auto makeNavBtn = [&](const QString& text, QPushButton*& btn) {
        btn = new QPushButton(text);
        btn->setObjectName("navBtn");
        btn->setFixedHeight(36);
        btn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // ★ 防止布局压缩到不可点击
        btn->setFocusPolicy(Qt::TabFocus);
        btn->setCursor(Qt::PointingHandCursor);
        topLayout->addWidget(btn);
    };

    makeNavBtn(QString::fromUtf8("首页"), m_navHome);
    registerHitTestVisible(m_navHome);
    makeNavBtn(QString::fromUtf8("搜索"), m_navSearch);
    registerHitTestVisible(m_navSearch);
    makeNavBtn(QString::fromUtf8("歌单"), m_navPlaylists);
    registerHitTestVisible(m_navPlaylists);
    makeNavBtn(QString::fromUtf8("喜欢"), m_navLikes);
    registerHitTestVisible(m_navLikes);
    makeNavBtn(QString::fromUtf8("历史"), m_navHistory);
    registerHitTestVisible(m_navHistory);
    makeNavBtn(QString::fromUtf8("本地"), m_navLocalMusic);
    registerHitTestVisible(m_navLocalMusic);
    makeNavBtn(QString::fromUtf8("设置"), m_navSettings);
    registerHitTestVisible(m_navSettings);

    topLayout->addStretch();

    // 歌词显示/隐藏按钮
    lyricBtn = new QPushButton;
    lyricBtn->setObjectName("iconBtn");
    lyricBtn->setFixedSize(32, 32);
    lyricBtn->setFocusPolicy(Qt::TabFocus);
    lyricBtn->setCursor(Qt::PointingHandCursor);
    lyricBtn->setIcon(IconHelper::musicNote());
    lyricBtn->setIconSize(QSize(20, 20));
    lyricBtn->setToolTip(QString::fromUtf8("显示/隐藏悬浮歌词"));
    topLayout->addWidget(lyricBtn);
    registerHitTestVisible(lyricBtn);

    m_themeBtn = new QPushButton;
    m_themeBtn->setObjectName("iconBtn");
    m_themeBtn->setFixedSize(32, 32);
    m_themeBtn->setFocusPolicy(Qt::TabFocus);
    m_themeBtn->setCursor(Qt::PointingHandCursor);
    m_themeBtn->setIcon(IconHelper::theme());
    m_themeBtn->setIconSize(QSize(20, 20));
    m_themeBtn->setToolTip(QString::fromUtf8("切换主题"));
    connect(m_themeBtn, &QPushButton::clicked, this, &MainWindow::toggleTheme);
    topLayout->addWidget(m_themeBtn);
    registerHitTestVisible(m_themeBtn);

    m_bindNeteaseBtn = new QPushButton(QString::fromUtf8("绑定网易云"));
    m_bindNeteaseBtn->setObjectName("navBtn");
    m_bindNeteaseBtn->setFixedHeight(36);
    m_bindNeteaseBtn->setFocusPolicy(Qt::TabFocus);
    m_bindNeteaseBtn->setCursor(Qt::PointingHandCursor);
    m_bindNeteaseBtn->setVisible(false);
    connect(m_bindNeteaseBtn, &QPushButton::clicked, this, [this]() { switchPage(Page::Login); });
    topLayout->addWidget(m_bindNeteaseBtn);
    registerHitTestVisible(m_bindNeteaseBtn);

    m_logoutBtn = new QPushButton(QString::fromUtf8("登出"));
    m_logoutBtn->setObjectName("navBtn");
    m_logoutBtn->setFixedHeight(36);
    m_logoutBtn->setFocusPolicy(Qt::TabFocus);
    connect(m_logoutBtn, &QPushButton::clicked, this, [this]() {
        LOG_DEBUG("[MainWindow]" << "logout clicked");
        if (m_syncCoord) m_syncCoord->stop();
        m_net->setToken("", "", 0);
        m_appContext->httpClient()->setToken("", "", 0);
        switchPage(Page::Login);
    });
    topLayout->addWidget(m_logoutBtn);
    registerHitTestVisible(m_logoutBtn);

    // 最小化窗口按钮
    QPushButton* minBtn = new QPushButton;
    minBtn->setObjectName("minBtn");
    minBtn->setFixedSize(32, 32);
    minBtn->setFocusPolicy(Qt::TabFocus);
    minBtn->setCursor(Qt::PointingHandCursor);
    minBtn->setIcon(IconHelper::minimize());
    minBtn->setIconSize(QSize(16, 16));
    minBtn->setToolTip(QString::fromUtf8("最小化窗口"));
    connect(minBtn, &QPushButton::clicked, this, &MainWindow::showMinimized);
    topLayout->addWidget(minBtn);
    registerHitTestVisible(minBtn);

    // 关闭窗口按钮
    QPushButton* closeBtn = new QPushButton;
    closeBtn->setObjectName("closeBtn");
    closeBtn->setFixedSize(32, 32);
    closeBtn->setFocusPolicy(Qt::TabFocus);
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setIcon(IconHelper::close());
    closeBtn->setIconSize(QSize(16, 16));
    closeBtn->setToolTip(QString::fromUtf8("关闭窗口"));
    connect(closeBtn, &QPushButton::clicked, this, &MainWindow::close);
    topLayout->addWidget(closeBtn);
    registerHitTestVisible(closeBtn);

    outer->addWidget(topBar);

    // 页面栈
    m_stack = new QStackedWidget;
    outer->addWidget(m_stack, 1);

    // ★ 创建所有页面，注入核心服务
    m_loginWidget = new LoginWidget(m_net, m_appContext->themeManager(),
                                    m_appContext->httpClient(), this);
    m_loginWidget->onNetworkReady();  // 网络线程已就绪（start() 同步等待）
    m_homeWidget = new HomeWidget(m_net, m_appContext->themeManager(),
                                   m_appContext->imageLoader(), this);
    m_searchWidget = new SearchWidget(m_appContext->searchService(), m_appContext->imageLoader(), this);
    m_playlistWidget = new PlaylistWidget(m_appContext->playlistService(), m_appContext->imageLoader(),
                                          m_appContext->themeManager(), this);
    m_playlistDetailWidget = new PlaylistDetailWidget(m_net, m_appContext->imageLoader(),
                                                     m_appContext->playerController(),
                                                     m_appContext->playlistService(),
                                                     m_appContext->likeService(),
                                                     m_appContext->themeManager(), this);
    m_historyWidget = new HistoryWidget(m_net, m_appContext->localCache(),
                                         m_appContext->imageLoader(), this);
    m_likesWidget = new LikesWidget(m_appContext->imageLoader(),
                                     m_appContext->likeService(), this);
    m_localMusicWidget = new LocalMusicWidget(m_net, m_appContext->localMusicScanner(), this);
    m_settingsWidget = new SettingsWidget(m_net, m_appContext->downloadManager(),
                                          m_appContext->syncClient(), this);
    connect(m_settingsWidget, &SettingsWidget::logoutRequested, this, [this]() {
        LOG_DEBUG("[MainWindow]" << "settings logout requested");
        if (m_syncCoord) m_syncCoord->stop();
        m_net->setToken("", "", 0);
        m_appContext->httpClient()->setToken("", "", 0);
        showLoginPage();
    });
    connect(m_settingsWidget, &SettingsWidget::neteaseBindRequested, this, [this]() {
        // 切换到登录页并定位到网易云绑定 Tab
        LOG_DEBUG("[MainWindow]" << "settings netease bind requested");
        showLoginPage();
        m_loginWidget->switchToNeteaseTab();
    });

    m_stack->addWidget(m_loginWidget);
    m_stack->addWidget(m_homeWidget);
    m_stack->addWidget(m_searchWidget);
    m_stack->addWidget(m_playlistWidget);
    m_stack->addWidget(m_playlistDetailWidget);
    m_stack->addWidget(m_historyWidget);
    m_stack->addWidget(m_likesWidget);
    m_stack->addWidget(m_localMusicWidget);
    m_stack->addWidget(m_settingsWidget);

    // 沉浸式播放器页面
    m_immersiveWidget = new ImmersivePlayerWidget(m_net, m_appContext->themeManager(),
                                                    m_appContext->imageLoader(), this);
    m_stack->addWidget(m_immersiveWidget);

    m_playerBar = new PlayerBar(m_appContext->playerController(),
                                 m_appContext->themeManager(),
                                 m_appContext->imageLoader(), this);
    connect(lyricBtn, &QPushButton::clicked, m_playerBar, &PlayerBar::toggleLyricOverlay);

    // ★ 延迟初始化音频引擎：QMediaPlayer/QAudioOutput 的 WMF 后端初始化在主线程上耗时不可控，
    // 推迟到事件循环启动后的首个空闲时刻执行，避免阻塞 show() 及首帧渲染导致的标题栏假死
    QTimer::singleShot(0, this, [this]() { m_playerBar->initEngine(); });

    SCGlassWidget* bottomWrap = new SCGlassWidget;
    QVBoxLayout* bl = new QVBoxLayout(bottomWrap);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->addWidget(m_playerBar);
    outer->addWidget(bottomWrap);

    // 导航绑定
    connect(m_navHome, &QPushButton::clicked, this, [this]() { switchPage(Page::Home); });
    connect(m_navSearch, &QPushButton::clicked, this, [this]() { switchPage(Page::Search); });
    connect(m_navPlaylists, &QPushButton::clicked, this, [this]() { switchPage(Page::Playlists); m_playlistWidget->loadPlaylists(); });
    connect(m_navLikes, &QPushButton::clicked, this, [this]() { switchPage(Page::Likes); m_likesWidget->loadLikes(); });
    connect(m_navHistory, &QPushButton::clicked, this, [this]() { switchPage(Page::History); m_historyWidget->loadHistory(); });
    connect(m_navLocalMusic, &QPushButton::clicked, this, [this]() { switchPage(Page::LocalMusic); m_localMusicWidget->refresh(); });
    connect(m_navSettings, &QPushButton::clicked, this, [this]() { switchPage(Page::Settings); });

    updateNavVisibility(false);
}

void MainWindow::switchPage(Page page)
{
    m_stack->setCurrentIndex(static_cast<int>(page));
    updateNavActive(page);
}

void MainWindow::showSearchPage()
{
    switchPage(Page::Home);
    updateNavVisibility(true);
    m_loginWidget->setVisible(false);
    m_homeWidget->refresh();
}

void MainWindow::showLoginPage()
{
    switchPage(Page::Login);
    updateNavVisibility(false);
}

void MainWindow::showPlaylistDetail(qint64 playlistId)
{
    // ★ 修复多弹窗 Bug：防重入保护
    //   即使上游信号重复触发，也只处理一次
    //   场景：同一歌单 ID 短时间内被多次 emit playlistClicked
    if (m_lastDetailPlaylistId == playlistId && m_lastDetailTimer.elapsed() < 500) {
        // 500ms 内同一歌单 ID 重复调用，忽略
        return;
    }
    m_lastDetailPlaylistId = playlistId;
    m_lastDetailTimer.start();

    m_playlistDetailWidget->loadPlaylist(playlistId);
    switchPage(Page::PlaylistDetail);
}

void MainWindow::playPlaylistContent(int playlistId)
{
    // ★ 获取歌单歌曲列表并整单播放（网易云式：点击歌单直接播放）
    NetRequest req = NetRequest::makeGet(m_adHocReqId++,
        QString("/playlist/%1").arg(playlistId), "playlist-content");
    req.timeoutMs = 10000;
    quint64 sentId = m_net->send(req);

    // ★ P1修复: 使用 shared_ptr 管理 QMetaObject::Connection，网络异常时自动释放
    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(m_net, &NetworkService::responseReceived, this,
        [this, conn, sentId](quint64 reqId, const NetResponse& resp) {
            if (reqId != sentId) return;
            QObject::disconnect(*conn);
            // conn 离开 lambda 作用域时 shared_ptr 自动释放

            if (!resp.isHttpOk()) return;

            QJsonArray tracks = resp.jsonData["tracks"].toArray();
            if (tracks.isEmpty()) return;

            m_playerBar->playPlaylist(tracks, 0);
        });
}

void MainWindow::toggleTheme()
{
    m_appContext->themeManager()->toggle();
}

void MainWindow::onThemeChanged(const QString& theme)
{
    m_theme = theme;

    // 更新品牌图标
    if (m_brandIcon) {
        QPixmap iconPixmap(m_appContext->themeManager()->appIconPath());
        m_brandIcon->setPixmap(iconPixmap);
    }

    // 更新窗口图标（任务栏图标跟随主题变化）
    setWindowIcon(QIcon(m_appContext->themeManager()->appIconPath()));

    // ★ P0: 主题按钮图标也跟随主题切换（深→月、浅→日）
    if (m_themeBtn) {
        m_themeBtn->setIcon(m_appContext->themeManager()->svgIcon(":/icons/theme.svg", QSize(20, 20)));
    }

    // 更新沉浸式播放器主题
    if (m_immersiveWidget) {
        m_immersiveWidget->applyTheme(theme);
    }

    // 更新全屏歌词主题
    if (m_fullLyric) {
        m_fullLyric->applyTheme(theme);
    }

    // 更新 DWM 深色模式
    HWND hwnd = reinterpret_cast<HWND>(winId());
    if (!hwnd || !::IsWindow(hwnd)) return;
    BOOL useDark = (m_theme == "dark");
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
}

void MainWindow::updateNavActive(Page page)
{
    auto setActive = [](QPushButton* btn, bool active) {
        btn->setProperty("active", active);
        if (auto* s = btn->style()) { s->unpolish(btn); s->polish(btn); }
    };
    // 沉浸式页面不激活任何导航按钮
    bool isImmersive = (page == Page::Immersive);
    setActive(m_navHome, !isImmersive && page == Page::Home);
    setActive(m_navSearch, !isImmersive && page == Page::Search);
    setActive(m_navPlaylists, !isImmersive && (page == Page::Playlists || page == Page::PlaylistDetail));
    setActive(m_navLikes, !isImmersive && page == Page::Likes);
    setActive(m_navHistory, !isImmersive && page == Page::History);
    setActive(m_navLocalMusic, !isImmersive && page == Page::LocalMusic);
    setActive(m_navSettings, !isImmersive && page == Page::Settings);
}

void MainWindow::updateNavVisibility(bool loggedIn)
{
    bool vis = loggedIn;
    m_navHome->setVisible(vis);
    m_navSearch->setVisible(vis);
    m_navPlaylists->setVisible(vis);
    m_navLikes->setVisible(vis);
    m_navHistory->setVisible(vis);
    m_navLocalMusic->setVisible(vis);
    m_navSettings->setVisible(vis);
    m_themeBtn->setVisible(vis);
    m_logoutBtn->setVisible(vis);
    m_bindNeteaseBtn->setVisible(vis);
}

void MainWindow::resizeEvent(QResizeEvent* e)
{
    QMainWindow::resizeEvent(e);
    if (m_enterOverlay) {
        m_enterOverlay->setGeometry(rect());
    }
}

void MainWindow::showEvent(QShowEvent* e)
{
    if (m_perf) m_perf->logFirstShow(m_perf->elapsedFromCtor());
    QMainWindow::showEvent(e);
}

void MainWindow::paintEvent(QPaintEvent* e)
{
    if (m_appContext && m_appContext->memoryMonitor())
        m_appContext->memoryMonitor()->onPaintEvent();
    if (m_perf) m_perf->startFrame();
    QMainWindow::paintEvent(e);
    if (m_perf) m_perf->endFrame();
    if (m_appContext && m_appContext->memoryMonitor())
        m_appContext->memoryMonitor()->onFrameEnd();
}

bool MainWindow::event(QEvent* e)
{
    if (e->type() == QEvent::LayoutRequest) {
        if (m_appContext && m_appContext->memoryMonitor())
            m_appContext->memoryMonitor()->onLayoutRequest();
    }
    if (m_perf) m_perf->countLayoutPolish(e->type());
    switch (e->type()) {
    case QEvent::Wheel: {
        // ★ Bug诊断：记录Wheel事件到达MainWindow层，用于排查滚轮失效
        static int wheelSeq = 0;
        wheelSeq++;
        if (wheelSeq <= 10 || wheelSeq % 100 == 0) {
            auto* we = static_cast<QWheelEvent*>(e);
            LOG_DEBUG("[MainWindow::event(Wheel)]" << "#" << wheelSeq
                      << "pos=" << we->position()
                      << "delta=" << we->angleDelta()
                      << "accepted=" << e->isAccepted());
        }
        break;
    }
    default:
        break;
    }
    return QMainWindow::event(e);
}

void MainWindow::closeEvent(QCloseEvent* e)
{
    m_playerBar->savePlayState();
    m_net->shutdown();
    QMainWindow::closeEvent(e);
}

#ifdef Q_OS_WIN
bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
{
    if (eventType != "windows_generic_MSG")
        return QMainWindow::nativeEvent(eventType, message, result);

    MSG* msg = static_cast<MSG*>(message);
    // ★ 关键：用 msg->hwnd，禁止调 winId()。
    // ★ winId() 会触发 createWinId() → CreateWindowEx → nativeEvent → winId() 递归死循环
    HWND hwnd = msg->hwnd;
    static constexpr int kResizeMargin = 5;    // 窗口边缘可拉缩区域 (px)
    static constexpr int kTitleBarHeight = 60; // 标题栏拖拽高度

    switch (msg->message) {
    case WM_NCCALCSIZE: {
        // FramelessWindowHint + DWM 圆角：移除标准非客户区，让 DWM 自动绘制圆角阴影
        if (msg->wParam == TRUE) {
            *result = 0;
            return true;
        }
        break;
    }
    case WM_NCHITTEST: {
        // ★ 工业级实现（参考 Qt FramelessHelper）：纯几何判断，不依赖 QApplication::widgetAt()。
        // widgetAt() 依赖 Qt widget 树/geometry/polish/backingstore 状态，这些在
        // WM_NCHITTEST 到达时（早于 WM_PAINT）可能尚未稳定，尤其首帧和 Layered Window 场景。
        POINT pt = { GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam) };
        RECT rc;
        GetWindowRect(hwnd, &rc);

        int x = pt.x - rc.left;
        int y = pt.y - rc.top;
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;

        // ★ 诊断：每100次WM_NCHITTEST打印一次当前状态（避免刷屏）
        static int hitTestSeq = 0;
        hitTestSeq++;
        bool shouldLog = (hitTestSeq <= 20 || hitTestSeq % 200 == 0);

        // ★ WM_NCHITTEST 命中优先级（从高到低）：
        //   1. 标题栏可交互控件  → HTCLIENT（按钮优先于拖动/拉伸）
        //   2. 四角              → HTTOPLEFT / HTTOPRIGHT / ...
        //   3. 标题栏空白         → HTCAPTION（拖动窗口）
        //   4. 四边              → HTTOP / HTRIGHT / ...
        //   5. 默认              → HTCLIENT

        // ★ 用 QCursor::pos() + mapFromGlobal 而非 msg->pt：
        //   在高 DPI 下 Windows msg-&gt;pt 与 Qt 的 widget 坐标系可能不一致，
        //   QCursor::pos() 返回的坐标与 QWidget::mapFromGlobal 完全对齐，
        //   直接走 Qt 自己的坐标体系，不依赖 nativeEvent 的 pt 参数做 DPI 换算。
        QPoint globalCursor = QCursor::pos();
        QPoint local = mapFromGlobal(globalCursor);
        QString hitWidget = "none";

        // 1. 标题栏可交互控件 → HTCLIENT
        // ★ 诊断：首次 hit-test 打印白名单（编译后只需看一次，后续可删）
        if (hitTestSeq == 1) {
            QString names;
            for (const auto& ptr : m_hitTestVisible) {
                if (!ptr) continue;
                QWidget* w = ptr;
                QRect r(w->mapTo(this, QPoint(0,0)), w->size());
                names += QString("%1(%2,%3 %4x%5) ").arg(w->objectName()).arg(r.x()).arg(r.y()).arg(r.width()).arg(r.height());
            }
            LOG_DEBUG("[WM_NCHITTEST] whitelist: " << names << "total=" << m_hitTestVisible.size());
        }
        for (const auto& qptr : m_hitTestVisible) {
            // ★ P1修复: QPointer 在 widget 销毁后自动 null，跳过失效条目
            if (!qptr || !qptr->isVisible())
                continue;
            const QRect widgetRect(qptr->mapTo(this, QPoint(0, 0)), qptr->size());
            if (widgetRect.contains(local)) {
                *result = HTCLIENT;
                QString hitName = qptr->objectName().isEmpty()
                    ? qptr->metaObject()->className()
                    : qptr->objectName();
                if (shouldLog) {
                    LOG_DEBUG("[WM_NCHITTEST]" << "#" << hitTestSeq
                              << "pos=(" << x << "," << y << ")"
                              << "hit=" << hitName
                              << "→ HTCLIENT");
                }
                return true;
            }
        }

        // 2. 四角
        if (x <= kResizeMargin && y <= kResizeMargin) { *result = HTTOPLEFT;     return true; }
        if (x >= w - kResizeMargin && y <= kResizeMargin) { *result = HTTOPRIGHT;    return true; }
        if (x <= kResizeMargin && y >= h - kResizeMargin) { *result = HTBOTTOMLEFT;  return true; }
        if (x >= w - kResizeMargin && y >= h - kResizeMargin) { *result = HTBOTTOMRIGHT; return true; }

        // 3. 标题栏空白区域（顶部 60px 内未命中任何控件）→ HTCAPTION
        if (y <= kTitleBarHeight) {
            *result = HTCAPTION;
            if (shouldLog) {
                LOG_DEBUG("[WM_NCHITTEST]" << "#" << hitTestSeq
                          << "pos=(" << x << "," << y << ")"
                          << "hit=none (titlebar)"
                          << "→ HTCAPTION");
            }
            return true;
        }

        // 4. 四边
        if (y <= kResizeMargin) { *result = HTTOP;         return true; }
        if (y >= h - kResizeMargin) { *result = HTBOTTOM;      return true; }
        if (x <= kResizeMargin) { *result = HTLEFT;        return true; }
        if (x >= w - kResizeMargin) { *result = HTRIGHT;       return true; }

        // 5. 默认 → HTCLIENT（内容区域，Windows 正常分发鼠标消息）
        if (shouldLog && y <= kTitleBarHeight + 20) {
            LOG_DEBUG("[WM_NCHITTEST]" << "#" << hitTestSeq
                      << "pos=(" << x << "," << y << ")"
                      << "hit=none"
                      << "hitTestVisibles=" << m_hitTestVisible.size()
                      << "→ default");
        }
        break;
    }
    case WM_SETTINGCHANGE: {
        // 系统浅色/深色模式切换时同步 DWM 暗色标题栏
        if (msg->wParam == 0 && lstrcmpW(reinterpret_cast<LPCWSTR>(msg->lParam), L"ImmersiveColorSet") == 0) {
            BOOL useDark = (m_theme == "dark");
            DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
        }
        break;
    }
    case WM_ACTIVATE: {
        // 窗口激活/失活时确保 DWM 暗色模式同步
        BOOL useDark = (m_theme == "dark");
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));
        break;
    }
    }

    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif

void MainWindow::toggleLyricOverlay()
{
    // 统一由 PlayerBar 管理持久状态与显隐
    if (m_playerBar) m_playerBar->toggleLyricOverlay();
}

// ★ 登录后「正在进入…」overlay
//    使用 StartupCoordinator（Ready Gate 模式）+ 优先级加载：
//      首屏数据（HomeWidget 三条请求）→ 立即发起
//      Profile / Bind → 延迟 500ms（二级数据，首页不需要）
void MainWindow::showEnteringOverlay()
{
    // ★ Bug防护：防止重复创建overlay（loginSuccess可能被多次emit）
    if (m_enterOverlay) {
        LOG_INFO("[MainWindow::showEnteringOverlay] overlay already exists, skipping duplicate");
        return;
    }
    // ★ 防重入：loginSuccess → entering 流程仅执行一次（登出后 switchPage(Login) 不重置）
    if (m_enteringDone) {
        LOG_INFO("[MainWindow::showEnteringOverlay] entering already completed, skipping");
        return;
    }

    // 1. 切到 Home 页面 + 导航可见 + 隐藏登录
    switchPage(Page::Home);
    updateNavVisibility(true);
    m_loginWidget->setVisible(false);

    // 2. 全屏半透明 overlay（★ P0: 颜色令牌化，不再硬编码）
    m_enterOverlay = new QWidget(this);
    m_enterOverlay->setObjectName("enterOverlay");
    m_enterOverlay->setGeometry(rect());
    m_enterOverlay->raise();
    m_enterOverlay->show();

    QVBoxLayout* lo = new QVBoxLayout(m_enterOverlay);
    lo->setAlignment(Qt::AlignCenter);
    lo->setSpacing(20);

    QLabel* iconLbl = new QLabel;
    iconLbl->setPixmap(IconHelper::musicNote().pixmap(48, 48));
    iconLbl->setAlignment(Qt::AlignCenter);
    lo->addWidget(iconLbl);

    QLabel* textLbl = new QLabel(QString::fromUtf8("正在进入 SonicCoveradio…"));
    textLbl->setObjectName("enterText");
    textLbl->setAlignment(Qt::AlignCenter);
    lo->addWidget(textLbl);

    // 3. ★ StartupCoordinator：注册门控 + 最小展示 1.5s
    m_startupCoord = new StartupCoordinator(this);
    m_startupCoord->registerGates("home");
    m_startupCoord->setMinDisplayMs(1500);

    connect(m_startupCoord, &StartupCoordinator::allReady,
            this, &MainWindow::finishEntering);

    // 4. ★ 优先级 P0：首屏数据（历史/歌单/推荐），HomeWidget 完成后发 dataReady
    //   存储连接句柄，finishEntering() 时断开避免 entering 完成后的空操作调用
    m_dataReadyConn = connect(m_homeWidget, &HomeWidget::dataReady, this, [this]() {
        if (m_startupCoord) m_startupCoord->signalReady("home");
    });

    m_homeWidget->refresh();

    // 5. ★ 优先级 P1：Profile/Bind 延迟 500ms，不阻塞首屏
    QTimer::singleShot(500, this, [this]() {
        m_settingsWidget->refreshAccount();
    });

    // 6. 启动最小展示计时器
    m_startupCoord->startMinDisplayTimer();
}

void MainWindow::finishEntering()
{
    if (!m_enterOverlay) return;

    LOG_INFO("[MainWindow::finishEntering] removing overlay, entering complete");

    // ★ 断开 dataReady 连接，防止 entering 完成后重复调用 signalReady
    disconnect(m_dataReadyConn);

    // ★ Bug修复：隐藏overlay前先设置TransparentForMouseEvents，防止deleteLater延迟期间仍拦截事件
    m_enterOverlay->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    m_enterOverlay->hide();

    // 清理 coordinator
    if (m_startupCoord) {
        m_startupCoord->deleteLater();
        m_startupCoord = nullptr;
    }

    m_enterOverlay->deleteLater();
    m_enterOverlay = nullptr;

    // ★ 标记 entering 已完成，防止后续 loginSuccess 重复触发
    m_enteringDone = true;

    // ====== ★ P0: 跨端同步启动（委托给 SyncCoordinator） ======
    if (m_syncCoord) m_syncCoord->start();
}

void MainWindow::setupFrostedGlass()
{
    setAttribute(Qt::WA_TranslucentBackground, true);

    HWND hwnd = reinterpret_cast<HWND>(winId());

    // ★ 防御：winId() 后若 CreateWindowEx 失败，HWND 可能无效
    if (!hwnd || !::IsWindow(hwnd)) {
        qWarning() << "[MainWindow] setupFrostedGlass: invalid HWND, skipping DWM attributes";
        return;
    }

    DWM_SYSTEMBACKDROP_TYPE backdrop = DWMSBT_MAINWINDOW;
    HRESULT hr = DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
    if (FAILED(hr))
        qWarning() << "[MainWindow] DwmSetWindowAttribute(DWMWA_SYSTEMBACKDROP_TYPE) failed:" << hr;

    BOOL useDark = (m_theme == "dark");
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &useDark, sizeof(useDark));

    int cornerPreference = DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPreference, sizeof(cornerPreference));
}
