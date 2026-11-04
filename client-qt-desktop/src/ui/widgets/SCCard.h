#pragma once

#include <QFrame>
#include <QStyle>

/**
 * @brief 玻璃拟态卡片容器（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 提供统一样式的卡片容器，自带 WA_StyledBackground 让 QSS 生效
 *  - 通过 variant 属性切换风格（默认 / glass 磨砂）
 *
 * 用法：
 *  auto* card = new SCCard(parent);
 *  card->setVariant(SCCard::Glass);
 *  // 往 card 里 addLayout / addWidget
 */
class SCCard : public QFrame
{
    Q_OBJECT
public:
    enum class Variant { Default, Glass };

    explicit SCCard(QWidget* parent = nullptr)
        : QFrame(parent)
    {
        setObjectName("scCard");
        // QFrame 默认绘制背景，但显式设置确保一致
        setAttribute(Qt::WA_StyledBackground, true);
        setVariant(Variant::Default);
    }

    void setVariant(Variant v)
    {
        setProperty("variant", v == Variant::Glass ? QString("glass") : QString("default"));
        if (auto* s = style()) { s->unpolish(this); s->polish(this); }
    }
};
