#pragma once

#include <QPushButton>
#include <QStyle>

/**
 * @brief 导航项组件（SonicCoveradio 公共组件）
 *
 * 职责：
 *  - 顶部/侧边导航条的单个项
 *  - 通过 current 属性控制激活态（QSS [current="true"] 接管样式）
 *  - 发射 activated() 信号通知点击
 *
 * 用法：
 *  auto* item = new SCNavigationItem("首页", parent);
 *  connect(item, &SCNavigationItem::activated, this, [this](){ ... });
 *  item->setCurrent(true);
 */
class SCNavigationItem : public QPushButton
{
    Q_OBJECT
public:
    explicit SCNavigationItem(const QString& text, QWidget* parent = nullptr)
        : QPushButton(text, parent)
    {
        setObjectName("scNavItem");
        setCursor(Qt::PointingHandCursor);
        setCheckable(false);
        connect(this, &SCNavigationItem::clicked, this, [this]() { emit activated(); });
    }

    void setCurrent(bool on)
    {
        setProperty("current", on);
        if (auto* s = style()) { s->unpolish(this); s->polish(this); }
    }

    bool isCurrent() const { return property("current").toBool(); }

signals:
    void activated();
};
