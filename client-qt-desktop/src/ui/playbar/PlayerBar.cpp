#include "PlayerBar.h"
#include "LyricOverlay.h"
#include "application/PlayerController.h"
#include "core/audio/AudioEngine.h"
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "utils/Logger.hpp"
#include "service/sync/SyncClient.h"
#include "ui/sync/ContinuePlaybackDialog.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QJsonObject>
#include <QUrl>
#include <QPixmap>
#include <QStyle>
#include <QMenu>
#include <QGuiApplication>
#include <QIcon>
#include <QSlider>
#include <QSettings>
#include <algorithm>

PlayerBar::PlayerBar(PlayerController* controller, ThemeManager* themeManager,
                       ImageLoader* imageLoader, QWidget* parent)
    : SCGlassWidget(parent)
    , m_controller(controller)
    , m_themeManager(themeManager)
    , m_imageLoader(imageLoader)
    , m_playlistMenu(new PlaylistMenu(imageLoader, themeManager, this))
{
    // ★ AudioEngine 不在此处初始化 QMediaPlayer（WMF 后端可能阻塞主线程数百毫秒），
    // 由 MainWindow 在事件循环启动后通过 QTimer::singleShot(0) → initEngine() 延迟完成

    setupUi();

    // ★ 读取用户持久化的歌词显隐状态（默认 false：不自动显示）
    QSettings settings("SonicCoveradio", "Player");
    m_lyricVisible = settings.value("lyricOverlayVisible", false).toBool();
    // ★ 延迟应用：构造期 widget 尚未 attached to screen，style() 可能不稳定
    QTimer::singleShot(0, this, [this]() { applyLyricVisibility(false); });

    connect(m_controller, &PlayerController::songChanged,
            this, &PlayerBar::onSongChanged);
    connect(m_controller, &PlayerController::playbackStateChanged,
            this, &PlayerBar::onPlaybackStateChanged);
    connect(m_controller, &PlayerController::progressUpdated,
            this, &PlayerBar::onProgressUpdated);
    connect(m_controller, &PlayerController::modeChanged,
            this, &PlayerBar::onModeChanged);
    connect(m_controller, &PlayerController::lyricReady,
            this, &PlayerBar::onLyricReady);
    connect(m_controller, &PlayerController::statusMessageChanged,
            this, &PlayerBar::onStatusMessage);
    connect(m_controller, &PlayerController::queueChanged,
            this, &PlayerBar::onQueueChanged);

    connect(m_playlistMenu, &PlaylistMenu::trackSelected,
            this, &PlayerBar::onPlaylistTrackSelected);
    connect(m_playlistMenu, &PlaylistMenu::clearQueue,
            m_controller, &PlayerController::clearQueue);
    connect(m_playlistMenu, &PlaylistMenu::removeTrack,
            m_controller, &PlayerController::removeTrack);

    connect(m_themeManager, &ThemeManager::themeChanged,
            this, &PlayerBar::updateIcons);

    setVisible(false);
}

PlayerBar::~PlayerBar()
{
    // ★ P0修复: m_progressTip 是无父 QLabel（独立 ToolTip 窗口），
    //   Qt 父子所有权树不会自动清理它，必须显式 delete
    delete m_progressTip;
    m_progressTip = nullptr;
}

void PlayerBar::updateIcons()
{
    const QColor iconColor = m_themeManager->token("text");
    const bool playing = m_controller ? m_controller->isPlaying() : false;
    const int mode = m_controller ? m_controller->playMode() : 0;

    m_prevBtn->setIcon(m_themeManager->svgIcon(":/icons/prev.svg", QSize(18, 18), iconColor));
    m_nextBtn->setIcon(m_themeManager->svgIcon(":/icons/next.svg", QSize(18, 18), iconColor));
    m_playlistBtn->setIcon(m_themeManager->svgIcon(":/icons/playlist.svg", QSize(16, 16), iconColor));
    m_lyricBtn->setIcon(m_themeManager->svgIcon(":/icons/lyric.svg", QSize(16, 16), iconColor));
    if (m_volBtn) {
        m_volBtn->setIcon(m_themeManager->svgIcon(":/icons/volume.svg", QSize(16, 16), iconColor));
    }

    if (!m_currentCover.isNull()) {
        m_cover->setIcon(QIcon(m_currentCover));
        m_cover->setIconSize(QSize(48, 48));
    } else {
        m_cover->setIcon(m_themeManager->svgIcon(":/icons/music-note.svg", QSize(20, 20), iconColor));
        m_cover->setIconSize(QSize(20, 20));
    }

    m_playBtn->setIcon(m_themeManager->svgIcon(playing ? ":/icons/pause.svg" : ":/icons/play.svg", QSize(24, 24), iconColor));

    updateModeBtn(mode);
}

void PlayerBar::initEngine()
{
    if (auto* engine = m_controller->audioEngine()) {
        engine->initialize();
    }
}

void PlayerBar::setupUi()
{
    setObjectName("playerBar");
    setFixedHeight(84);

    QHBoxLayout* layout = new QHBoxLayout(this);
    layout->setContentsMargins(24, 14, 24, 14);
    layout->setSpacing(20);

    setupCoverArea(layout);
    setupInfoSection(layout);
    setupProgressBar(layout);
    setupTransportControls(layout);
    setupAdvancedControls(layout);
    setupVolumeControl(layout);

    // P1: 进度条 hover 时间浮窗（独立 tooltip 窗口，不占用布局）
    m_progressTip = new QLabel(nullptr);
    m_progressTip->setObjectName("progressTooltip");
    m_progressTip->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
    m_progressTip->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_progressTip->setAlignment(Qt::AlignCenter);
    m_progressTip->hide();
}

void PlayerBar::setupCoverArea(QHBoxLayout* layout)
{
    m_cover = new QPushButton;
    m_cover->setObjectName("coverBtn");
    m_cover->setFixedSize(52, 52);
    m_cover->setFlat(true);
    m_cover->setFocusPolicy(Qt::TabFocus);
    m_cover->setCursor(Qt::PointingHandCursor);
    m_cover->setToolTip(QString::fromUtf8("点击查看全屏歌词"));
    m_cover->setIcon(m_themeManager->svgIcon(":/icons/music-note.svg", QSize(20, 20), m_themeManager->token("text")));
    m_cover->setIconSize(QSize(20, 20));
    connect(m_cover, &QPushButton::clicked, this, [this]() {
        LOG_DEBUG("[PlayerBar]" << "cover clicked");
        emit fullLyricRequested(m_currentSong);
    });
    layout->addWidget(m_cover);
}

void PlayerBar::setupInfoSection(QHBoxLayout* layout)
{
    QWidget* infoContainer = new QWidget;
    infoContainer->setCursor(Qt::PointingHandCursor);
    infoContainer->setMouseTracking(true);
    QVBoxLayout* info = new QVBoxLayout(infoContainer);
    info->setContentsMargins(0, 0, 0, 0);
    info->setSpacing(3);
    m_nameLabel = new QLabel;
    m_nameLabel->setObjectName("songName");
    m_nameLabel->setText(QString::fromUtf8("未在播放"));
    m_nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    info->addWidget(m_nameLabel);
    m_artistLabel = new QLabel;
    m_artistLabel->setObjectName("songArtist");
    m_artistLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    info->addWidget(m_artistLabel);
    infoContainer->installEventFilter(this);
    infoContainer->setProperty("openLyricZone", true);
    layout->addWidget(infoContainer);
}

void PlayerBar::setupProgressBar(QHBoxLayout* layout)
{
    m_progress = new QSlider(Qt::Horizontal);
    m_progress->setObjectName("progressBar");
    m_progress->setRange(0, 1000);
    m_progress->setMinimumWidth(200);
    m_progress->setMaximumWidth(600);
    m_progress->setMaximumHeight(30);
    m_progress->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_progress->installEventFilter(this);
    connect(m_progress, &QSlider::sliderPressed, this, [this]() { m_sliderPressed = true; });
    connect(m_progress, &QSlider::sliderReleased, this, [this]() {
        m_sliderPressed = false;
        m_controller->seekTo(m_progress->value() / 1000.0);
    });
    layout->addWidget(m_progress);
}

void PlayerBar::setupTransportControls(QHBoxLayout* layout)
{
    auto makeCtrlBtn = [this](const QString& obj, const char* iconPath, const QSize& iconSize,
                               const QSize& btnSize, const QString& tip) {
        auto* btn = new QPushButton;
        btn->setObjectName(obj);
        btn->setFocusPolicy(Qt::TabFocus);
        btn->setIcon(m_themeManager->svgIcon(iconPath, iconSize, m_themeManager->token("text")));
        btn->setIconSize(iconSize);
        btn->setFixedSize(btnSize);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(tip);
        return btn;
    };

    m_prevBtn = makeCtrlBtn("ctrlBtn", ":/icons/prev.svg", QSize(18, 18), QSize(40, 40), QString::fromUtf8("上一首"));
    connect(m_prevBtn, &QPushButton::clicked, this, [this]() { LOG_DEBUG("[PlayerBar]" << "prevBtn clicked"); playPrev(); });
    layout->addWidget(m_prevBtn);

    m_playBtn = new QPushButton;
    m_playBtn->setObjectName("playBtn");
    m_playBtn->setFixedSize(52, 52);
    m_playBtn->setFocusPolicy(Qt::TabFocus);
    m_playBtn->setCursor(Qt::PointingHandCursor);
    m_playBtn->setIcon(m_themeManager->svgIcon(":/icons/play.svg", QSize(24, 24), m_themeManager->token("text")));
    m_playBtn->setIconSize(QSize(24, 24));
    connect(m_playBtn, &QPushButton::clicked, this, [this]() { LOG_DEBUG("[PlayerBar]" << "playBtn clicked"); togglePlay(); });
    layout->addWidget(m_playBtn);

    m_nextBtn = makeCtrlBtn("ctrlBtn", ":/icons/next.svg", QSize(18, 18), QSize(40, 40), QString::fromUtf8("下一首"));
    connect(m_nextBtn, &QPushButton::clicked, this, [this]() { LOG_DEBUG("[PlayerBar]" << "nextBtn clicked"); playNext(); });
    layout->addWidget(m_nextBtn);

    m_playlistBtn = new QPushButton;
    m_playlistBtn->setObjectName("ctrlBtn");
    m_playlistBtn->setFocusPolicy(Qt::TabFocus);
    m_playlistBtn->setIcon(m_themeManager->svgIcon(":/icons/playlist.svg", QSize(16, 16), m_themeManager->token("text")));
    m_playlistBtn->setIconSize(QSize(16, 16));
    m_playlistBtn->setFixedSize(40, 40);
    m_playlistBtn->setCursor(Qt::PointingHandCursor);
    m_playlistBtn->setToolTip(QString::fromUtf8("播放列表"));
    connect(m_playlistBtn, &QPushButton::clicked, this, [this]() {
        m_playlistMenu->setTracks(m_currentQueue, m_currentQueueIndex);
        QPoint btnPos = m_playlistBtn->mapToGlobal(QPoint(0, 0));
        constexpr int menuW = 320, menuH = 360;
        int x = btnPos.x() + m_playlistBtn->width() - menuW;
        int y = btnPos.y() - menuH - 4;
        QRect screenRect = QGuiApplication::primaryScreen()->availableGeometry();
        x = (std::max)(screenRect.left(), (std::min)(x, screenRect.right() - menuW));
        y = (std::max)(screenRect.top(), y);
        m_playlistMenu->exec(QPoint(x, y));
    });
    layout->addWidget(m_playlistBtn);
}

void PlayerBar::setupAdvancedControls(QHBoxLayout* layout)
{
    // 倍速按钮
    m_speedBtn = new QPushButton;
    m_speedBtn->setObjectName("ctrlBtn");
    m_speedBtn->setText("1x");
    m_speedBtn->setFixedSize(40, 40);
    m_speedBtn->setFlat(true);
    m_speedBtn->setFocusPolicy(Qt::TabFocus);
    m_speedBtn->setCursor(Qt::PointingHandCursor);
    m_speedBtn->setToolTip(QString::fromUtf8("播放速度"));
    QMenu* speedMenu = new QMenu(this);
    speedMenu->setObjectName("modeMenu");
    static const double kSpeeds[] = { 0.5, 0.75, 1.0, 1.25, 1.5, 2.0 };
    for (double s : kSpeeds) {
        QAction* a = speedMenu->addAction(s == 1.0 ? QString("1.0x \u6B63\u5E38") : QString::number(s, 'g', 2) + "x");
        connect(a, &QAction::triggered, this, [this, s]() { setSpeed(s); });
    }
    m_speedBtn->setMenu(speedMenu);
    layout->addWidget(m_speedBtn);

    // AB Repeat
    m_abBtn = new QPushButton;
    m_abBtn->setObjectName("ctrlBtn");
    m_abBtn->setIcon(m_themeManager->svgIcon(":/icons/repeat.svg", QSize(16, 16), m_themeManager->token("text")));
    m_abBtn->setIconSize(QSize(16, 16));
    m_abBtn->setFixedSize(40, 40);
    m_abBtn->setFlat(true);
    m_abBtn->setFocusPolicy(Qt::TabFocus);
    m_abBtn->setCursor(Qt::PointingHandCursor);
    m_abBtn->setToolTip(QString::fromUtf8("AB \u5FAA\u73AF\u64AD\u653E"));
    connect(m_abBtn, &QPushButton::clicked, this, &PlayerBar::toggleABRepeat);
    layout->addWidget(m_abBtn);

    // 播放模式
    m_modeBtn = new QPushButton;
    m_modeBtn->setObjectName("modeBtn");
    m_modeBtn->setFocusPolicy(Qt::TabFocus);
    m_modeBtn->setIcon(m_themeManager->svgIcon(":/icons/repeat.svg", QSize(16, 16), m_themeManager->token("text")));
    m_modeBtn->setIconSize(QSize(16, 16));
    m_modeBtn->setFixedSize(40, 40);
    m_modeBtn->setCursor(Qt::PointingHandCursor);
    m_modeBtn->setToolTip(QString::fromUtf8("顺序播放"));
    QMenu* modeMenu = new QMenu(this);
    modeMenu->setObjectName("modeMenu");
    auto addModeItem = [modeMenu, this](const QString& label, const char* icon, int data) {
        QAction* a = modeMenu->addAction(label);
        a->setIcon(QIcon(icon));
        a->setData(data);
    };
    addModeItem(QString::fromUtf8("顺序播放"), ":/icons/repeat.svg",   0);
    addModeItem(QString::fromUtf8("单曲循环"), ":/icons/repeat-1.svg", 1);
    addModeItem(QString::fromUtf8("随机播放"), ":/icons/shuffle.svg", 2);
    connect(modeMenu, &QMenu::triggered, this, [this](QAction* a) {
        int mode = a->data().toInt();
        if (mode >= 0 && mode <= 2) {
            while (m_controller->playMode() != mode)
                m_controller->togglePlayMode();
        }
    });
    m_modeBtn->setMenu(modeMenu);
    layout->addWidget(m_modeBtn);

    // 歌词
    m_lyricBtn = new QPushButton;
    m_lyricBtn->setObjectName("ctrlBtn");
    m_lyricBtn->setFocusPolicy(Qt::TabFocus);
    m_lyricBtn->setIcon(m_themeManager->svgIcon(":/icons/lyric.svg", QSize(16, 16), m_themeManager->token("text")));
    m_lyricBtn->setIconSize(QSize(16, 16));
    m_lyricBtn->setFixedSize(40, 40);
    m_lyricBtn->setCursor(Qt::PointingHandCursor);
    m_lyricBtn->setToolTip(QString::fromUtf8("歌词"));
    connect(m_lyricBtn, &QPushButton::clicked, this, &PlayerBar::toggleLyricOverlay);
    layout->addWidget(m_lyricBtn);
}

void PlayerBar::setupVolumeControl(QHBoxLayout* layout)
{
    QWidget* volWidget = new QWidget;
    QHBoxLayout* volLayout = new QHBoxLayout(volWidget);
    volLayout->setContentsMargins(0, 0, 0, 0);
    volLayout->setSpacing(6);

    auto* volBtn = new QPushButton;
    m_volBtn = volBtn;
    volBtn->setObjectName("ctrlBtn");
    volBtn->setFocusPolicy(Qt::TabFocus);
    volBtn->setIcon(m_themeManager->svgIcon(":/icons/volume.svg", QSize(16, 16), m_themeManager->token("text")));
    volBtn->setIconSize(QSize(16, 16));
    volBtn->setFixedSize(40, 40);
    volBtn->setCursor(Qt::PointingHandCursor);
    volBtn->setToolTip(QString::fromUtf8("音量"));
    volLayout->addWidget(volBtn);

    m_volumeSlider = new QSlider(Qt::Horizontal);
    m_volumeSlider->setObjectName("volumeBar");
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(70);
    m_volumeSlider->setFixedWidth(100);
    connect(m_volumeSlider, &QSlider::valueChanged, this, [this](int val) {
        if (m_controller && m_controller->audioEngine())
            m_controller->audioEngine()->setVolume(val / 100.0);
    });
    volLayout->addWidget(m_volumeSlider);
    layout->addWidget(volWidget);
}

void PlayerBar::setLyricOverlay(LyricOverlay* overlay)
{
    m_lyricOverlay = overlay;
    applyLyricVisibility(false);  // 同步 overlay 到持久状态，不重复保存
}

void PlayerBar::applyLyricVisibility(bool save)
{
    if (m_lyricBtn) {
        m_lyricBtn->setProperty("active", m_lyricVisible);
        if (auto* s = m_lyricBtn->style()) {
            s->unpolish(m_lyricBtn);
            s->polish(m_lyricBtn);
        }
    }
    if (m_lyricOverlay) {
        m_lyricOverlay->setVisible(m_lyricVisible);
    }
    if (save) {
        QSettings settings("SonicCoveradio", "Player");
        settings.setValue("lyricOverlayVisible", m_lyricVisible);
    }
}

void PlayerBar::toggleLyricOverlay()
{
    if (!m_lyricOverlay) return;
    m_lyricVisible = !m_lyricVisible;
    applyLyricVisibility(true);  // 切换并保存
}

void PlayerBar::volumeUp()
{
    if (!m_volumeSlider) return;
    int v = (std::min)(100, m_volumeSlider->value() + 5);
    m_volumeSlider->setValue(v);
    // valueChanged 会驱动 AudioEngine
}

void PlayerBar::volumeDown()
{
    if (!m_volumeSlider) return;
    int v = (std::max)(0, m_volumeSlider->value() - 5);
    m_volumeSlider->setValue(v);
}

void PlayerBar::toggleMute()
{
    if (!m_volumeSlider || !m_controller || !m_controller->audioEngine()) return;
    if (m_isMuted) {
        m_volumeSlider->setValue(m_lastVolume > 0 ? m_lastVolume : 70);
        m_isMuted = false;
    } else {
        m_lastVolume = m_volumeSlider->value();
        m_volumeSlider->setValue(0);
        m_isMuted = true;
    }
}

void PlayerBar::playSong(const QJsonObject& song)    { m_controller->playSong(song); }
void PlayerBar::playPlaylist(const QJsonArray& t, int i) { m_controller->playPlaylist(t, i); }
void PlayerBar::togglePlay()                         { m_controller->togglePlay(); }
void PlayerBar::playNext()                           { m_controller->playNext(); }
void PlayerBar::playPrev()                           { m_controller->playPrev(); }
void PlayerBar::seekTo(double f)                     { m_controller->seekTo(f); }
void PlayerBar::togglePlayMode()                     { m_controller->togglePlayMode(); }
bool PlayerBar::resumeLastPlay()                     { return m_controller->resumeLastPlay(); }
bool PlayerBar::resumeLastPlaySilent()               { return m_controller->resumeLastPlaySilent(); }
void PlayerBar::savePlayState()                      { m_controller->savePlayState(); }

// P1: 进度条 hover 时间浮窗（MM:SS）
void PlayerBar::updateProgressTooltip(const QPoint& pos)
{
    if (!m_progressTip || m_currentDuration <= 0.0 || !m_progress) return;
    int w = m_progress->width();
    if (w <= 0) return;

    double fraction = std::clamp(pos.x() / static_cast<double>(w), 0.0, 1.0);
    double t = fraction * m_currentDuration;
    int minutes = static_cast<int>(t) / 60;
    int seconds = static_cast<int>(t) % 60;
    m_progressTip->setText(QString("%1:%2").arg(minutes).arg(seconds, 2, 10, QChar('0')));
    m_progressTip->adjustSize();

    QPoint globalPos = m_progress->mapToGlobal(QPoint(0, 0));
    int x = globalPos.x() + static_cast<int>(fraction * w) - m_progressTip->width() / 2;
    int y = globalPos.y() - m_progressTip->height() - 6;
    m_progressTip->move(x, y);
    m_progressTip->show();
}

void PlayerBar::setVisibilitySuppressed(bool suppressed)
{
    m_visibilitySuppressed = suppressed;
}

QString PlayerBar::elideText(QLabel* lbl, const QString& text) const
{
    QFontMetrics fm(lbl->font());
    int maxW = lbl->maximumWidth() - 8; // 留一点边距
    if (maxW <= 0) maxW = 200;
    return fm.elidedText(text, Qt::ElideRight, maxW);
}

void PlayerBar::onSongChanged(const QJsonObject& song)
{
    // ★ 当外部（全屏歌词）接管可见性时，不自动显示播放栏，避免在独立顶层窗口下重复出现
    if (!m_visibilitySuppressed) {
        setVisible(true);
    }
    m_currentSong = song;
    m_currentName = song["name"].toString(QString::fromUtf8("未知"));
    m_statusSuffix.clear();

    // ★ 防止歌名/歌手过长导致布局被挤压重叠：超长时自动省略
    m_nameLabel->setMaximumWidth(220);
    m_artistLabel->setMaximumWidth(220);
    m_nameLabel->setText(elideText(m_nameLabel, m_currentName));
    m_artistLabel->setText(elideText(m_artistLabel, song["artist"].toString(QString::fromUtf8("未知歌手"))));

    QString coverUrl = song["cover"].toString();
    if (!coverUrl.isEmpty()) {
        loadCover(coverUrl);
    } else {
        m_currentCover = QPixmap();
        const QColor iconColor = m_themeManager->token("text");
        m_cover->setIcon(m_themeManager->svgIcon(":/icons/music-note.svg", QSize(20, 20), iconColor));
        m_cover->setIconSize(QSize(20, 20));
    }
}

void PlayerBar::onPlaybackStateChanged(bool playing)
{
    const QColor iconColor = m_themeManager->token("text");
    m_playBtn->setIcon(m_themeManager->svgIcon(playing ? ":/icons/pause.svg" : ":/icons/play.svg", QSize(24, 24), iconColor));
    // ★ 歌词显隐采用持久状态：不随播放自动弹出，尊重用户选择
    if (m_lyricOverlay && m_lyricOverlay->isVisible() != m_lyricVisible) {
        m_lyricOverlay->setVisible(m_lyricVisible);
    }
}

void PlayerBar::onProgressUpdated(double cur, double dur, bool playing)
{
    m_currentDuration = dur;
    if (!m_sliderPressed && dur > 0)
        m_progress->setValue(static_cast<int>((cur / dur) * 1000));
    if (m_lyricOverlay && m_lyricOverlay->isVisible())
        m_lyricOverlay->setCurrentTime(cur);

    // P2: AB Repeat 检测
    if (m_abPointA >= 0 && dur > 0) {
        if (m_abPointB < 0 && cur > m_abPointA + 0.5) {
            m_abPointB = dur; m_abActive = true;
            m_abBtn->setProperty("active", true);
            if (auto* s = m_abBtn->style()) { s->unpolish(m_abBtn); s->polish(m_abBtn); }
        }
        if (m_abActive && m_abPointB > 0 && cur >= m_abPointB - 0.3)
            seekTo(m_abPointA / dur);
    }

    emit progressUpdated(cur, dur, playing);
}

void PlayerBar::onModeChanged(int mode)              { updateModeBtn(mode); }
void PlayerBar::onLyricReady(const QString& lrc)     { if (m_lyricOverlay) m_lyricOverlay->setLyric(lrc); }
void PlayerBar::onStatusMessage(const QString& s)    { m_statusSuffix = s; m_nameLabel->setText(m_currentName + s); }

void PlayerBar::onQueueChanged(const QJsonArray& tracks, int index)
{
    m_currentQueue = tracks;
    m_currentQueueIndex = index;
}

void PlayerBar::onPlaylistTrackSelected(int index)
{
    if (index >= 0 && index < m_currentQueue.size()) {
        m_controller->playSong(m_currentQueue[index].toObject());
    }
}

void PlayerBar::loadCover(const QString& url)
{
    m_imageLoader->loadCover(url, [this](const QPixmap& pix) {
        if (!pix.isNull()) {
            m_currentCover = pix;
            m_cover->setIcon(QIcon(pix));
            m_cover->setIconSize(QSize(48, 48));
        }
    }, 48);
}

void PlayerBar::updateModeBtn(int mode)
{
    bool active = (mode == 1 || mode == 2);
    m_modeBtn->setProperty("active", active);
    const QColor iconColor = m_themeManager->token("text");
    switch (mode) {
        case 0: m_modeBtn->setIcon(m_themeManager->svgIcon(":/icons/repeat.svg", QSize(16, 16), iconColor)); m_modeBtn->setToolTip(QString::fromUtf8("顺序播放")); break;
        case 1: m_modeBtn->setIcon(m_themeManager->svgIcon(":/icons/repeat-1.svg", QSize(16, 16), iconColor)); m_modeBtn->setToolTip(QString::fromUtf8("单曲循环")); break;
        case 2: m_modeBtn->setIcon(m_themeManager->svgIcon(":/icons/shuffle.svg", QSize(16, 16), iconColor)); m_modeBtn->setToolTip(QString::fromUtf8("随机播放")); break;
    }
    if (auto* s = m_modeBtn->style()) { s->unpolish(m_modeBtn); s->polish(m_modeBtn); }
}

bool PlayerBar::eventFilter(QObject* obj, QEvent* ev)
{
    // P1: 进度条 hover 时间浮窗
    if (obj == m_progress && ev->type() == QEvent::MouseMove) {
        auto* me = static_cast<QMouseEvent*>(ev);
        updateProgressTooltip(me->pos());
        return false;
    }
    if (obj == m_progress && ev->type() == QEvent::Leave) {
        if (m_progressTip) m_progressTip->hide();
        return false;
    }

    if ((ev->type() == QEvent::MouseButtonPress || ev->type() == QEvent::MouseButtonDblClick)) {
        QObject* cur = obj;
        while (cur) {
            if (cur->property("openLyricZone").toBool()) {
                LOG_DEBUG("[PlayerBar]" << "info-zone clicked");
                emit fullLyricRequested(m_currentSong);
                return true;
            }
            cur = cur->parent();
        }
    }
    return SCGlassWidget::eventFilter(obj, ev);
}

// ========== P2: 播放速度控制 ==========
void PlayerBar::setSpeed(double rate)
{
    if (m_controller && m_controller->audioEngine())
        m_controller->audioEngine()->setPlaybackRate(rate);
    m_speedBtn->setText(rate == 1.0 ? "1x" : QString::number(rate, 'g', 2) + "x");
    m_speedBtn->setProperty("active", rate != 1.0);
    if (auto* s = m_speedBtn->style()) { s->unpolish(m_speedBtn); s->polish(m_speedBtn); }
}

// ========== P2: AB Repeat ==========
void PlayerBar::toggleABRepeat()
{
    if (!m_abActive) {
        // 首次点击：设置 A 点
        if (m_abPointA < 0) {
            m_abPointA = m_progress->value() / 1000.0;
            m_abBtn->setProperty("active", true);
            if (auto* s = m_abBtn->style()) { s->unpolish(m_abBtn); s->polish(m_abBtn); }
        }
    } else {
        // B 点已设置：取消 AB
        m_abActive = false;
        m_abPointA = -1;
        m_abPointB = -1;
        m_abBtn->setProperty("active", false);
        if (auto* s = m_abBtn->style()) { s->unpolish(m_abBtn); s->polish(m_abBtn); }
    }
}

void PlayerBar::setSyncClient(SyncClient* syncClient)
{
    m_syncClient = syncClient;
    if (m_syncClient) {
        connect(m_syncClient, &SyncClient::resumeAvailable,
                this, &PlayerBar::onResumeAvailable);
    }
}

void PlayerBar::onResumeAvailable(const QJsonObject& state)
{
    if (m_resumeDialog) {
        delete m_resumeDialog;
        m_resumeDialog = nullptr;
    }

    m_pendingResumeState = state;
    m_resumeDialog = new ContinuePlaybackDialog(state, this);
    connect(m_resumeDialog, &ContinuePlaybackDialog::continueRequested,
            this, &PlayerBar::onContinuePlaybackRequested);
    connect(m_resumeDialog, &ContinuePlaybackDialog::skipRequested,
            this, &PlayerBar::onSkipPlaybackRequested);

    m_resumeDialog->setAttribute(Qt::WA_DeleteOnClose);
    m_resumeDialog->exec();
}

void PlayerBar::onContinuePlaybackRequested()
{
    if (m_pendingResumeState.isEmpty()) return;

    QJsonObject song;
    song["musicId"] = m_pendingResumeState["musicId"];
    song["name"] = m_pendingResumeState["name"];
    song["artist"] = m_pendingResumeState["artist"];
    song["cover"] = m_pendingResumeState["coverUrl"];
    song["duration"] = m_pendingResumeState["durationMs"].toDouble() / 1000.0;

    playSong(song);

    qint64 posMs = m_pendingResumeState["positionMs"].toInt(0);
    m_controller->seekTo(posMs / 1000.0);

    m_pendingResumeState = QJsonObject();
}

void PlayerBar::onSkipPlaybackRequested()
{
    m_pendingResumeState = QJsonObject();
}
