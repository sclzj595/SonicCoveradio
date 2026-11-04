#pragma once

#include "ui/widgets/SCCard.h"

#include <QLabel>

class ThemeManager;

/**
 * @brief 快捷入口卡片（首页 4 张快捷功能入口）
 *
 * 职责：
 *  - 内部布局在构造时一次性创建（icon + label + title + sub）
 *  - 通过 setEntry() 更新数据，避免反复 new/delete
 *
 * 数据完全静态（4 张卡片初始化一次后不再变化），主要价值：
 *  - 统一 Card 抽象，降低 HomeWidget 复杂度
 *  - 后续若需支持动态快捷入口可平滑迁移
 */
class SCQuickCard : public SCCard
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SCQuickCard)

public:
    explicit SCQuickCard(ThemeManager* themeManager, QWidget* parent = nullptr);
    ~SCQuickCard() override = default;

    /// 设置快捷入口数据
    /// @param iconSvg  SVG 图标资源路径
    /// @param label    顶部小标签（如"我的歌单"）
    /// @param title    标题（如"歌单库"）
    /// @param sub      副标题（如"管理你的音乐收藏"）
    /// @param pageIndex 点击时导航到的页面索引
    void setEntry(const QString& iconSvg, const QString& label,
                  const QString& title, const QString& sub, int pageIndex);

private:
    void buildUi();

    ThemeManager* m_themeManager;
    QLabel* m_iconLabel = nullptr;
    QLabel* m_labelLabel = nullptr;
    QLabel* m_titleLabel = nullptr;
    QLabel* m_subLabel   = nullptr;
};
