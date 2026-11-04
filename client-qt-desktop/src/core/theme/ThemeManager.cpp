#include "ThemeManager.h"
#include "utils/Logger.hpp"
#include "ui/widgets/NoFocusRectStyle.h"

#include <QApplication>
#include <QFile>
#include <QStyle>
#include <QStyleFactory>
#include <QWidget>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QPainter>
#include <QPixmap>

ThemeManager::ThemeManager(QObject* parent)
    : QObject(parent)
{
    // ★ NoFocusRectStyle 设置一次，使用 QStyleFactory 创建独立 base style
    //   避免 QApplication::setStyle() 内部 delete 旧 style 导致 QProxyStyle
    //   baseStyle 悬空指针（主题切换时不再重建 NoFocusRectStyle）
    const auto keys = QStyleFactory::keys();  // ["windowsvista", "Windows", "Fusion"]
    QString styleKey = keys.contains("windowsvista") ? "windowsvista"
                     : keys.contains("Fusion") ? "Fusion" : keys.first();
    QStyle* base = QStyleFactory::create(styleKey);
    if (base) {
        QApplication::setStyle(new NoFocusRectStyle(base));
    }

    // 初始化默认主题令牌并立即应用 QSS
    loadTokens(m_theme);
    QString qss = loadQss(m_theme);
    applyQss(qss);
    LOG_INFO("[ThemeManager]" << "initialized with theme:" << m_theme
             << "QSS length:" << qss.size() << "style base:" << styleKey);
}

QString ThemeManager::loadQss(const QString& name) const
{
    QFile f(":/theme/theme-" + name + ".qss");
    if (f.open(QFile::ReadOnly | QFile::Text)) {
        QString qss = f.readAll();
        f.close();

        // ★ 令牌替换：将 {{radius.xxx}} 模板占位符替换为实际像素值
        //   Qt QSS 不支持 {{}} 模板语法，必须在加载时替换。
        //   令牌值源：res/theme/tokens.scss.json → radius.*
        static const QHash<QString, QString> radiusTokens = {
            {"{{radius.xs}}",   "4px"},
            {"{{radius.sm}}",   "8px"},
            {"{{radius.md}}",   "12px"},
            {"{{radius.lg}}",   "16px"},
            {"{{radius.xl}}",   "24px"},
            {"{{radius.pill}}", "999px"},
        };
        for (auto it = radiusTokens.begin(); it != radiusTokens.end(); ++it) {
            qss.replace(it.key(), it.value());
        }
        return qss;
    }
    LOG_WARN("[ThemeManager]" << "QSS file not found: theme-" << name << ".qss");
    return {};
}

void ThemeManager::applyQss(const QString& qss)
{
    qApp->setStyleSheet(qss);
}

namespace {

// 解析 #RRGGBB 或 rgba(r,g,b,a) 格式的颜色字符串
QColor parseColor(const QString& s)
{
    QString t = s.trimmed();
    if (t.startsWith('#')) {
        return QColor(t);
    }
    if (t.startsWith("rgba", Qt::CaseInsensitive)) {
        // rgba(255, 255, 255, 0.045) → 提取 4 个数
        QRegularExpression re("rgba\\s*\\(\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*([\\d.]+)\\s*\\)",
                              QRegularExpression::CaseInsensitiveOption);
        auto m = re.match(t);
        if (m.hasMatch()) {
            return QColor(m.captured(1).toInt(), m.captured(2).toInt(),
                          m.captured(3).toInt(), int(m.captured(4).toDouble() * 255));
        }
    }
    if (t.startsWith("rgb", Qt::CaseInsensitive)) {
        QRegularExpression re("rgb\\s*\\(\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*\\)",
                              QRegularExpression::CaseInsensitiveOption);
        auto m = re.match(t);
        if (m.hasMatch()) {
            return QColor(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
        }
    }
    return QColor(t);
}

} // namespace

void ThemeManager::loadTokens(const QString& themeName)
{
    // 设计令牌（与 res/theme/tokens.scss.json 对齐，与 Vue 端 1:1）
    // 这里用硬编码作为运行时兜底（编译期常量），QSS 文件由 tokens.scss.json 生成
    m_tokens.clear();

    // 品牌色（双主题共用）
    m_tokens["brand.orange"] = QColor("#ff6b35");
    m_tokens["brand.purple"] = (themeName == "dark") ? QColor("#a855f7") : QColor("#9333ea");

    if (themeName == "dark") {
        m_tokens["bg"]            = QColor("#0a0710");
        m_tokens["bg.elevated"]   = QColor("#14101c");
        m_tokens["surface"]       = QColor(255, 255, 255, 12);   // 0.045 * 255 ≈ 12
        m_tokens["surface.strong"]= QColor(255, 255, 255, 18);   // 0.07
        m_tokens["surface.border"]= QColor(255, 255, 255, 23);   // 0.09
        m_tokens["text"]          = QColor("#f5f2fa");
        m_tokens["text.muted"]    = QColor("#a39bb0");
        m_tokens["text.dim"]      = QColor("#6b6478");
        m_tokens["accent"]        = QColor("#ff6b35");
        m_tokens["accent.soft"]   = QColor(255, 107, 53, 41);    // 0.16
        m_tokens["purple.soft"]   = QColor(168, 85, 247, 46);    // 0.18
        m_tokens["border"]        = QColor(255, 255, 255, 20);   // 0.08
        m_tokens["divider"]       = QColor(255, 255, 255, 35);   // 0.14
    } else {
        m_tokens["bg"]            = QColor("#f6f3fb");
        m_tokens["bg.elevated"]   = QColor("#ffffff");
        m_tokens["surface"]       = QColor(255, 255, 255, 184);  // 0.72
        m_tokens["surface.strong"]= QColor(255, 255, 255, 224);  // 0.88
        m_tokens["surface.border"]= QColor(28, 16, 50, 20);      // 0.08
        m_tokens["text"]          = QColor("#1a1320");
        m_tokens["text.muted"]    = QColor("#5a5266");
        m_tokens["text.dim"]      = QColor("#8a8295");
        m_tokens["accent"]        = QColor("#ff6b35");
        m_tokens["accent.soft"]   = QColor(255, 107, 53, 31);    // 0.12
        m_tokens["purple.soft"]   = QColor(147, 51, 234, 31);    // 0.12
        m_tokens["border"]        = QColor(28, 16, 50, 26);      // 0.10
        m_tokens["divider"]       = QColor(28, 16, 50, 40);      // 0.16
    }
}

QColor ThemeManager::defaultIconColor() const
{
    // 默认图标色跟随主题文本主色，与 Vue 中按钮/图标的 currentColor 行为一致
    return token("text");
}

QIcon ThemeManager::svgIcon(const QString& resourcePath, const QSize& size, const QColor& overrideColor)
{
    const QColor color = overrideColor.isValid() ? overrideColor : defaultIconColor();
    const QString key = QString("%1:%2x%3:%4").arg(resourcePath).arg(size.width()).arg(size.height()).arg(color.name());

    auto it = m_iconCache.find(key);
    if (it != m_iconCache.end()) {
        return it.value();
    }

    QFile f(resourcePath);
    if (!f.open(QIODevice::ReadOnly)) {
        LOG_WARN("[ThemeManager]" << "SVG icon not found:" << resourcePath);
        return QIcon();
    }
    QString svg = QString::fromUtf8(f.readAll());
    f.close();

    // 将 SVG 中的 currentColor 替换为当前主题图标色
    svg.replace("currentColor", color.name(QColor::HexRgb), Qt::CaseInsensitive);

    // 按 2x 渲染以支持高 DPI，再通过 setDevicePixelRatio 缩放
    const QSize renderSize = size * 2;
    QPixmap pixmap(renderSize);
    pixmap.fill(Qt::transparent);

    QSvgRenderer renderer(svg.toUtf8());
    if (!renderer.isValid()) {
        LOG_WARN("[ThemeManager]" << "failed to parse SVG:" << resourcePath);
        return QIcon();
    }

    QPainter p(&pixmap);
    renderer.render(&p, QRectF(QPointF(0, 0), renderSize));
    p.end();

    pixmap.setDevicePixelRatio(2);
    QIcon icon(pixmap);
    m_iconCache.insert(key, icon);
    return icon;
}

void ThemeManager::clearSvgIconCache()
{
    m_iconCache.clear();
}

void ThemeManager::refreshTopWidgets()
{
    // 对每个顶层窗口及其子 widget 触发 unpolish + polish，让 QSS 重新求值
    for (QWidget* top : QApplication::topLevelWidgets()) {
        if (!top) continue;
        QStyle* s = top->style();
        // 递归刷新：top 自身 + 所有子 widget
        const auto widgets = top->findChildren<QWidget*>();
        s->unpolish(top);
        s->polish(top);
        for (QWidget* w : widgets) {
            s->unpolish(w);
            s->polish(w);
        }
        top->update();
        top->repaint();
    }
}

void ThemeManager::setTheme(const QString& name)
{
    if (name != "dark" && name != "light") {
        LOG_WARN("[ThemeManager]" << "unknown theme:" << name);
        return;
    }
    if (m_theme == name) return;

    m_theme = name;
    loadTokens(m_theme);                       // 先刷新令牌，让监听者拿到新色值
    clearSvgIconCache();                       // 清空图标缓存，下次 svgIcon() 按新主题渲染
    QString qss = loadQss(m_theme);
    applyQss(qss);                             // 应用新 QSS
    refreshTopWidgets();                       // 触发所有 widget 重新求值样式
    // ★ NoFocusRectStyle 已在构造函数中设置，qApp->setStyleSheet 不会重置 QStyle，
    //   主题切换时不需要重建。旧代码导致 baseStyle 悬空指针。
    LOG_INFO("[ThemeManager]" << "theme switched to" << m_theme);
    emit themeChanged(m_theme);                // 通知自定义绘制组件（如 SCVinylWidget）重绘
}

void ThemeManager::toggle()
{
    setTheme(m_theme == "dark" ? "light" : "dark");
}

QColor ThemeManager::token(const QString& key) const
{
    auto it = m_tokens.constFind(key);
    if (it != m_tokens.constEnd()) {
        return it.value();
    }
    LOG_WARN("[ThemeManager]" << "token not found:" << key);
    return QColor();
}

int ThemeManager::radiusToken(const QString& key) const
{
    // 圆角半径令牌（与 res/theme/tokens.scss.json → radius.* 对齐）
    // 6 种标准令牌: xs(4) → sm(8) → md(12) → lg(16) → xl(24) → pill(999)
    static const QHash<QString, int> radiusMap = {
        {"xs",   4},
        {"sm",   8},
        {"md",   12},
        {"lg",   16},
        {"xl",   24},
        {"pill", 999},
    };
    auto it = radiusMap.constFind(key);
    if (it != radiusMap.constEnd()) {
        return it.value();
    }
    LOG_WARN("[ThemeManager]" << "radiusToken not found:" << key);
    return 0;
}

ThemeManager::~ThemeManager() = default;
