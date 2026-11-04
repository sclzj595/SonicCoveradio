#pragma once

#include <QWidget>
#include <QPainter>
#include <QTimer>
#include <QPaintEvent>
#include <QEasingCurve>

class ThemeManager;

/**
 * @brief 黑胶唱片组件（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 自定义绘制旋转的黑胶唱片（QRadialGradient + 同心圆纹理 + 中心渐变）
 *  - 颜色从 ThemeManager::token() 取，主题切换时自动重绘
 *  - 暴露 setSpinning(bool) 控制旋转
 *  - 支持惯性旋转（启动加速/停止减速）和呼吸效果
 *
 * 设计意图：
 *  原 HomeWidget 用 QPainter 硬编码 QColor(168,85,247)/QColor(240,138,96) 绘制黑胶，
 *  违反规范第六条"禁止在 C++ 中硬编码颜色"。本组件改为从 ThemeManager 取色，
 *  主题切换时通过 themeChanged 信号触发 update() 重绘。
 */
class SCVinylWidget : public QWidget
{
    Q_OBJECT
public:
    explicit SCVinylWidget(ThemeManager* themeManager, QWidget* parent = nullptr);

    /// 启停旋转（带惯性效果）
    void setSpinning(bool on);
    bool isSpinning() const { return m_spinning; }

protected:
    void paintEvent(QPaintEvent*) override;
    void hideEvent(QHideEvent*) override;
    void showEvent(QShowEvent*) override;

private:
    void drawVinyl(QPainter& p);

    QTimer* m_timer;
    int m_angle = 0;
    double m_speed = 1.0;
    bool m_spinning = true;

    /// 呼吸效果参数
    /// ★ P0-11 修复：呼吸周期从 24s 修正为 6s（对齐 docs/04_ui_specification.md 规范）
    ///   原值 0.0087 → 周期 = 2π/0.0087 × 33ms ≈ 23.8s（几乎不可察觉）
    ///   新值 0.0345 → 周期 = 2π/0.0345 × 33ms ≈ 6.0s（符合规范）
    double m_breathPhase = 0.0;
    double m_breathSpeed = 0.0345;  // 6 秒周期：2π / (6000ms / 33ms) ≈ 0.0345
    static constexpr double kBreathMaxScale = 1.010;
    static constexpr double kBreathMinScale = 1.000;

    /// 惯性参数
    static constexpr double kTargetSpeed = 1.5;
    static constexpr int kAccelFrames = 60;
    static constexpr int kDecelFrames = 90;
    double m_accelProgress = 0.0;
    bool m_isAccelerating = false;
    bool m_isDecelerating = false;

    ThemeManager* m_themeManager = nullptr;

    QEasingCurve* m_accelCurve = nullptr;
    QEasingCurve* m_decelCurve = nullptr;
};
