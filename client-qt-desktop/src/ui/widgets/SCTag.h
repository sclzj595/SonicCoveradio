#pragma once

#include <QLabel>
#include <QStyle>

/**
 * @brief 小徽章标签组件（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - Album / 品牌等小徽章
 *  - 通过 variant 属性切换渐变色
 *
 * variant 取值：
 *  - "album"  : 紫色渐变（旧色 #A275D8→#9164C7）
 *  - "brand"  : 品牌渐变（#ff6b35→#a855f7）
 *
 * 用法：
 *  auto* tag = new SCTag("专辑", SCTag::Album, parent);
 */
class SCTag : public QLabel
{
    Q_OBJECT
public:
    enum class Variant { Album, Brand };

    explicit SCTag(const QString& text, Variant v = Variant::Brand, QWidget* parent = nullptr)
        : QLabel(text, parent)
    {
        setObjectName("scTag");
        setAttribute(Qt::WA_StyledBackground, true);
        setAlignment(Qt::AlignCenter);
        setVariant(v);
    }

    void setVariant(Variant v)
    {
        static const char* kNames[] = { "album", "brand" };
        setProperty("variant", QString(kNames[static_cast<int>(v)]));
        if (auto* s = style()) { s->unpolish(this); s->polish(this); }
    }
};
