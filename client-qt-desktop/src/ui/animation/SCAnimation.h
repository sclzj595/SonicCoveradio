#pragma once

#include <QWidget>
#include <QPropertyAnimation>
#include <QEasingCurve>

/**
 * @brief SonicCoveradio 统一动画框架
 *
 * 职责：
 *  - 封装 QPropertyAnimation 常用模式，统一 easing + duration token
 *  - 提供 fade / scale / slide / spring 四种基础动画
 *  - 所有动画 autoDelete，避免内存泄漏
 *
 * 用法：
 *   SCAnimation::fadeIn(widget, 250);
 *   SCAnimation::scaleTo(widget, 1.1, 200);
 */
class SCAnimation : public QObject
{
    Q_OBJECT

public:
    enum Duration {
        Fast = 150,
        Normal = 250,
        Slow = 400
    };

    static QPropertyAnimation* fadeIn(QWidget* target, int ms = Normal,
                                      QEasingCurve easing = QEasingCurve::OutCubic);
    static QPropertyAnimation* fadeOut(QWidget* target, int ms = Normal,
                                       QEasingCurve easing = QEasingCurve::OutCubic);

    static QPropertyAnimation* scaleTo(QWidget* target, double scale, int ms = Normal,
                                       QEasingCurve easing = QEasingCurve::OutBack);

    static QPropertyAnimation* slideUp(QWidget* target, int distance, int ms = Normal,
                                       QEasingCurve easing = QEasingCurve::OutCubic);
    static QPropertyAnimation* slideDown(QWidget* target, int distance, int ms = Normal,
                                         QEasingCurve easing = QEasingCurve::OutCubic);

    static QPropertyAnimation* springBounce(QWidget* target, double amplitude = 1.15,
                                            int ms = 600);

private:
    SCAnimation() = default;
};
