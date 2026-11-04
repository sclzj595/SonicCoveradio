#pragma once

#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QJsonObject>
#include <QTimer>
#include <QList>
#include <QPixmap>
#include <QPropertyAnimation>
#include <QMouseEvent>
#include <QGraphicsBlurEffect>
#include <QGraphicsOpacityEffect>
#include <QScrollArea>
#include <QPointer>
#include "core/lyric/LyricParser.h"

class NetworkService;
class ThemeManager;
class ImageLoader;
class LyricCanvas;
class QVBoxLayout;

class ImmersiveBgLayer : public QWidget
{
    Q_OBJECT
public:
    explicit ImmersiveBgLayer(QWidget* parent = nullptr);
    void setBgColor(const QColor& color);
    void setThemeManager(ThemeManager* tm);

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    QColor m_bgColor;
    ThemeManager* m_themeManager = nullptr;
};

/**
 * @brief 窗口内沉浸式播放器页面（对齐 Vue FullScreenLyric 设计）
 *
 * 位于 MainWindow 的 stacked widget 中，提供窗口内的沉浸式播放体验。
 * 视觉风格：居中面板、圆角、左侧黑胶+唱臂、右侧滚动歌词、底部渐变进度条+控制按钮。
 */
class ImmersivePlayerWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(ImmersivePlayerWidget)

public:
    explicit ImmersivePlayerWidget(NetworkService* net, ThemeManager* themeManager,
                                   ImageLoader* imageLoader, QWidget* parent = nullptr);
    ~ImmersivePlayerWidget() override;
    void loadSong(const QJsonObject& song);
    QJsonObject currentSong() const { return m_currentSong; }
    void setLyric(const QString& lrc, const QString& trans = {});
    void updateProgress(double currentTime, double duration, bool isPlaying);
    void applyTheme(const QString& theme);
    void setFavorite(bool liked);

public slots:
    void setPlayMode(int mode);

signals:
    void backRequested();
    void enterTrueFullscreen();
    void playToggled();
    void nextRequested();
    void prevRequested();
    void modeToggled();
    void seekRequested(double fraction);
    void favoriteRequested(const QJsonObject& song);

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    void setupUi();
    void setupTopBar(QVBoxLayout* root);     // 返回按钮 + 标题/歌手
    void setupContentArea(QVBoxLayout* root); // 黑胶 + 歌词区域
    void setupControlBar(QVBoxLayout* root);  // 进度条 + 控制按钮 + 时间显示
    void setupVinylAnimation();
    void setupAutoHide();
    void refreshLyricLines();
    void updateActiveLine();  // 切换当前高亮，不重建标签
    void applyLyricLineEffect(QLabel* lbl, bool isActive);  // P0: 歌词模糊效果
    void updateVinylFrame();
    void fetchLyric(qint64 musicId);
    void applyThemeStyles();
    void updatePlayBtnIcon();
    void updateModeBtnIcon();
    void updateIcons();
    void resetControlsHideTimer();
    void setControlsVisible(bool visible);
    QString formatTime(double sec) const;
    void drawVinylDisc(QPainter& p, const QRect& rect);
    void drawToneArm(QPainter& p, const QRect& vinylRect);
    void applyBackgroundGradient(const QColor& dominant);    // P0: 动态背景渐变
    void startCoverTransition();                             // P0: 封面过渡动画

    // --- 根层 ---
    ImmersiveBgLayer* m_bgLayer = nullptr;  // 背景层（带模糊效果）
    QWidget* m_body = nullptr;              // 居中圆角面板（对应 Vue lrc-body）
    QWidget* m_content = nullptr;           // body 内部内容区

    // --- 顶部信息栏 ---
    QPushButton* m_backBtn = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_artist = nullptr;

    // --- 中间内容区（黑胶 + 歌词）---
    QWidget* m_vinylCol = nullptr;
    QLabel* m_coverLabel = nullptr;
    QPixmap m_coverPix;
    // P0: 封面过渡
    QPixmap m_coverOldPix;
    QLabel* m_coverOverlayLabel = nullptr;
    QColor m_bgColor;                                     // P0: 动态背景主色
    QScrollArea* m_lyricScroll = nullptr;
    LyricCanvas* m_lyricCanvas = nullptr;

    // --- 底部控制栏 ---
    QWidget* m_controlsArea = nullptr;
    QLabel* m_curTimeLabel = nullptr;
    QLabel* m_totalTimeLabel = nullptr;
    QSlider* m_progressSlider = nullptr;
    QPushButton* m_favBtn = nullptr;
    QPushButton* m_prevBtn = nullptr;
    QPushButton* m_playBtn = nullptr;
    QPushButton* m_nextBtn = nullptr;
    QPushButton* m_modeBtn = nullptr;

    // --- 数据 ---
    QJsonObject m_currentSong;
    QList<LyricLine> m_lyricLines;
    int m_currentLine = -1;
    bool m_isFavorite = false;
    int m_playMode = 0;

    // --- 黑胶动画 ---
    QTimer* m_vinylTimer = nullptr;
    double m_vinylAngle = 0.0;
    /// ★ P0-10: 黑胶呼吸相位
    ///   对齐 docs/04_ui_specification.md §ImmersivePlayer 规范：
    ///   "呼吸效果（缩放 1.000→1.010 循环，6秒）"
    ///   与 SCVinylWidget 呼吸效果保持一致，提升沉浸感
    double m_vinylBreathPhase = 0.0;
    bool m_isPlaying = false;
    double m_targetVinylSpeed = 1.5;
    double m_currentVinylSpeed = 0.0;
    int m_vinylDiscSize = 240;   // ★ 动态计算：最小 240px
    int m_vinylCoverSize = 144;   // ★ 封面 = 60% 盘面
    QPixmap m_vinylBgPix;         // ★ 黑胶背景缓存，避免每帧重建

    // --- 唱臂平滑动画 ---
    double m_armAngle = 28.0;     // ★ 当前渲染角度
    double m_targetArmAngle = 28.0; // ★ 目标角度（暂停 28°, 播放 18°）

    // --- 自动隐藏控制栏 ---
    QTimer* m_hideTimer = nullptr;
    QPropertyAnimation* m_controlsAnim = nullptr;
    QPointer<QPropertyAnimation> m_controlsOpacityAnim;    ///< P0: QPointer 防止悬空指针
    QGraphicsOpacityEffect* m_controlsOpacityEffect = nullptr;
    bool m_controlsVisible = true;
    double m_duration = 0.0;                               ///< 歌曲总时长（用于进度条悬浮提示）

    // --- 封面过渡动画 ---
    QPointer<QSequentialAnimationGroup> m_coverTransitionGroup; ///< P0: 使用 QSequentialAnimationGroup 统一管理动画链

    // --- 按钮接近交互 ---
    void updateButtonProximity(const QPoint& mousePos);   // P0: 按钮接近交互
    QList<QPushButton*> m_controlButtons;                 ///< 控制按钮列表，用于接近交互
    /// ★ OL-001 修复：使用 QPointer 防止 use-after-free / double-free
    /// 原裸指针在 btn->setGraphicsEffect(nullptr) 时 Qt 立即删除 effect，
    /// 但 m_buttonShadows 仍持有悬空指针，下次接近触发 shadow->setBlurRadius() 崩溃
    QHash<QPushButton*, QPointer<QGraphicsDropShadowEffect>> m_buttonShadows;
    static constexpr int kProximityRadius = 80;           ///< 接近交互有效半径

    // --- 进度条 hover 浮窗 ---
    QLabel* m_progressTip = nullptr;                      ///< P0: 进度条悬浮时间提示

    NetworkService* m_net = nullptr;
    ThemeManager* m_themeManager = nullptr;
    ImageLoader* m_imageLoader = nullptr;
    QString m_theme;
};
