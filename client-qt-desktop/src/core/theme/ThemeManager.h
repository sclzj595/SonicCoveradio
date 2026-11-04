/**
 * @file ThemeManager.h
 * @brief 主题管理器（单例模式 Singleton）
 *
 * 职责：
 *  - 管理当前主题状态（dark / light）
 *  - 从 Qt 资源系统加载 QSS 样式表并应用到 qApp
 *  - 对外提供 token(key) 查询设计令牌（颜色），供自定义绘制组件取色
 *  - 提供 svgIcon() 动态按主题色渲染 SVG 图标，解决 QSS color 对 QIcon 不重着色的问题
 *  - 主题切换后刷新所有顶层 widget 样式，并发射 themeChanged 信号
 *
 * 设计意图：
 *  - 将主题逻辑从 main.cpp 的全局自由函数收敛为可复用的单例
 *  - token() 机制解决 QPainter 自定义绘制时硬编码颜色值的问题
 *    （如 SCVinylWidget 的 QRadialGradient 颜色随主题切换而变化）
 *  - svgIcon() 机制对齐 Vue 端内联 SVG 的 currentColor 行为，使 Qt 端图标随主题变色
 *  - 颜色令牌源：res/theme/tokens.scss.json，与 Vue 端 1:1 对齐
 *
 * 设计模式：
 *   - Singleton Pattern：全局唯一实例
 *   - Observer Pattern：主题切换时通知所有监听者
 *   - Strategy Pattern：不同主题使用不同的颜色策略
 */

#pragma once

#include <QObject>
#include <QString>
#include <QColor>
#include <QHash>
#include <QIcon>
#include <QSize>

/**
 * @class ThemeManager
 * @brief 主题管理器
 *
 * 核心特性：
 * - 支持 dark / light 两种主题
 * - 颜色令牌系统（token），与 Vue 端 1:1 对齐
 * - SVG 图标动态渲染（支持 currentColor 替换）
 * - 圆角半径令牌系统（radiusToken）
 * - 主题切换信号通知
 */
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数
     * @param parent 父对象
     */
    explicit ThemeManager(QObject* parent = nullptr);

    /** @brief 析构函数 */
    ~ThemeManager() override;

    ThemeManager(const ThemeManager&) = delete;
    ThemeManager& operator=(const ThemeManager&) = delete;

    /** @brief 当前主题名（"dark" 或 "light"） */
    QString currentTheme() const { return m_theme; }

    /**
     * @brief 切换到指定主题并应用 QSS
     * @param name 主题名称（"dark" 或 "light"）
     */
    void setTheme(const QString& name);

    /** @brief 在 dark / light 之间切换 */
    void toggle();

    /**
     * @brief 查询当前主题下的颜色令牌
     * @param key 令牌键名（如 "brand.orange"、"brand.purple"、"bg"、"text"、"accent"）
     * @return QColor，未找到返回 QColor()
     *
     * 供 SCVinylWidget 等使用 QPainter 自定义绘制的组件取色，
     * 避免在 C++ 中硬编码颜色值（违反规范第六条）。
     */
    QColor token(const QString& key) const;

    /**
     * @brief 查询当前设计系统的圆角半径令牌（px）
     * @param key 半径键名（"xs"=4,"sm"=8,"md"=12,"lg"=16,"xl"=24,"pill"=999）
     * @return 半径像素值，未找到返回 0
     *
     * 供 ImersivePlayerWidget、LyricOverlay、SCToastWidget 等
     * 使用 QPainter::drawRoundedRect 的组件取标准半径，
     * 避免 C++ 中硬编码 border-radius 魔法数字。
     * 令牌定义源：res/theme/tokens.scss.json → radius.*
     */
    int radiusToken(const QString& key) const;

    /**
     * @brief 加载按主题色渲染后的 SVG 图标
     * @param resourcePath 资源路径，如 ":/icons/prev.svg"
     * @param size 图标逻辑尺寸
     * @param overrideColor 覆盖颜色；无效时根据当前主题取默认文本色
     * @return 已渲染的 QIcon
     *
     * 背景：Qt 的 QIcon 加载 SVG 时不会自动应用 QSS 的 color，
     * 即使 SVG 使用 currentColor。该函数在渲染前将 currentColor 替换为实际颜色，
     * 从而让图标在深色/浅色主题下都能正确显示。
     */
    QIcon svgIcon(const QString& resourcePath, const QSize& size = QSize(24, 24),
                  const QColor& overrideColor = QColor());

    /** @brief 获取当前主题对应的软件图标路径（资源路径） */
    QString appIconPath() const {
        return QString(":/icon-%1.png").arg(m_theme);
    }

signals:
    /**
     * @brief 主题切换后发射
     * @param themeName 新主题名称（"dark" 或 "light"）
     *
     * QSS 已应用、token 已刷新、图标缓存已清空，监听者可重绘/重载图标。
     */
    void themeChanged(const QString& themeName);

private:
    /**
     * @brief 从资源文件加载 QSS 内容
     * @param name 主题名称
     * @return QSS 内容
     */
    QString loadQss(const QString& name) const;

    /**
     * @brief 将 QSS 应用到全局
     * @param qss QSS 内容
     */
    void applyQss(const QString& qss);

    /**
     * @brief 初始化当前主题的颜色令牌表
     * @param themeName 主题名称
     */
    void loadTokens(const QString& themeName);

    /** @brief 刷新所有顶层 widget 的样式（unpolish + polish） */
    void refreshTopWidgets();

    /** @brief 清空 SVG 图标缓存 */
    void clearSvgIconCache();

    /** @brief 获取默认图标颜色（根据当前主题） */
    QColor defaultIconColor() const;

    QString m_theme = "dark";                      ///< 当前主题名称（默认深色）
    QHash<QString, QColor> m_tokens;               ///< 当前主题颜色令牌表
    QHash<QString, QIcon> m_iconCache;             ///< 当前主题下已渲染的 SVG 图标缓存
};