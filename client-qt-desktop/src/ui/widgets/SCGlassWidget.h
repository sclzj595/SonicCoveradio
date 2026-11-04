#pragma once

#include <QWidget>

/**
 * @brief 磨砂玻璃容器基类（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 统一解决 QWidget 子类不绘制背景导致 QSS background-color/border 失效的问题
 *  - 所有需要 QSS 背景样式的容器型 widget 应继承本类
 *
 * 设计意图：
 *  Qt 默认情况下，plain QWidget 不会绘制自身背景，即使 QSS 中写了
 *  `QWidget#xxx { background-color: ... }` 也不生效。必须显式设置
 *  Qt::WA_StyledBackground 属性，QSS 才会被样式引擎应用到该 widget 的背景。
 *  本基类在构造时统一设置该属性，避免每个容器类各自手写。
 *
 * 使用方式：
 *  class MyCard : public SCGlassWidget { ... };
 *  或直接实例化作为容器：
 *  auto* panel = new SCGlassWidget(parent);
 *  panel->setObjectName("myPanel");
 */
class SCGlassWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SCGlassWidget)

public:
    explicit SCGlassWidget(QWidget* parent = nullptr)
        : QWidget(parent)
    {
        // 关键：让 QSS 的 background-color / border 对 QWidget 生效
        setAttribute(Qt::WA_StyledBackground, true);
        // 透明背景，让 QSS 完全接管绘制（避免系统默认背景遮盖 QSS）
        setAttribute(Qt::WA_OpaquePaintEvent, false);
    }

    ~SCGlassWidget() override = default;
};
