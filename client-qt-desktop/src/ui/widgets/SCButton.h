#pragma once

#include <QPushButton>
#include <QStyle>

/**
 * @brief 通用按钮组件（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 提供统一按钮样式入口，通过 variant 属性切换风格
 *  - 仅设置 objectName + property，样式由 QSS 接管
 *
 * variant 取值：
 *  - "primary" : 品牌渐变主按钮（橙→紫）
 *  - "ghost"   : 透明描边按钮
 *  - "icon"    : 纯图标按钮（无 padding）
 *  - "danger"  : 红色危险按钮（退出/删除）
 *
 * 用法：
 *  auto* btn = new SCButton("登录", SCButton::Primary, parent);
 *  btn->setVariant(SCButton::Ghost);
 */
class SCButton : public QPushButton
{
    Q_OBJECT
public:
    enum class Variant { Primary, Ghost, Icon, Danger };

    explicit SCButton(QWidget* parent = nullptr)
        : QPushButton(parent)
    {
        setObjectName("scButton");
        setVariant(Variant::Primary);
        setCursor(Qt::PointingHandCursor);
    }

    explicit SCButton(const QString& text, Variant v = Variant::Primary, QWidget* parent = nullptr)
        : QPushButton(text, parent)
    {
        setObjectName("scButton");
        setVariant(v);
        setCursor(Qt::PointingHandCursor);
    }

    void setVariant(Variant v)
    {
        static const char* kNames[] = { "primary", "ghost", "icon", "danger" };
        setProperty("variant", QString(kNames[static_cast<int>(v)]));
        if (auto* s = style()) { s->unpolish(this); s->polish(this); }
    }
};
