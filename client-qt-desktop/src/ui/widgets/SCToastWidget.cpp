#include "SCToastWidget.h"
#include "core/theme/ThemeManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <QStyle>
#include <QGuiApplication>
#include <QScreen>

SCToastWidget::SCToastWidget(QWidget* parent)
    : QWidget(parent, Qt::ToolTip | Qt::FramelessWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(16, 12, 20, 12);
    root->setSpacing(10);

    m_icon = new QLabel;
    m_icon->setObjectName("toastIcon");
    m_icon->setAlignment(Qt::AlignCenter);
    m_icon->setFixedSize(20, 20);
    root->addWidget(m_icon);

    m_text = new QLabel;
    m_text->setObjectName("toastText");
    m_text->setWordWrap(true);
    m_text->setMaximumWidth(320);
    root->addWidget(m_text);

    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    connect(m_hideTimer, &QTimer::timeout, this, &SCToastWidget::startHideTimer);
}

SCToastWidget::~SCToastWidget() = default;

SCToastWidget& SCToastWidget::instance()
{
    static SCToastWidget w;
    return w;
}

void SCToastWidget::showMessage(const QString& text, Type type, int ms)
{
    m_queue.enqueue({text, type, ms});
    if (!m_showing) processQueue();
}

void SCToastWidget::info(const QString& text, int ms)    { instance().showMessage(text, Type::Info, ms); }
void SCToastWidget::success(const QString& text, int ms) { instance().showMessage(text, Type::Success, ms); }
void SCToastWidget::warning(const QString& text, int ms) { instance().showMessage(text, Type::Warning, ms); }
void SCToastWidget::error(const QString& text, int ms)   { instance().showMessage(text, Type::Error, ms); }

void SCToastWidget::processQueue()
{
    if (m_queue.isEmpty()) { m_showing = false; return; }
    m_showing = true;

    auto item = m_queue.dequeue();
    m_text->setText(item.text);
    m_icon->setText(typeIcon(item.type));

    // ★ 图标颜色通过动态 property 设置，由 QSS [type="xxx"] 选择器接管样式
    //    SCToastWidget 的容器样式（background/border/border-radius）在 QSS 文件中定义
    QString typeName;
    switch (item.type) {
    case Type::Success: typeName = "success"; break;
    case Type::Warning: typeName = "warning"; break;
    case Type::Error:   typeName = "error";   break;
    default:            typeName = "info";    break;
    }
    setProperty("type", typeName);
    style()->unpolish(this);
    style()->polish(this);

    adjustSize();

    // 居中显示在屏幕顶部
    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen) {
        QRect geo = screen->availableGeometry();
        move(geo.center().x() - width() / 2, geo.top() + 60);
    }

    show();
    raise();

    // 淡入
    if (!m_anim) m_anim = new QPropertyAnimation(this, "windowOpacity", this);
    m_anim->stop();
    m_anim->setDuration(200);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_anim->start();

    m_hideTimer->start(item.ms);
}

void SCToastWidget::startHideTimer()
{
    // 淡出
    if (!m_anim) m_anim = new QPropertyAnimation(this, "windowOpacity", this);
    m_anim->stop();
    m_anim->setDuration(200);
    m_anim->setStartValue(windowOpacity());
    m_anim->setEndValue(0.0);
    m_anim->setEasingCurve(QEasingCurve::InCubic);
    connect(m_anim, &QPropertyAnimation::finished, this, [this]() {
        hide();
        processQueue();
    }, Qt::UniqueConnection);
    m_anim->start();
}

QString SCToastWidget::typeIcon(Type t) const
{
    switch (t) {
    case Type::Success: return QString::fromUtf8("\xE2\x9C\x93");
    case Type::Warning: return "!";
    case Type::Error:   return QString::fromUtf8("\xE2\x9C\x95");
    default:            return "i";
    }
}

ThemeManager* SCToastWidget::s_themeManager = nullptr;

void SCToastWidget::paintEvent(QPaintEvent* e)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    QColor bg = s_themeManager ? s_themeManager->token("bg.elevated") : QColor();
    if (!bg.isValid()) bg = QColor(30, 24, 42, 220);
    p.setBrush(bg);
    int r = s_themeManager ? s_themeManager->radiusToken("md") : 8;
    p.drawRoundedRect(rect(), r, r);
    QWidget::paintEvent(e);
}
