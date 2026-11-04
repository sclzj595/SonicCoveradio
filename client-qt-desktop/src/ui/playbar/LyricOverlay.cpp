#include "LyricOverlay.h"
#include "core/lyric/LyricParser.h"
#include "core/theme/ThemeManager.h"
#include <QPainter>
#include <QApplication>
#include <QScreen>
#include <algorithm>

LyricOverlay::LyricOverlay(ThemeManager* themeManager, QWidget* parent)
    : QWidget(parent)
    , m_themeManager(themeManager)
{
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFixedSize(480, 200);

    // 居中屏幕底部
    if (auto* screen = QApplication::primaryScreen()) {
        QRect r = screen->availableGeometry();
        move((r.width() - width()) / 2, r.bottom() - height() - 60);
    }

    // 透明度滑块
    m_opacitySlider = new QSlider(Qt::Horizontal, this);
    m_opacitySlider->setRange(20, 100);
    m_opacitySlider->setValue(m_opacity);
    m_opacitySlider->setFixedWidth(120);
    m_opacitySlider->setVisible(false);
    m_opacitySlider->move(10, height() - 30);
    connect(m_opacitySlider, &QSlider::valueChanged, this, &LyricOverlay::setTransparency);
}

void LyricOverlay::setLyric(const QString& lrcText)
{
    m_lines = LyricParser::parseLrc(lrcText);
    m_currentIndex = -1;
}

void LyricOverlay::setCurrentTime(double seconds)
{
    if (m_lines.isEmpty()) return;
    int idx = LyricParser::findCurrentIndex(m_lines, seconds);
    if (idx != m_currentIndex) {
        m_currentIndex = idx;
        update();
    }
}

void LyricOverlay::setTransparency(int percent)
{
    m_opacity = percent;
    setWindowOpacity(percent / 100.0);
}

void LyricOverlay::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton)
        m_dragPos = e->globalPosition().toPoint() - frameGeometry().topLeft();
    QWidget::mousePressEvent(e);
}

void LyricOverlay::mouseMoveEvent(QMouseEvent* e)
{
    if (e->buttons() & Qt::LeftButton)
        move(e->globalPosition().toPoint() - m_dragPos);
    QWidget::mouseMoveEvent(e);
}

void LyricOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QColor bg = m_themeManager ? m_themeManager->token("surface") : QColor(20, 20, 28, 180);
    if (!bg.isValid()) bg = QColor(20, 20, 28, 180);
    p.setBrush(bg);
    p.setPen(Qt::NoPen);
    int r = m_themeManager ? m_themeManager->radiusToken("lg") : 12;
    p.drawRoundedRect(rect(), r, r);

    if (m_lines.isEmpty()) {
        QColor textDim = m_themeManager ? m_themeManager->token("text.dim") : QColor(160, 160, 170, 100);
        p.setPen(textDim);
        p.setFont(QFont("Microsoft YaHei", 11));
        p.drawText(rect(), Qt::AlignCenter, QString::fromUtf8("暂无歌词"));
        return;
    }

    // 画歌词行
    int centerY = height() / 2;
    int lineH = 36;
    int visible = (height() / lineH) + 2;
    int start = (std::max)(0, m_currentIndex - visible / 2);
    int end = (std::min)(static_cast<int>(m_lines.size()), start + visible);

    QColor accent = m_themeManager ? m_themeManager->token("brand.orange") : QColor("#F08A60");
    QColor text = m_themeManager ? m_themeManager->token("text") : QColor(255, 255, 255);
    QColor textDim = m_themeManager ? m_themeManager->token("text.dim") : QColor(160, 160, 180);

    for (int i = start; i < end; ++i) {
        int y = centerY + (i - m_currentIndex) * lineH;
        if (y < -lineH || y > height() + lineH) continue;

        bool isActive = (i == m_currentIndex);
        QColor color = isActive ? accent : QColor(textDim.red(), textDim.green(), textDim.blue(), isActive ? 255 : 120);
        int fontSize = isActive ? 16 : 12;

        p.setPen(color);
        QFont f("Microsoft YaHei", fontSize);
        f.setBold(isActive);
        p.setFont(f);
        p.drawText(QRect(20, y, width() - 40, lineH), Qt::AlignCenter, m_lines[i].text);
    }
}
