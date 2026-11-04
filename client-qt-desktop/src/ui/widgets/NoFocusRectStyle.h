#pragma once

#include <QProxyStyle>

/**
 * @brief 抑制 Windows 原生焦点矩形（蓝色虚线/矩形边框）
 *
 * Windows 11 Qt6 的 native style 通过 DrawFocusRect / DrawThemeBackground
 * 在 QPushButton 获焦时叠加蓝色矩形，QSS 的 border:none;outline:none
 * 无法压制此 Win32 底层绘制。本 QProxyStyle 在 drawControl 中跳过
 * CE_FocusFrame，彻底消除原生焦点矩形。
 *
 * ★ 所有权说明：QProxyStyle 构造函数将 baseStyle 设为子 QObject，
 *   父-子关系自动管理生命周期。~QProxyStyle 析构时自动删除子对象。
 *   不需要手动 delete baseStyle()。
 *
 * 用法：在 ThemeManager 构造时设置一次，主题切换不重建。
 */
class NoFocusRectStyle : public QProxyStyle
{
public:
    explicit NoFocusRectStyle(QStyle* baseStyle) : QProxyStyle(baseStyle) {}

    void drawControl(ControlElement element, const QStyleOption* option,
                     QPainter* painter, const QWidget* widget) const override
    {
        if (element == CE_FocusFrame)
            return;  // 跳过 Windows 原生焦点矩形绘制
        QProxyStyle::drawControl(element, option, painter, widget);
    }
};
