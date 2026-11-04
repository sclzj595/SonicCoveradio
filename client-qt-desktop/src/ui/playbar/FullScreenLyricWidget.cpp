#include "FullScreenLyricWidget.h"
#include "LyricCanvas.h"
#include "core/network/NetworkService.h"
#include "core/theme/ThemeManager.h"
#include "core/image/ImageLoader.h"
#include "service/analytics/PlaybackStatsService.h"
#include "ui/widgets/SCVinylWidget.h"
#include "utils/IconHelper.h"
#include "utils/ColorExtractor.h"

#include <QGuiApplication>
#include <QScreen>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QPainter>
#include <QKeyEvent>
#include <QTimer>
#include <QGraphicsDropShadowEffect>
#include <QMap>
#include <QJsonDocument>
#include <QResizeEvent>
#include <QDateTime>
#include <QtMath>
#include <QDebug>
#include <memory>
#include <algorithm>

// ========== 设计令牌（与 Vue 端 tokens.scss.json 对齐） ==========
static constexpr double kVinylRPM           = 33.0;  // ★ Vue 端 ~67.5rpm, Qt 端调整为 33rpm（视觉等效）
static constexpr double kVinylAccelSpeed    = 0.05;
static constexpr double kVinylBreathPeriod  = 6000.0;  // ms
static constexpr double kVinylBreathScale   = 0.01;
static constexpr int    kControlsHideMs     = 2000;
static constexpr int    kControlsFadeInMs   = 300;
static constexpr int    kControlsFadeOutMs  = 500;
static constexpr int    kSlideAnimMs        = 300;
static constexpr int    kVinylFrameMs       = 33;   // ★ 30fps: 1000/30≈33.3ms, 视觉效果无感知差异
static constexpr double kProximityRadius    = 120.0;
static constexpr double kLyricBreathPeriod  = 3000.0;

FullScreenLyricWidget::FullScreenLyricWidget(NetworkService* net, ThemeManager* themeManager,
                                               ImageLoader* imageLoader, PlaybackStatsService* statsService,
                                               QWidget* parent)
    : SCGlassWidget(parent)
    , m_net(net)
    , m_themeManager(themeManager)
    , m_imageLoader(imageLoader)
    , m_statsService(statsService)
{
    setObjectName("fullScreenLyric");
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    installEventFilter(this);

    setupUi();

    // 滑入/滑出动画
    m_slideAnim = new QPropertyAnimation(this, "slideOffset", this);
    m_slideAnim->setDuration(kSlideAnimMs);
    m_slideAnim->setEasingCurve(QEasingCurve::OutCubic);

    // 控制栏淡入淡出
    m_ctrlBarOpacityAnim = new QPropertyAnimation(this, "ctrlBarOpacity", this);
    m_ctrlBarOpacityAnim->setDuration(kControlsFadeOutMs);
    m_ctrlBarOpacityAnim->setEasingCurve(QEasingCurve::InOutCubic);

    // ★ P0: 黑胶惯性旋转（QTimer 33ms ≈ 30fps）
    m_vinylTimer = new QTimer(this);
    m_vinylTimer->setInterval(kVinylFrameMs);
    connect(m_vinylTimer, &QTimer::timeout, this, &FullScreenLyricWidget::updateVinylAnimation);

    // ★ P0: 控制栏自动隐藏
    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(kControlsHideMs);
    connect(m_hideTimer, &QTimer::timeout, this, [this]() { fadeControls(false); });

    // ★ LyricCanvas 接管歌词渲染，呼吸动画/模糊效果由 LyricCanvas 内部管理
}

FullScreenLyricWidget::~FullScreenLyricWidget()
{
    // ★ P0修复：清理无父对象顶层窗口（QLabel* m_progressTip 为独立 ToolTip 窗口，
    // Qt 父-子所有权树不会自动清理它）
    delete m_progressTip;
    m_progressTip = nullptr;
}

void FullScreenLyricWidget::setupUi()
{
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    setupTopBar(root);
    setupMainArea(root);
    setupControlBar(root);
    setupRecommendPanel(root);
}

void FullScreenLyricWidget::setupTopBar(QVBoxLayout* root)
{
    QHBoxLayout* topRow = new QHBoxLayout();
    topRow->setContentsMargins(24, 16, 24, 8);

    m_closeBtn = new QPushButton;
    m_closeBtn->setObjectName("lyricCloseBtn");
    m_closeBtn->setIcon(IconHelper::arrowLeft());
    m_closeBtn->setIconSize(QSize(24, 24));
    m_closeBtn->setFixedSize(36, 36);
    m_closeBtn->setFlat(true);
    m_closeBtn->setFocusPolicy(Qt::TabFocus);
    m_closeBtn->setCursor(Qt::PointingHandCursor);
    connect(m_closeBtn, &QPushButton::clicked, this, [this]() { emit closed(); });
    topRow->addWidget(m_closeBtn);

    QVBoxLayout* metaInfo = new QVBoxLayout;
    metaInfo->setSpacing(2);
    m_title = new QLabel(QString::fromUtf8("未知歌曲"));
    m_title->setObjectName("lyricTitle");
    m_title->setFont(QFont("Microsoft YaHei UI", 18, QFont::Bold));
    metaInfo->addWidget(m_title);

    m_artist = new QLabel(QString::fromUtf8("未知歌手"));
    m_artist->setObjectName("lyricArtist");
    metaInfo->addWidget(m_artist);
    topRow->addLayout(metaInfo, 1);

    root->addLayout(topRow);
}

void FullScreenLyricWidget::setupMainArea(QVBoxLayout* root)
{
    QHBoxLayout* mainArea = new QHBoxLayout();
    mainArea->setContentsMargins(40, 20, 40, 20);
    mainArea->setSpacing(40);

    // 黑胶封面
    QWidget* vinylWrap = new QWidget;
    vinylWrap->setFixedSize(280, 280);
    QVBoxLayout* vvl = new QVBoxLayout(vinylWrap);
    vvl->setContentsMargins(0, 0, 0, 0);
    vvl->setAlignment(Qt::AlignCenter);

    m_coverLabel = new QLabel;
    m_coverLabel->setObjectName("vinylCover");
    m_coverLabel->setFixedSize(200, 200);
    m_coverLabel->setAlignment(Qt::AlignCenter);
    vvl->addWidget(m_coverLabel, 0, Qt::AlignCenter);

    // 封面过渡层
    m_coverOverlayLabel = new QLabel(vinylWrap);
    m_coverOverlayLabel->setObjectName("vinylCoverOverlay");
    m_coverOverlayLabel->setFixedSize(200, 200);
    m_coverOverlayLabel->setAlignment(Qt::AlignCenter);
    m_coverOverlayLabel->setVisible(false);

    mainArea->addWidget(vinylWrap);

    // 歌词画布
    m_lyricCanvas = new LyricCanvas(m_themeManager);
    m_lyricCanvas->setObjectName("lyricCanvas");
    connect(m_lyricCanvas, &LyricCanvas::seekRequested, this, [this](double timeSec) {
        emit seekRequested(timeSec / 1000.0);
    });
    mainArea->addWidget(m_lyricCanvas, 1);

    root->addLayout(mainArea, 1);
}

void FullScreenLyricWidget::setupControlBar(QVBoxLayout* root)
{
    m_ctrlBar = new QWidget;
    m_ctrlBar->setObjectName("lrcCtrlBar");
    m_ctrlBar->setGraphicsEffect(new QGraphicsOpacityEffect(m_ctrlBar));

    QVBoxLayout* ctrlLayout = new QVBoxLayout(m_ctrlBar);
    ctrlLayout->setContentsMargins(32, 12, 32, 16);
    ctrlLayout->setSpacing(8);

    // 进度条
    m_progressSlider = new QSlider(Qt::Horizontal);
    m_progressSlider->setObjectName("lyricProgressBar");
    m_progressSlider->setRange(0, 1000);
    m_progressSlider->setValue(0);
    m_progressSlider->setCursor(Qt::PointingHandCursor);
    m_progressSlider->installEventFilter(this);
    connect(m_progressSlider, &QSlider::sliderMoved, this, [this](int pos) {
        emit seekRequested(pos / 1000.0);
    });
    ctrlLayout->addWidget(m_progressSlider);

    // tooltip
    m_progressTip = new QLabel(nullptr);
    m_progressTip->setObjectName("progressTooltip");
    m_progressTip->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
    m_progressTip->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_progressTip->setAlignment(Qt::AlignCenter);
    m_progressTip->hide();

    // 按钮行
    QHBoxLayout* btnRow = new QHBoxLayout();
    btnRow->setSpacing(20);
    btnRow->addStretch();

    m_favBtn = new QPushButton;
    m_favBtn->setObjectName("lyricFavBtn");
    m_favBtn->setIcon(IconHelper::heart());
    m_favBtn->setIconSize(QSize(24, 24));
    m_favBtn->setFixedSize(40, 40);
    m_favBtn->setFlat(true);
    m_favBtn->setFocusPolicy(Qt::TabFocus);
    m_favBtn->setCursor(Qt::PointingHandCursor);
    connect(m_favBtn, &QPushButton::clicked, this, [this]() {
        m_statsService->recordSongLiked(
            m_currentSong["musicId"].toVariant().toLongLong(), true);
        emit favoriteRequested(m_currentSong);
    });
    btnRow->addWidget(m_favBtn);

    auto makeBtn = [this](const QString& obj, const QIcon& icon, QSize iconSz, QSize btnSz,
                          auto signal) {
        auto* btn = new QPushButton;
        btn->setObjectName(obj);
        btn->setIcon(icon);
        btn->setIconSize(iconSz);
        btn->setFixedSize(btnSz);
        btn->setFlat(true);
        btn->setFocusPolicy(Qt::TabFocus);
        btn->setCursor(Qt::PointingHandCursor);
        connect(btn, &QPushButton::clicked, this, signal);
        return btn;
    };

    m_prevBtn = makeBtn("lyricCtrlBtn", IconHelper::prev(), QSize(24, 24), QSize(40, 40),
                        &FullScreenLyricWidget::prevRequested);
    btnRow->addWidget(m_prevBtn);

    m_playBtn = makeBtn("lyricPlayBtn", IconHelper::play(), QSize(32, 32), QSize(52, 52),
                        &FullScreenLyricWidget::playToggled);
    btnRow->addWidget(m_playBtn);

    m_nextBtn = makeBtn("lyricCtrlBtn", IconHelper::next(), QSize(24, 24), QSize(40, 40),
                        &FullScreenLyricWidget::nextRequested);
    btnRow->addWidget(m_nextBtn);

    m_modeBtn = makeBtn("lyricCtrlBtn", IconHelper::repeat(), QSize(24, 24), QSize(40, 40),
                        &FullScreenLyricWidget::modeToggled);
    btnRow->addWidget(m_modeBtn);

    btnRow->addStretch();
    ctrlLayout->addLayout(btnRow);
    root->addWidget(m_ctrlBar);

    // 接近交互按钮列表
    m_proximityButtons = { m_favBtn, m_prevBtn, m_playBtn, m_nextBtn, m_modeBtn };
    for (auto* btn : m_proximityButtons) {
        if (btn) btn->setProperty("baseSize", btn->size());
    }
}

void FullScreenLyricWidget::setupRecommendPanel(QVBoxLayout* root)
{
    m_recommendPanel = new QWidget(this);
    m_recommendPanel->setObjectName("recommendPanel");
    m_recommendPanel->setVisible(false);
    QVBoxLayout* recLayout = new QVBoxLayout(m_recommendPanel);
    recLayout->setContentsMargins(40, 12, 40, 12);
    recLayout->setSpacing(4);
    QLabel* recTitle = new QLabel(QString::fromUtf8("相关推荐"));
    recTitle->setObjectName("recommendTitle");
    recLayout->addWidget(recTitle);
    root->addWidget(m_recommendPanel);
}

// ========== 滑入/滑出动画 ==========
void FullScreenLyricWidget::showAnimated()
{
    emit showing();
    // ★ windowFlags / attributes 已在构造函数设置，重复 setWindowFlags 会触发
    // ★ native window 重建，是 0xC000041D 的高概率原因（40%）
    show();

    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen) setGeometry(screen->geometry());

    setSlideOffset(1.0);
    m_slideAnim->setStartValue(1.0);
    m_slideAnim->setEndValue(0.0);
    m_slideAnim->start();

    m_hideTimer->start();
    raise();
    activateWindow();
}

void FullScreenLyricWidget::hideAnimated()
{
    emit hiding();
    m_slideAnim->setStartValue(m_slideOffset);
    m_slideAnim->setEndValue(1.0);
    m_slideAnim->start();

    QTimer::singleShot(kSlideAnimMs, this, [this]() { hide(); });
}

void FullScreenLyricWidget::setSlideOffset(double v)
{
    m_slideOffset = v;
    // 垂移效果（屏幕高度 × offset）
    if (auto* s = QGuiApplication::primaryScreen())
        move(0, static_cast<int>(s->geometry().height() * v));
    update();
}

// ========== 控制栏自动隐藏（P0） ==========
void FullScreenLyricWidget::fadeControls(bool show)
{
    if (show == m_ctrlBarVisible) return;
    m_ctrlBarVisible = show;

    m_ctrlBarOpacityAnim->stop();
    m_ctrlBarOpacityAnim->setDuration(show ? kControlsFadeInMs : kControlsFadeOutMs);
    m_ctrlBarOpacityAnim->setStartValue(m_ctrlBarOpacity);
    m_ctrlBarOpacityAnim->setEndValue(show ? 1.0 : 0.0);
    m_ctrlBarOpacityAnim->start();
}

void FullScreenLyricWidget::setCtrlBarOpacity(double v)
{
    m_ctrlBarOpacity = v;
    if (auto* eff = qobject_cast<QGraphicsOpacityEffect*>(m_ctrlBar->graphicsEffect()))
        eff->setOpacity(v);
}

// ========== 黑胶惯性旋转（P0） ==========
void FullScreenLyricWidget::updateVinylAnimation()
{
    // 惯性模拟：当前速度平滑趋向目标速度
    m_currentVinylSpeed += (m_targetVinylSpeed - m_currentVinylSpeed) * kVinylAccelSpeed;
    double degPerFrame = (m_currentVinylSpeed / 60.0) * 360.0 / 60.0;
    m_vinylAngle += degPerFrame;
    if (m_vinylAngle >= 360.0) m_vinylAngle -= 360.0;

    // 呼吸效果（P0）
    m_vinylBreathPhase += m_vinylBreathSpeed;
    double breathScale = 1.0 + qSin(m_vinylBreathPhase) * kVinylBreathScale;
    double scale = breathScale;

    QTransform t;
    t.rotate(m_vinylAngle);
    t.scale(scale, scale);

    if (m_coverPix.isNull()) {
        QPixmap px(m_coverLabel->size());
        QColor bg = m_themeManager ? m_themeManager->token("bg.elevated") : QColor(168, 85, 247);
        if (!bg.isValid()) bg = QColor(168, 85, 247);
        px.fill(bg);
        m_coverPix = px;
    }

    QPixmap rotated(m_coverPix.size());
    rotated.fill(Qt::transparent);
    QPainter p(&rotated);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.setRenderHint(QPainter::Antialiasing);
    QPointF center = QPointF(m_coverPix.width() / 2.0, m_coverPix.height() / 2.0);
    p.translate(center);
    p.setTransform(t, false);
    p.translate(-center);
    p.drawPixmap(0, 0, m_coverPix);
    p.end();

    m_coverLabel->setPixmap(rotated);

    // 停止条件：速度接近零且目标速度为0
    if (m_currentVinylSpeed < 0.02 && m_targetVinylSpeed < 0.01) {
        m_vinylTimer->stop();
    }
}

// ========== 接近交互（P1） ==========
void FullScreenLyricWidget::updateButtonProximity(const QPoint& mousePos)
{
    for (auto* btn : m_proximityButtons) {
        if (!btn) continue;
        QRect r = btn->geometry();
        QPoint center = btn->parentWidget() ? btn->parentWidget()->mapTo(this, r.center()) : r.center();
        double dx = mousePos.x() - center.x();
        double dy = mousePos.y() - center.y();
        double dist = qSqrt(dx * dx + dy * dy);
        double weight = (std::max)(0.0, 1.0 - dist / kProximityRadius);
        double s = 1.0 + weight * 0.1;

        // Scale: 基于固定原始尺寸，不随当前尺寸递归放大
        QSize base = btn->property("baseSize").toSize();
        if (base.isValid()) {
            btn->setFixedSize(static_cast<int>(base.width() * s),
                              static_cast<int>(base.height() * s));
        }

        // Shadow: 0→10px 模糊，紫色半透明，仅在高 weight 时显示
        auto* shadow = qobject_cast<QGraphicsDropShadowEffect*>(btn->graphicsEffect());
        if (weight > 0.01) {
            if (!shadow) {
                shadow = new QGraphicsDropShadowEffect(btn);
                btn->setGraphicsEffect(shadow);
            }
            shadow->setOffset(0, 0);
            shadow->setBlurRadius(weight * 10.0);
            QColor shadowColor = m_themeManager->token("primary");
            if (!shadowColor.isValid()) shadowColor = QColor(168, 85, 247);
            shadowColor.setAlpha(static_cast<int>(weight * 80));
            shadow->setColor(shadowColor);
        } else if (shadow) {
            btn->setGraphicsEffect(nullptr);
        }
    }
}

void FullScreenLyricWidget::resetButtonProximity()
{
    for (auto* btn : m_proximityButtons) {
        if (!btn) continue;
        QSize base = btn->property("baseSize").toSize();
        if (base.isValid()) btn->setFixedSize(base);
        btn->setGraphicsEffect(nullptr);
    }
}

// P1: 进度条 hover 时间浮窗（MM:SS）
void FullScreenLyricWidget::updateProgressTooltip(const QPoint& pos)
{
    if (!m_progressTip || m_currentDuration <= 0.0 || !m_progressSlider) return;
    int w = m_progressSlider->width();
    if (w <= 0) return;

    double fraction = std::clamp(pos.x() / static_cast<double>(w), 0.0, 1.0);
    double t = fraction * m_currentDuration;
    int minutes = static_cast<int>(t) / 60;
    int seconds = static_cast<int>(t) % 60;
    m_progressTip->setText(QString("%1:%2").arg(minutes).arg(seconds, 2, 10, QChar('0')));
    m_progressTip->adjustSize();

    QPoint globalPos = m_progressSlider->mapToGlobal(QPoint(0, 0));
    int x = globalPos.x() + static_cast<int>(fraction * w) - m_progressTip->width() / 2;
    int y = globalPos.y() - m_progressTip->height() - 6;
    m_progressTip->move(x, y);
    m_progressTip->show();
}

// ========== 事件处理 ==========
bool FullScreenLyricWidget::eventFilter(QObject* obj, QEvent* e)
{
    if (obj == m_progressSlider && e->type() == QEvent::MouseMove) {
        auto* me = static_cast<QMouseEvent*>(e);
        updateProgressTooltip(me->pos());
        return false;
    }
    if (obj == m_progressSlider && e->type() == QEvent::Leave) {
        if (m_progressTip) m_progressTip->hide();
        return false;
    }
    if (e->type() == QEvent::MouseMove) {
        auto* me = static_cast<QMouseEvent*>(e);
        // 重置隐藏计时器
        m_hideTimer->start();
        if (!m_ctrlBarVisible) fadeControls(true);
        // 接近交互
        updateButtonProximity(me->pos());
    }
    if (e->type() == QEvent::Leave) {
        resetButtonProximity();
    }
    if (e->type() == QEvent::MouseButtonPress) {
        // 背景点击关闭（点非按钮区域）
        auto* me = static_cast<QMouseEvent*>(e);
        QWidget* child = childAt(me->pos());
        if (!child || child == this) emit closed();
    }
    return SCGlassWidget::eventFilter(obj, e);
}

void FullScreenLyricWidget::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Escape) {
        emit closed();
        return;
    }
    if (e->key() == Qt::Key_Space) {
        emit playToggled();
        return;
    }
    SCGlassWidget::keyPressEvent(e);
}

void FullScreenLyricWidget::paintEvent(QPaintEvent* e)
{
    SCGlassWidget::paintEvent(e);
}

// ========== 歌曲加载 ==========
void FullScreenLyricWidget::loadSong(const QJsonObject& song)
{
    // ★ 保存旧封面用于过渡动画
    m_coverOldPix = m_coverPix;

    m_currentSong = song;
    m_lines.clear();
    m_currentLine = -1;

    m_title->setText(song["name"].toString(QString::fromUtf8("未知歌曲")));
    m_artist->setText(song["artist"].toString(QString::fromUtf8("未知歌手")));

    // 加载封面（异步）
    QString coverUrl = song["cover"].toString();
    if (!coverUrl.isEmpty()) {
        m_coverPix = QPixmap();
        m_imageLoader->loadCover(coverUrl, [this](const QPixmap& px) {
            if (!px.isNull()) {
                m_coverPix = px.scaled(200, 200, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                // ★ Iter1: 封面加载完成后触发过渡动画 + 背景渐变
                startCoverTransition();
                // ★ P1: Vue 端背景渐变 300ms 延迟过渡，Qt 端对齐
                QTimer::singleShot(300, this, [this]() {
                    applyBackgroundGradient(ColorExtractor::extract(m_coverPix));
                });
            }
        }, 200);
    }

    // 异步拉取歌词
    qint64 musicId = song["musicId"].toVariant().toLongLong();
    if (musicId > 0) fetchLyric(musicId);

    refreshLyricLines();
}

void FullScreenLyricWidget::setLyric(const QString& lrc, const QString& trans)
{
    m_lines = LyricParser::parseLrcWithTranslation(lrc, trans);
    refreshLyricLines();
}

void FullScreenLyricWidget::fetchLyric(qint64 musicId)
{
    if (!m_net || musicId <= 0) return;
    NetRequest req = NetRequest::makeGet(0,
        QString("/music/lyric/%1").arg(musicId), "lyric");
    quint64 rid = m_net->send(req);

    // ★ P0修复：使用 shared_ptr 替代裸指针 new，信号未触发时自动释放
    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(m_net, &NetworkService::responseReceived, this,
        [this, rid, conn](quint64 reqId, const NetResponse& resp) {
            if (reqId != rid) return;
            QObject::disconnect(*conn);
            // conn 离开 lambda 作用域时 shared_ptr 自动释放

            if (resp.isHttpOk()) {
                QString lrc;
                QString trans;
                QJsonValue lrcVal = resp.jsonData["lrc"];
                if (lrcVal.isString()) {
                    lrc = lrcVal.toString();
                } else if (lrcVal.isObject()) {
                    QJsonObject lrcObj = lrcVal.toObject();
                    lrc = lrcObj["lyric"].toString();
                }
                if (lrc.isEmpty()) lrc = resp.jsonData["lyric"].toString();

                QJsonValue tlyricVal = resp.jsonData["tlyric"];
                if (tlyricVal.isString()) {
                    trans = tlyricVal.toString();
                } else if (tlyricVal.isObject()) {
                    QJsonObject tlyricObj = tlyricVal.toObject();
                    trans = tlyricObj["lyric"].toString();
                }
                if (trans.isEmpty()) trans = resp.jsonData["trans"].toString();

                if (!lrc.isEmpty()) setLyric(lrc, trans);
            }
        });
}

// ========== 歌词渲染（委托给 LyricCanvas） ==========
void FullScreenLyricWidget::refreshLyricLines()
{
    if (!m_lyricCanvas) return;
    m_lyricCanvas->setLyricLines(m_lines);
    m_lyricCanvas->setCurrentLine(m_currentLine);
}

// ========== 进度更新 ==========
void FullScreenLyricWidget::updateProgress(double currentTime, double duration, bool isPlaying)
{
    // 进度条
    m_currentDuration = duration;
    if (duration > 0) {
        int val = static_cast<int>((currentTime / duration) * 1000.0);
        m_progressSlider->blockSignals(true);
        m_progressSlider->setValue(std::clamp(val, 0, 1000));
        m_progressSlider->blockSignals(false);
    }

    // 播放状态变化
    if (isPlaying != m_isPlaying) {
        m_isPlaying = isPlaying;
        m_playBtn->setIcon(isPlaying ? IconHelper::pause() : IconHelper::play());

        // 黑胶旋转
        m_targetVinylSpeed = isPlaying ? kVinylRPM : 0.0;
        if (isPlaying && !m_vinylTimer->isActive())
            m_vinylTimer->start();
        if (!isPlaying && m_currentVinylSpeed < 0.02)
            m_vinylTimer->stop();

        // ★ LyricCanvas 呼吸动画（内部管理，仅需通知播放状态）
        if (m_lyricCanvas)
            m_lyricCanvas->setPlaying(isPlaying);
    }

    // 歌词定位（委托给 LyricCanvas 内部处理换行 + 高亮切换）
    int newLine = LyricParser::findCurrentIndex(m_lines, currentTime);
    if (newLine != m_currentLine && newLine >= 0 && newLine < m_lines.size()) {
        m_currentLine = newLine;
        if (m_lyricCanvas)
            m_lyricCanvas->setCurrentLine(newLine);
    }

    // P2: 歌曲即将结束 → 显示相关推荐
    if (duration > 0 && (duration - currentTime) < 5.0 && !m_recommendPanel->isVisible() && !m_queue.isEmpty()) {
        showRecommendations();
    }
}

// ========== P2: 相关推荐 ==========
void FullScreenLyricWidget::setQueue(const QJsonArray& queue, int currentIndex)
{
    m_queue = queue;
    m_queueIndex = currentIndex;
}

void FullScreenLyricWidget::showRecommendations()
{
    // ★ P0修复：清理旧推荐面板所有子 widget（含 recRow 本身）
    QLayout* layout = m_recommendPanel->layout();
    QLayoutItem* child;
    while ((child = layout->takeAt(0)) != nullptr) {
        if (child->widget()) {
            child->widget()->deleteLater();
        }
        delete child;
    }

    // 重新添加标题（在清理时被移除）
    QLabel* recTitle = new QLabel(QString::fromUtf8("相关推荐"));
    recTitle->setObjectName("recommendTitle");
    layout->addWidget(recTitle);

    // 取当前歌曲后 3-5 首
    QWidget* recRow = new QWidget;
    QHBoxLayout* recLayout = new QHBoxLayout(recRow);
    recLayout->setContentsMargins(0, 4, 0, 0);
    recLayout->setSpacing(8);

    int shown = 0;
    for (int i = m_queueIndex + 1; i < m_queue.size() && shown < 5; ++i) {
        QJsonObject s = m_queue[i].toObject();
        if (s.isEmpty()) continue;

        QPushButton* chip = new QPushButton(s["name"].toString().left(12));
        chip->setObjectName("recommendChip");
        chip->setCursor(Qt::PointingHandCursor);
        int idx = i;
        connect(chip, &QPushButton::clicked, this, [this, idx]() {
            emit nextRequested();
            m_recommendPanel->setVisible(false);
            Q_UNUSED(idx);
        });
        recLayout->addWidget(chip);
        shown++;
    }
    recLayout->addStretch();
    layout->addWidget(recRow);
    m_recommendPanel->setVisible(true);
}

QColor FullScreenLyricWidget::extractDominantColor(const QPixmap& px)
{
    return ColorExtractor::extract(px);  // ★ 委托给共享工具类
}

void FullScreenLyricWidget::applyBackgroundGradient(const QColor& dominant)
{
    m_bgColor = dominant;
    setStyleSheet(QString("FullScreenLyricWidget { %1 }").arg(ColorExtractor::gradientStyle(dominant)));
}

// ========== P0: 封面过渡动画（Blur→FadeOut→FadeIn→Unblur, 总600ms） ==========
void FullScreenLyricWidget::startCoverTransition()
{
    if (m_coverTransitionAnim) {
        m_coverTransitionAnim->stop();
        m_coverTransitionAnim = nullptr;
    }
    if (m_coverOverlayLabel) {
        m_coverOverlayLabel->setGraphicsEffect(nullptr);
    }

    if (!m_coverOldPix.isNull() && m_coverOverlayLabel) {
        QPixmap scaled = m_coverOldPix.scaled(200, 200, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        m_coverOverlayLabel->setPixmap(scaled);
        m_coverOverlayLabel->setVisible(true);

        // Phase 1: Blur (100ms) — 旧封面逐渐模糊
        auto* blurEff = new QGraphicsBlurEffect(m_coverOverlayLabel);
        blurEff->setBlurRadius(0);
        blurEff->setBlurHints(QGraphicsBlurEffect::QualityHint);
        m_coverOverlayLabel->setGraphicsEffect(blurEff);

        auto* blurAnim = new QPropertyAnimation(blurEff, "blurRadius", this);
        blurAnim->setDuration(100);
        blurAnim->setStartValue(0);
        blurAnim->setEndValue(10);
        blurAnim->setEasingCurve(QEasingCurve::OutCubic);
        m_coverTransitionAnim = blurAnim;  // 追踪当前动画

        // Phase 2: FadeOut (200ms) — 旧封面淡出，露出新封面
        connect(blurAnim, &QPropertyAnimation::finished, this, [this]() {
            m_coverTransitionAnim = nullptr;  // 第一阶段动画结束

            // setGraphicsEffect 会自动删除旧 effect（blurEff）
            auto* opacityEff = new QGraphicsOpacityEffect(m_coverOverlayLabel);
            opacityEff->setOpacity(1.0);
            m_coverOverlayLabel->setGraphicsEffect(opacityEff);

            auto* fadeAnim = new QPropertyAnimation(opacityEff, "opacity", this);
            fadeAnim->setDuration(200);
            fadeAnim->setStartValue(1.0);
            fadeAnim->setEndValue(0.0);
            fadeAnim->setEasingCurve(QEasingCurve::OutCubic);
            m_coverTransitionAnim = fadeAnim;  // 追踪第二阶段动画

            connect(fadeAnim, &QPropertyAnimation::finished, this, [this]() {
                m_coverTransitionAnim = nullptr;  // 第二阶段动画结束
                m_coverOverlayLabel->setVisible(false);
                m_coverOverlayLabel->setGraphicsEffect(nullptr);  // 自动删除 opacityEff
                m_coverOldPix = QPixmap();
            });
            fadeAnim->start(QAbstractAnimation::DeleteWhenStopped);
        });
        blurAnim->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void FullScreenLyricWidget::applyTheme(const QString& theme)
{
    Q_UNUSED(theme)
    // ★ SCGlassWidget#fullScreenLyric 的背景由 QSS 文件管理（主题切换时自动加载对应 QSS）
    //   不再通过 C++ setStyleSheet 覆盖，避免与 QSS 中定义的其他属性冲突。
    if (m_lyricCanvas)
        m_lyricCanvas->applyTheme();
}
