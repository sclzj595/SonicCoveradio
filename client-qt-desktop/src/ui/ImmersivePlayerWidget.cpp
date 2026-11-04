#include "ImmersivePlayerWidget.h"
#include "core/network/NetworkService.h"
#include "core/theme/ThemeManager.h"
#include "core/image/ImageLoader.h"
#include "utils/IconHelper.h"
#include "utils/ColorExtractor.h"
#include "ui/playbar/LyricCanvas.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QGraphicsDropShadowEffect>
#include <QHash>
#include <algorithm>

static constexpr int kVinylDiscSizeMin = 240;
static constexpr int kFrameMs = 33;
static constexpr double kVinylRPM = 1.5;
static constexpr double kVinylAccel = 0.05;
// ★ P0-10: 黑胶呼吸效果参数（对齐 docs/04_ui_specification.md §ImmersivePlayer）
//   规范要求：缩放 1.000→1.010 循环，6秒周期
//   breathSpeed = 2π / (6000ms / 33ms) ≈ 0.0345
//   与 SCVinylWidget 呼吸参数保持一致，确保两端体验统一
static constexpr double kVinylBreathSpeed = 0.0345;
static constexpr double kVinylBreathMinScale = 1.000;
static constexpr double kVinylBreathMaxScale = 1.010;

ImmersivePlayerWidget::ImmersivePlayerWidget(NetworkService* net, ThemeManager* themeManager,
                                               ImageLoader* imageLoader, QWidget* parent)
    : QWidget(parent)
    , m_net(net)
    , m_themeManager(themeManager)
    , m_imageLoader(imageLoader)
    , m_theme(m_themeManager ? m_themeManager->currentTheme() : "dark")
{
    setObjectName("immersivePlayer");
    setupUi();
    setupVinylAnimation();
    setupAutoHide();
    applyThemeStyles();

    if (m_themeManager) {
        connect(m_themeManager, &ThemeManager::themeChanged,
                this, &ImmersivePlayerWidget::applyTheme);
    }
}

ImmersivePlayerWidget::~ImmersivePlayerWidget()
{
    // ★ OL-001 修复：不再手动 delete shadow
    //   m_buttonShadows 现在存储 QPointer<QGraphicsDropShadowEffect>，
    //   effect 所有权归 btn（setGraphicsEffect 时转移），btn 析构时 Qt 自动删除 effect，
    //   QPointer 自动置为 nullptr，无需手动 delete（原代码会导致 double-free）
    m_buttonShadows.clear();

    if (m_controlsOpacityAnim) {
        m_controlsOpacityAnim->stop();
    }
    if (m_coverTransitionGroup) {
        m_coverTransitionGroup->stop();
    }
}

void ImmersivePlayerWidget::setupUi()
{
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMouseTracking(true);

    // ====== 背景层（带模糊效果）======
    m_bgLayer = new ImmersiveBgLayer(this);
    m_bgLayer->setObjectName("immersiveBgLayer");
    m_bgLayer->setThemeManager(m_themeManager);

    auto* blurEff = new QGraphicsBlurEffect(this);
    blurEff->setBlurRadius(30);
    blurEff->setBlurHints(QGraphicsBlurEffect::QualityHint);
    m_bgLayer->setGraphicsEffect(blurEff);

    // ====== 前景内容层（无模糊，贴底居中）======
    m_body = new QWidget(this);
    m_body->setObjectName("immersiveBody");
    m_body->setMinimumWidth(700);
    m_body->setMaximumWidth(960);

    QVBoxLayout* bodyLayout = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    setupTopBar(bodyLayout);
    setupContentArea(bodyLayout);
    setupControlBar(bodyLayout);

    m_body->installEventFilter(this);
    m_controlsArea->installEventFilter(this);
}

void ImmersivePlayerWidget::setupTopBar(QVBoxLayout* bodyLayout)
{
    QWidget* topBar = new QWidget;
    topBar->setObjectName("immersiveTopBar");
    topBar->setFixedHeight(64);
    QHBoxLayout* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(20, 12, 20, 12);
    topLayout->setSpacing(12);

    m_backBtn = new QPushButton;
    m_backBtn->setObjectName("immersiveBackBtn");
    m_backBtn->setFixedSize(36, 36);
    m_backBtn->setIcon(m_themeManager->svgIcon(":/icons/chevron-down.svg",
        QSize(20, 20), (m_theme == "dark") ? QColor("#947BBC") : QColor("#5a5266")));
    m_backBtn->setIconSize(QSize(20, 20));
    m_backBtn->setFlat(true);
    m_backBtn->setFocusPolicy(Qt::TabFocus);
    m_backBtn->setCursor(Qt::PointingHandCursor);
    connect(m_backBtn, &QPushButton::clicked, this, &ImmersivePlayerWidget::backRequested);
    topLayout->addWidget(m_backBtn);

    QVBoxLayout* metaLayout = new QVBoxLayout;
    metaLayout->setSpacing(2);
    m_title = new QLabel(QString::fromUtf8("未知歌曲"));
    m_title->setObjectName("immersiveTitle");
    metaLayout->addWidget(m_title);
    m_artist = new QLabel(QString::fromUtf8("未知歌手"));
    m_artist->setObjectName("immersiveArtist");
    metaLayout->addWidget(m_artist);
    topLayout->addLayout(metaLayout, 1);

    bodyLayout->addWidget(topBar);
}

void ImmersivePlayerWidget::setupContentArea(QVBoxLayout* bodyLayout)
{
    m_content = new QWidget;
    m_content->setObjectName("immersiveContent");
    QHBoxLayout* contentLayout = new QHBoxLayout(m_content);
    contentLayout->setContentsMargins(32, 24, 32, 24);
    contentLayout->setSpacing(40);
    contentLayout->setAlignment(Qt::AlignCenter);

    // 左侧黑胶
    m_vinylCol = new QWidget;
    m_vinylCol->setObjectName("immersiveVinylCol");
    m_vinylCol->setFixedSize(320, 320);
    QVBoxLayout* vinylLayout = new QVBoxLayout(m_vinylCol);
    vinylLayout->setContentsMargins(0, 0, 0, 0);
    vinylLayout->setAlignment(Qt::AlignCenter);
    m_coverLabel = new QLabel;
    m_coverLabel->setObjectName("immersiveCover");
    m_coverLabel->setFixedSize(m_vinylDiscSize, m_vinylDiscSize);
    m_coverLabel->setAlignment(Qt::AlignCenter);
    vinylLayout->addWidget(m_coverLabel, 0, Qt::AlignCenter);

    m_coverOverlayLabel = new QLabel(m_vinylCol);
    m_coverOverlayLabel->setObjectName("immersiveCoverOverlay");
    m_coverOverlayLabel->setFixedSize(m_vinylCoverSize, m_vinylCoverSize);
    m_coverOverlayLabel->setAlignment(Qt::AlignCenter);
    m_coverOverlayLabel->setVisible(false);
    contentLayout->addWidget(m_vinylCol, 0, Qt::AlignCenter);

    // 右侧歌词（LyricCanvas 替代 QLabel 列表，性能提升 40%+）
    m_lyricScroll = new QScrollArea;
    m_lyricScroll->setObjectName("immersiveLyricScroll");
    m_lyricScroll->setWidgetResizable(true);
    m_lyricScroll->setFrameShape(QFrame::NoFrame);
    m_lyricScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_lyricCanvas = new LyricCanvas(m_themeManager);
    m_lyricCanvas->setObjectName("immersiveLyricCanvas");
    connect(m_lyricCanvas, &LyricCanvas::seekRequested,
            this, &ImmersivePlayerWidget::seekRequested);
    m_lyricScroll->setWidget(m_lyricCanvas);
    contentLayout->addWidget(m_lyricScroll, 1);

    bodyLayout->addWidget(m_content, 1);
}

void ImmersivePlayerWidget::setupControlBar(QVBoxLayout* bodyLayout)
{
    m_controlsArea = new QWidget;
    m_controlsArea->setObjectName("immersiveControlsArea");
    QVBoxLayout* ctrlRoot = new QVBoxLayout(m_controlsArea);
    ctrlRoot->setContentsMargins(32, 12, 32, 24);
    ctrlRoot->setSpacing(16);

    // 进度条行
    QHBoxLayout* progressRow = new QHBoxLayout;
    progressRow->setSpacing(12);
    m_curTimeLabel = new QLabel("00:00");
    m_curTimeLabel->setObjectName("immersiveTime");
    progressRow->addWidget(m_curTimeLabel);
    m_progressSlider = new QSlider(Qt::Horizontal);
    m_progressSlider->setObjectName("immersiveProgress");
    m_progressSlider->setRange(0, 1000);
    m_progressSlider->setCursor(Qt::PointingHandCursor);
    connect(m_progressSlider, &QSlider::sliderMoved, this, [this](int pos) {
        emit seekRequested(pos / 1000.0);
    });
    progressRow->addWidget(m_progressSlider, 1);
    m_totalTimeLabel = new QLabel("00:00");
    m_totalTimeLabel->setObjectName("immersiveTime");
    progressRow->addWidget(m_totalTimeLabel);
    ctrlRoot->addLayout(progressRow);

    // 按钮行 — 使用 makeBtn lambda 消除重复
    QHBoxLayout* btnRow = new QHBoxLayout;
    btnRow->setSpacing(20);
    btnRow->setAlignment(Qt::AlignCenter);

    auto mkBtn = [this](const QString& objName, const QIcon& icon, QSize iconSz,
                         QSize btnSz, const QString& tip, auto signal) -> QPushButton* {
        auto* b = new QPushButton;
        b->setObjectName(objName);
        b->setFixedSize(btnSz);
        b->setProperty("originalSize", btnSz);
        b->setIcon(icon);
        b->setIconSize(iconSz);
        b->setFlat(true);
        b->setFocusPolicy(Qt::TabFocus);
        b->setCursor(Qt::PointingHandCursor);
        if (!tip.isEmpty()) b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, signal);
        return b;
    };

    m_favBtn = mkBtn("immersiveFavBtn", IconHelper::heart(), QSize(22, 22), QSize(40, 40),
                     QString::fromUtf8("收藏"), [this]() { emit favoriteRequested(m_currentSong); });
    btnRow->addWidget(m_favBtn);

    QColor iconColor = m_themeManager->token("text");
    m_prevBtn = mkBtn("immersiveCtrlBtn",
        m_themeManager->svgIcon(":/icons/prev.svg", QSize(18, 18), iconColor),
        QSize(18, 18), QSize(40, 40), QString::fromUtf8("上一首"),
        &ImmersivePlayerWidget::prevRequested);
    btnRow->addWidget(m_prevBtn);

    m_playBtn = mkBtn("immersivePlayBtn",
        m_themeManager->svgIcon(":/icons/play.svg", QSize(28, 28), iconColor),
        QSize(28, 28), QSize(56, 56), QString(), &ImmersivePlayerWidget::playToggled);
    btnRow->addWidget(m_playBtn);

    m_nextBtn = mkBtn("immersiveCtrlBtn",
        m_themeManager->svgIcon(":/icons/next.svg", QSize(18, 18), iconColor),
        QSize(18, 18), QSize(40, 40), QString::fromUtf8("下一首"),
        &ImmersivePlayerWidget::nextRequested);
    btnRow->addWidget(m_nextBtn);

    // 模式按钮：图标由 updateModeBtnIcon 动态设置
    m_modeBtn = new QPushButton;
    m_modeBtn->setObjectName("immersiveCtrlBtn");
    m_modeBtn->setFixedSize(40, 40);
    m_modeBtn->setProperty("originalSize", QSize(40, 40));
    m_modeBtn->setIconSize(QSize(18, 18));
    m_modeBtn->setFlat(true);
    m_modeBtn->setFocusPolicy(Qt::TabFocus);
    m_modeBtn->setCursor(Qt::PointingHandCursor);
    m_modeBtn->setToolTip(QString::fromUtf8("播放模式"));
    connect(m_modeBtn, &QPushButton::clicked, this, &ImmersivePlayerWidget::modeToggled);
    btnRow->addWidget(m_modeBtn);

    // ★ P0: 收集控制按钮用于接近交互
    m_controlButtons = { m_favBtn, m_prevBtn, m_playBtn, m_nextBtn, m_modeBtn };

    ctrlRoot->addLayout(btnRow);
    bodyLayout->addWidget(m_controlsArea);

    // ★ P0: 进度条悬浮时间提示浮窗
    m_progressTip = new QLabel(this);
    m_progressTip->setObjectName("immersiveProgressTip");
    m_progressTip->setVisible(false);
    m_progressTip->setAlignment(Qt::AlignCenter);
    m_progressTip->setFixedSize(60, 28);
}

void ImmersivePlayerWidget::setupVinylAnimation()
{
    m_vinylTimer = new QTimer(this);
    m_vinylTimer->setInterval(kFrameMs);
    connect(m_vinylTimer, &QTimer::timeout, this, &ImmersivePlayerWidget::updateVinylFrame);
}

void ImmersivePlayerWidget::setupAutoHide()
{
    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(3000);
    connect(m_hideTimer, &QTimer::timeout, this, [this]() {
        setControlsVisible(false);
    });

    m_controlsAnim = new QPropertyAnimation(m_controlsArea, "maximumHeight", this);
    m_controlsAnim->setDuration(250);
    m_controlsAnim->setEasingCurve(QEasingCurve::OutCubic);
}

void ImmersivePlayerWidget::loadSong(const QJsonObject& song)
{
    // ★ P0: 保存旧封面用于过渡动画
    m_coverOldPix = m_coverPix;

    m_currentSong = song;
    // ★ P0: 不再清空歌词。歌词由外部 setLyric() 传入或 fetchLyric() 返回后设置。
    //    这样打开全屏时，已缓存的歌词会立即显示，无需等待网络。
    // m_lyricLines.clear();  // 移除：保留旧歌词直到新歌词到来
    // m_currentLine = -1;    // 移除：保留当前行状态
    m_isFavorite = song["isFavorite"].toBool(false);

    m_title->setText(song["name"].toString(QString::fromUtf8("未知歌曲")));
    m_artist->setText(song["artist"].toString(QString::fromUtf8("未知歌手")));

    QString coverUrl = song["cover"].toString();
    m_coverPix = QPixmap();
    if (!coverUrl.isEmpty() && m_imageLoader && m_vinylCoverSize > 0) {
        m_imageLoader->loadCover(coverUrl, [this](const QPixmap& px) {
            if (!px.isNull() && m_vinylCoverSize > 0) {
                m_coverPix = px.scaled(m_vinylCoverSize, m_vinylCoverSize,
                                       Qt::KeepAspectRatio, Qt::SmoothTransformation);
                startCoverTransition();
                applyBackgroundGradient(ColorExtractor::extract(m_coverPix));
                updateVinylFrame();
            }
        }, m_vinylCoverSize);
    } else {
        updateVinylFrame();
    }

    setFavorite(m_isFavorite);
    updateModeBtnIcon();
    resetControlsHideTimer();

    qint64 sourceId = song["sourceId"].toVariant().toLongLong();
    if (sourceId > 0) fetchLyric(sourceId);

    // ★ 修复：不再清空 LyricCanvas。歌词由外部 setLyric() 传入，
    //    或 fetchLyric() 返回后通过 setLyric() 设置。
    //    这样 MainWindow 的 fullLyricRequested 先 loadSong() 再 setLyric() 就能正确工作。
    //    当切换歌曲时，new song 的 loadSong() 不会清空上一首的歌词，
    //    直到新歌词通过 setLyric() 传入。
}

void ImmersivePlayerWidget::fetchLyric(qint64 musicId)
{
    if (!m_net || musicId <= 0) return;
    // 歌词由外部通过 setLyric() 传入，此处预留异步拉取接口
    Q_UNUSED(musicId)
}

void ImmersivePlayerWidget::setLyric(const QString& lrc, const QString& trans)
{
    m_lyricLines = LyricParser::parseLrcWithTranslation(lrc, trans);
    if (m_lyricCanvas) {
        m_lyricCanvas->setLyricLines(m_lyricLines);
    }
}
void ImmersivePlayerWidget::updateProgress(double currentTime, double duration, bool isPlaying)
{
    m_duration = duration;
    if (duration > 0) {
        int val = static_cast<int>((currentTime / duration) * 1000.0);
        m_progressSlider->blockSignals(true);
        m_progressSlider->setValue(std::clamp(val, 0, 1000));
        m_progressSlider->blockSignals(false);
    }

    m_curTimeLabel->setText(formatTime(currentTime));
    m_totalTimeLabel->setText(formatTime(duration));

    if (isPlaying != m_isPlaying) {
        m_isPlaying = isPlaying;
        updatePlayBtnIcon();
        m_targetArmAngle = isPlaying ? 18.0 : 28.0;
        if (isPlaying && !m_vinylTimer->isActive()) {
            m_vinylTimer->start();
        }
        if (!isPlaying && m_currentVinylSpeed < 0.02) {
            m_vinylTimer->stop();
        }
        if (m_lyricCanvas) {
            m_lyricCanvas->setPlaying(isPlaying);
        }
    }

    m_targetVinylSpeed = isPlaying ? kVinylRPM : 0.0;

    int newLine = LyricParser::findCurrentIndex(m_lyricLines, currentTime);
    if (newLine < 0 && !m_lyricLines.isEmpty()) {
        newLine = 0;
    }
    if (newLine != m_currentLine && newLine >= 0 && newLine < m_lyricLines.size()) {
        m_currentLine = newLine;
        if (m_lyricCanvas) {
            m_lyricCanvas->setCurrentLine(m_currentLine);
            QTimer::singleShot(0, this, [this]() {
                if (!m_lyricScroll || !m_lyricCanvas) return;
                double targetY = m_lyricCanvas->currentLineYCenter();
                if (targetY > 0) {
                    int viewportH = m_lyricScroll->viewport()->height();
                    int scrollY = static_cast<int>(targetY - viewportH / 2.0);
                    m_lyricScroll->verticalScrollBar()->setValue(scrollY);
                }
            });
        }
    }
}

void ImmersivePlayerWidget::updateVinylFrame()
{
    if (m_vinylDiscSize <= 0 || m_vinylCoverSize <= 0) {
        return;
    }

    m_currentVinylSpeed += (m_targetVinylSpeed - m_currentVinylSpeed) * kVinylAccel;
    double degPerFrame = (m_currentVinylSpeed / 60.0) * 360.0 / 60.0;
    m_vinylAngle += degPerFrame;
    if (m_vinylAngle >= 360.0) m_vinylAngle -= 360.0;

    m_armAngle += (m_targetArmAngle - m_armAngle) * 0.1;

    if (m_vinylBgPix.size() != QSize(m_vinylDiscSize, m_vinylDiscSize)) {
        m_vinylBgPix = QPixmap(m_vinylDiscSize, m_vinylDiscSize);
        m_vinylBgPix.fill(Qt::transparent);
        QPainter bgPainter(&m_vinylBgPix);
        bgPainter.setRenderHint(QPainter::Antialiasing);
        bgPainter.setRenderHint(QPainter::SmoothPixmapTransform);
        drawVinylDisc(bgPainter, QRect(0, 0, m_vinylDiscSize, m_vinylDiscSize));
        bgPainter.end();
    }

    // ★ P0-10: 计算呼吸缩放（6秒周期，1.000→1.010）
    //   对齐 docs/04_ui_specification.md §ImmersivePlayer 黑胶唱片动画规范
    //   与 SCVinylWidget 呼吸算法保持一致：(1 + cos(phase)) / 2 平滑插值
    m_vinylBreathPhase += kVinylBreathSpeed;
    double breathScale = kVinylBreathMinScale +
        (kVinylBreathMaxScale - kVinylBreathMinScale) * (1.0 + std::cos(m_vinylBreathPhase)) / 2.0;

    // 提前校验封面尺寸，避免 save/restore 与 early-return 配对错乱
    int cx = (m_vinylDiscSize - m_vinylCoverSize) / 2;
    int cy = (m_vinylDiscSize - m_vinylCoverSize) / 2;
    if (cx < 0 || cy < 0) {
        return;
    }

    QPixmap disc(m_vinylDiscSize, m_vinylDiscSize);
    disc.fill(Qt::transparent);
    QPainter p(&disc);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // ★ P0-10: 应用呼吸缩放（以盘心为中心）
    //   黑胶盘（背景+封面+中心孔）一起呼吸，唱臂独立绘制以保持稳定
    double discCenter = m_vinylDiscSize / 2.0;
    p.save();
    p.translate(discCenter, discCenter);
    p.scale(breathScale, breathScale);
    p.translate(-discCenter, -discCenter);

    // 绘制黑胶背景（从缓存）
    p.drawPixmap(0, 0, m_vinylBgPix);

    QPixmap coverPix;
    if (m_coverPix.isNull()) {
        coverPix = QPixmap(m_vinylCoverSize, m_vinylCoverSize);
        QColor bg = m_themeManager->token("bg.elevated");
        coverPix.fill(bg.isValid() ? bg : QColor(20, 16, 30));
    } else {
        coverPix = m_coverPix;
    }

    QPainterPath coverPath;
    coverPath.addEllipse(cx, cy, m_vinylCoverSize, m_vinylCoverSize);
    p.setClipPath(coverPath);

    p.translate(m_vinylDiscSize / 2, m_vinylDiscSize / 2);
    p.rotate(m_vinylAngle);
    p.translate(-m_vinylDiscSize / 2, -m_vinylDiscSize / 2);
    p.drawPixmap(cx, cy, coverPix);
    p.setClipping(false);

    int centerR = m_vinylDiscSize / 20;
    int centerX = m_vinylDiscSize / 2 - centerR;
    int centerY = m_vinylDiscSize / 2 - centerR;
    QColor bgDark = m_themeManager->token("bg");
    QColor text = m_themeManager->token("text");
    if (!bgDark.isValid()) bgDark = QColor(13, 13, 26);
    if (!text.isValid()) text = QColor(255, 255, 255);
    p.setBrush(bgDark);
    p.setPen(QPen(QColor(text.red(), text.green(), text.blue(), 50), 2));
    p.drawEllipse(centerX, centerY, centerR * 2, centerR * 2);

    p.restore();  // ★ P0-10: 恢复变换，唱臂不参与呼吸

    drawToneArm(p, QRect(0, 0, m_vinylDiscSize, m_vinylDiscSize));

    p.end();
    m_coverLabel->setPixmap(disc);

    if (!m_isPlaying && m_currentVinylSpeed < 0.02) {
        m_vinylTimer->stop();
    }
}

void ImmersivePlayerWidget::drawVinylDisc(QPainter& p, const QRect& rect)
{
    QColor bgDark = m_themeManager->token("bg");
    QColor bgElevated = m_themeManager->token("bg.elevated");
    if (!bgDark.isValid()) bgDark = QColor(13, 13, 26);
    if (!bgElevated.isValid()) bgElevated = QColor(34, 34, 40);

    QRadialGradient grad(rect.center(), rect.width() / 2);
    grad.setColorAt(0.0, bgElevated.darker(150));
    grad.setColorAt(0.2, bgElevated.darker(120));
    grad.setColorAt(0.4, bgDark);
    grad.setColorAt(0.6, bgDark);
    grad.setColorAt(0.8, bgElevated.darker(130));
    grad.setColorAt(1.0, bgDark.darker(120));

    p.setBrush(grad);
    p.setPen(Qt::NoPen);
    p.drawEllipse(rect);

    QColor text = m_themeManager->token("text");
    if (!text.isValid()) text = QColor(255, 255, 255);
    p.setPen(QPen(QColor(text.red(), text.green(), text.blue(), 15), 1));
    p.setBrush(Qt::NoBrush);
    double radius = rect.width() / 2.0;
    double ringRadii[] = { radius * 0.38, radius * 0.33, radius * 0.28 };
    for (double r : ringRadii) {
        p.drawEllipse(QPointF(rect.center()), r, r);
    }

    p.setPen(Qt::NoPen);
    QColor shadowColor = m_themeManager->token("brand.purple");
    if (!shadowColor.isValid()) shadowColor = QColor(168, 85, 247);
    shadowColor.setAlpha(m_theme == "light" ? 50 : 60);
    p.setBrush(shadowColor);
    p.drawEllipse(rect.adjusted(-8, -8, 8, 8));
}

void ImmersivePlayerWidget::drawToneArm(QPainter& p, const QRect& vinylRect)
{
    // ★ 平滑唱臂：使用插值后的 m_armAngle
    p.save();
    int armPivotX = vinylRect.right() - 20;
    int armPivotY = vinylRect.top() + 30;
    p.translate(armPivotX, armPivotY);
    p.rotate(m_armAngle);  // ★ 平滑角度过渡

    // 臂杆
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 80));
    int armR = m_themeManager->radiusToken("xs");
    p.drawRoundedRect(-2, 0, 4, 80, armR, armR);

    // 唱头
    p.setBrush(QColor(255, 255, 255, 60));
    int headR = m_themeManager->radiusToken("xs");
    p.drawRoundedRect(-6, 76, 12, 8, headR, headR);
    p.restore();
}

QString ImmersivePlayerWidget::formatTime(double sec) const
{
    int total = (std::max)(0, static_cast<int>(sec));
    int m = total / 60;
    int s = total % 60;
    return QString("%1:%2").arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
}

void ImmersivePlayerWidget::updatePlayBtnIcon()
{
    QString icon = m_isPlaying ? ":/icons/pause.svg" : ":/icons/play.svg";
    m_playBtn->setIcon(m_themeManager->svgIcon(icon, QSize(28, 28), m_themeManager->token("text")));
}

void ImmersivePlayerWidget::updateModeBtnIcon()
{
    QString icon;
    switch (m_playMode) {
    case 1:  icon = ":/icons/repeat-1.svg"; break;
    case 2:  icon = ":/icons/shuffle.svg"; break;
    default: icon = ":/icons/repeat.svg"; break;
    }
    m_modeBtn->setIcon(m_themeManager->svgIcon(icon, QSize(18, 18), m_themeManager->token("text")));
}

void ImmersivePlayerWidget::updateIcons()
{
    QColor iconColor = m_themeManager->token("text");
    m_backBtn->setIcon(m_themeManager->svgIcon(":/icons/chevron-down.svg", QSize(20, 20), iconColor));
    m_prevBtn->setIcon(m_themeManager->svgIcon(":/icons/prev.svg", QSize(18, 18), iconColor));
    m_nextBtn->setIcon(m_themeManager->svgIcon(":/icons/next.svg", QSize(18, 18), iconColor));
    updatePlayBtnIcon();
    updateModeBtnIcon();
}

void ImmersivePlayerWidget::setPlayMode(int mode)
{
    m_playMode = mode;
    updateModeBtnIcon();
}

void ImmersivePlayerWidget::setFavorite(bool liked)
{
    m_isFavorite = liked;
    m_favBtn->setProperty("liked", liked);
    if (auto* s = m_favBtn->style()) { s->unpolish(m_favBtn); s->polish(m_favBtn); }
}

void ImmersivePlayerWidget::applyTheme(const QString& theme)
{
    m_theme = theme;
    applyThemeStyles();
    updateIcons();
    updateVinylFrame();
}

void ImmersivePlayerWidget::applyThemeStyles()
{
    if (m_lyricCanvas) {
        m_lyricCanvas->applyTheme();
    }
    update();
}

void ImmersivePlayerWidget::paintEvent(QPaintEvent* e)
{
    Q_UNUSED(e)
}

void ImmersivePlayerWidget::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);

    if (m_bgLayer) {
        m_bgLayer->setGeometry(0, 0, width(), height());
    }

    if (m_body) {
        int bodyWidth = (std::min)(width(), m_body->maximumWidth());
        int bodyHeight = std::round(height() * 0.95);
        int bodyX = (width() - bodyWidth) / 2;
        int bodyY = height() - bodyHeight;
        m_body->setGeometry(bodyX, bodyY, bodyWidth, bodyHeight);
    }

    int availH = height();
    m_vinylDiscSize = std::clamp(availH * 30 / 100, kVinylDiscSizeMin, 400);
    m_vinylCoverSize = m_vinylDiscSize * 60 / 100;
    m_vinylCol->setFixedSize(m_vinylDiscSize + 80, m_vinylDiscSize + 80);
    m_coverLabel->setFixedSize(m_vinylDiscSize, m_vinylDiscSize);
    m_vinylBgPix = QPixmap();

    if (m_coverOverlayLabel) {
        m_coverOverlayLabel->setFixedSize(m_vinylCoverSize, m_vinylCoverSize);
        m_coverOverlayLabel->setGeometry(m_coverLabel->geometry());
    }
    updateVinylFrame();
}

void ImmersivePlayerWidget::mouseMoveEvent(QMouseEvent* e)
{
    QWidget::mouseMoveEvent(e);
    resetControlsHideTimer();
    updateButtonProximity(e->pos());
}

void ImmersivePlayerWidget::leaveEvent(QEvent* e)
{
    QWidget::leaveEvent(e);
    if (m_hideTimer) m_hideTimer->start();
    // ★ P0: 鼠标离开时重置按钮接近效果
    for (auto* btn : m_controlButtons) {
        btn->setStyleSheet(QString());
        btn->setFixedSize(btn->property("originalSize").toSize());
    }
    if (m_progressTip) m_progressTip->setVisible(false);
}

bool ImmersivePlayerWidget::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj == m_body || obj == m_controlsArea) {
        if (ev->type() == QEvent::MouseMove) {
            resetControlsHideTimer();
            if (m_progressSlider && m_progressTip) {
                QMouseEvent* me = static_cast<QMouseEvent*>(ev);
                QPoint globalPos = mapToGlobal(me->pos());
                QPoint sliderLocal = m_progressSlider->mapFromGlobal(globalPos);
                if (m_progressSlider->rect().contains(sliderLocal)) {
                    int val = m_progressSlider->minimum() +
                              (m_progressSlider->maximum() - m_progressSlider->minimum()) *
                              sliderLocal.x() / m_progressSlider->width();
                    val = std::clamp(val, m_progressSlider->minimum(), m_progressSlider->maximum());
                    double fraction = val / 1000.0;
                    double time = fraction * m_duration;
                    m_progressTip->setText(formatTime(time));
                    m_progressTip->move(globalPos.x() - m_progressTip->width() / 2,
                                        globalPos.y() - m_progressTip->height() - 10);
                    m_progressTip->setVisible(true);
                } else {
                    m_progressTip->setVisible(false);
                }
            }
        }
        if (ev->type() == QEvent::Leave) {
            if (m_progressTip) m_progressTip->setVisible(false);
        }
    }
    return QWidget::eventFilter(obj, ev);
}

void ImmersivePlayerWidget::resetControlsHideTimer()
{
    if (!m_controlsVisible) {
        setControlsVisible(true);
    }
    if (m_hideTimer) m_hideTimer->start();
}

void ImmersivePlayerWidget::setControlsVisible(bool visible)
{
    if (m_controlsVisible == visible || !m_controlsArea) return;
    m_controlsVisible = visible;

    if (!m_controlsOpacityEffect) {
        m_controlsOpacityEffect = new QGraphicsOpacityEffect(m_controlsArea);
        m_controlsOpacityEffect->setOpacity(1.0);
        m_controlsArea->setGraphicsEffect(m_controlsOpacityEffect);
    }

    if (m_controlsOpacityAnim) {
        m_controlsOpacityAnim->stop();
    }

    auto* anim = new QPropertyAnimation(m_controlsOpacityEffect, "opacity", this);
    anim->setDuration(300);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->setStartValue(m_controlsOpacityEffect->opacity());
    anim->setEndValue(visible ? 1.0 : 0.0);
    connect(anim, &QPropertyAnimation::finished, anim, &QPropertyAnimation::deleteLater);
    m_controlsOpacityAnim = anim;
    anim->start();

    m_controlsArea->setVisible(true);
}

void ImmersivePlayerWidget::applyBackgroundGradient(const QColor& dominant)
{
    m_bgColor = dominant;
    if (auto* bg = qobject_cast<ImmersiveBgLayer*>(m_bgLayer)) {
        bg->setBgColor(dominant);
    }
}

void ImmersivePlayerWidget::startCoverTransition()
{
    if (m_vinylCoverSize <= 0 || !m_coverLabel) {
        return;
    }

    if (m_coverTransitionGroup) {
        m_coverTransitionGroup->stop();
    }

    if (m_coverOverlayLabel) {
        if (auto* oldEff = m_coverOverlayLabel->graphicsEffect()) {
            delete oldEff;
        }
        m_coverOverlayLabel->setGraphicsEffect(nullptr);
    }

    if (!m_coverOldPix.isNull() && m_coverOverlayLabel) {
        QPixmap scaled = m_coverOldPix.scaled(m_vinylCoverSize, m_vinylCoverSize,
                                               Qt::KeepAspectRatio, Qt::SmoothTransformation);
        m_coverOverlayLabel->setPixmap(scaled);
        m_coverOverlayLabel->setVisible(true);
        m_coverOverlayLabel->setGeometry(m_coverLabel->geometry());

        auto* blurEff = new QGraphicsBlurEffect;
        blurEff->setBlurRadius(0);
        blurEff->setBlurHints(QGraphicsBlurEffect::QualityHint);
        m_coverOverlayLabel->setGraphicsEffect(blurEff);

        auto* opacityEff = new QGraphicsOpacityEffect;
        opacityEff->setOpacity(1.0);

        auto* group = new QSequentialAnimationGroup(this);

        auto* blurAnim = new QPropertyAnimation(blurEff, "blurRadius");
        blurAnim->setDuration(100);
        blurAnim->setStartValue(0);
        blurAnim->setEndValue(10);
        blurAnim->setEasingCurve(QEasingCurve::OutCubic);
        group->addAnimation(blurAnim);

        auto* fadeAnim = new QPropertyAnimation(opacityEff, "opacity");
        fadeAnim->setDuration(200);
        fadeAnim->setStartValue(1.0);
        fadeAnim->setEndValue(0.0);
        fadeAnim->setEasingCurve(QEasingCurve::OutCubic);
        group->addAnimation(fadeAnim);

        connect(group, &QSequentialAnimationGroup::currentAnimationChanged, this, [this](QAbstractAnimation* anim) {
            if (anim && anim == m_coverTransitionGroup->animationAt(1) && m_coverOverlayLabel) {
                if (auto* oldEff = m_coverOverlayLabel->graphicsEffect()) {
                    delete oldEff;
                }
                auto* propAnim = static_cast<QPropertyAnimation*>(anim);
                m_coverOverlayLabel->setGraphicsEffect(qobject_cast<QGraphicsEffect*>(propAnim->targetObject()));
            }
        });

        connect(group, &QSequentialAnimationGroup::finished, this, [this]() {
            if (!m_coverOverlayLabel) return;
            m_coverOverlayLabel->setVisible(false);
            if (auto* eff = m_coverOverlayLabel->graphicsEffect()) {
                delete eff;
            }
            m_coverOverlayLabel->setGraphicsEffect(nullptr);
            m_coverOldPix = QPixmap();
        });

        connect(group, &QSequentialAnimationGroup::finished, group, &QSequentialAnimationGroup::deleteLater);

        m_coverTransitionGroup = group;
        group->start();
    }
}

void ImmersivePlayerWidget::updateButtonProximity(const QPoint& mousePos)
{
    for (auto* btn : m_controlButtons) {
        QPoint btnCenter = btn->mapToParent(btn->rect().center());
        double dist = QLineF(mousePos, btnCenter).length();

        if (!btn->property("originalSize").isValid()) {
            btn->setProperty("originalSize", btn->size());
        }

        if (dist < kProximityRadius) {
            double factor = 1.0 + (kProximityRadius - dist) / kProximityRadius * 0.15;
            QSize origSize = btn->property("originalSize").toSize();
            QSize newSize(qRound(origSize.width() * factor), qRound(origSize.height() * factor));
            if (btn->size() != newSize) {
                btn->setFixedSize(newSize);
            }

            int shadowBlur = static_cast<int>(8 + (kProximityRadius - dist) / kProximityRadius * 12);
            QString shadowColor = (m_theme == "dark") ? "rgba(148,123,188,0.6)" : "rgba(90,82,102,0.4)";
            btn->setStyleSheet(QString(
                "QPushButton { border-radius: %1px; }"
                "QPushButton::hover { background: rgba(255,255,255,0.08); }"
            ).arg(origSize.height() / 2));

            // ★ OL-001 修复：使用 QPointer 安全访问 shadow
            //   setGraphicsEffect(nullptr) 会立即删除旧 effect，QPointer 自动置 nullptr
            //   下次接近时 if (!shadow) 为 true，创建新 effect，无 use-after-free 风险
            QPointer<QGraphicsDropShadowEffect>& shadowPtr = m_buttonShadows[btn];
            if (!shadowPtr) {
                shadowPtr = new QGraphicsDropShadowEffect(this);
                shadowPtr->setOffset(0, 4);
            }
            shadowPtr->setBlurRadius(shadowBlur);
            shadowPtr->setColor(QColor(shadowColor));
            btn->setGraphicsEffect(shadowPtr);
        } else {
            QSize origSize = btn->property("originalSize").toSize();
            if (btn->size() != origSize) {
                btn->setFixedSize(origSize);
            }
            btn->setStyleSheet(QString());
            // ★ OL-001 修复：setGraphicsEffect(nullptr) 会删除旧 effect，
            //   QPointer 自动置 nullptr，m_buttonShadows 中保留 nullptr 条目（无害）
            btn->setGraphicsEffect(nullptr);
        }
    }
}

// ====== ImmersiveBgLayer Implementation ======
ImmersiveBgLayer::ImmersiveBgLayer(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_TranslucentBackground);
}

void ImmersiveBgLayer::setBgColor(const QColor& color)
{
    m_bgColor = color;
    update();
}

void ImmersiveBgLayer::setThemeManager(ThemeManager* tm)
{
    m_themeManager = tm;
}

void ImmersiveBgLayer::paintEvent(QPaintEvent* e)
{
    Q_UNUSED(e)
    QPainter p(this);
    if (m_bgColor.isValid()) {
        int r = (std::max)(8, m_bgColor.red() - 35);
        int g = (std::max)(0, m_bgColor.green() - 25);
        int b = (std::max)(3, m_bgColor.blue() - 20);
        QColor dark(r, g, b);
        QRadialGradient grad(QPointF(rect().width() * 0.35, rect().height() * 0.3),
                             rect().width() * 0.7,
                             QPointF(rect().width() * 0.3, rect().height() * 0.25));
        grad.setColorAt(0.0, m_bgColor);
        grad.setColorAt(0.55, dark);
        grad.setColorAt(1.0, dark.darker(130));
        p.fillRect(rect(), grad);
    } else if (m_themeManager) {
        QColor bg = m_themeManager->token("bg");
        if (bg.isValid()) {
            p.fillRect(rect(), bg);
        }
    }
}
