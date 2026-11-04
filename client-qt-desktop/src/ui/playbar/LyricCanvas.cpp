#include "LyricCanvas.h"
#include "core/theme/ThemeManager.h"
#include "utils/Logger.hpp"

#include <QPainter>
#include <QPaintEvent>
#include <QMouseEvent>
#include <QTextLayout>
#include <QtMath>
#include <algorithm>

LyricCanvas::LyricCanvas(ThemeManager* themeManager, QWidget* parent)
    : QWidget(parent)
    , m_themeManager(themeManager)
{
    setObjectName("lyricCanvas");
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_StyledBackground, true);
    setAttribute(Qt::WA_OpaquePaintEvent, false);

    applyTheme();

    m_breathTimer = new QTimer(this);
    m_breathTimer->setInterval(kBreathInterval);
    connect(m_breathTimer, &QTimer::timeout, this, &LyricCanvas::onBreathTick);

    if (m_themeManager) {
        connect(m_themeManager, &ThemeManager::themeChanged,
                this, &LyricCanvas::applyTheme);
    }
}

LyricCanvas::~LyricCanvas() = default;

// ========== 公开接口 ==========

void LyricCanvas::setLyricLines(const QList<LyricLine>& lines)
{
    LOG_INFO("[LyricCanvas::setLyricLines] lines=" << lines.size());
    if (lines.size() == m_lines.size() && lines.isEmpty() == m_lines.isEmpty()) {
        bool same = true;
        for (int i = 0; i < lines.size() && same; ++i) {
            if (lines[i].text != m_lines[i].text || !qFuzzyCompare(lines[i].time, m_lines[i].time)) {
                same = false;
            }
        }
        if (same) return;
    }
    m_lines = lines;
    m_currentLine = lines.isEmpty() ? -1 : 0;
    m_cacheDirty = true;
    m_layoutCache.clear();
    update();
}

void LyricCanvas::setCurrentLine(int line)
{
    if (line == m_currentLine) return;
    LOG_INFO("[LyricCanvas::setCurrentLine] line=" << line << " total=" << m_lines.size());
    m_currentLine = line;
    m_cacheDirty = true;
    m_glowCacheDirty = true;
    m_layoutCache.clear();
    update();
}

double LyricCanvas::currentLineYCenter() const
{
    if (m_currentLine < 0 || m_currentLine >= m_layoutCache.size())
        return 0.0;
    return m_layoutCache[m_currentLine].textRect.center().y();
}

void LyricCanvas::setProgress(double currentTimeSec)
{
    m_progressSec = currentTimeSec;
}

void LyricCanvas::setPlaying(bool playing)
{
    if (playing == m_isPlaying) return;
    m_isPlaying = playing;
    if (playing && isVisible() && m_currentLine >= 0)
        m_breathTimer->start();
    else
        m_breathTimer->stop();
}

void LyricCanvas::applyTheme()
{
    QColor accent = m_themeManager ? m_themeManager->token("brand.orange") : QColor(255, 107, 53);
    m_colorAccent = accent;

    QColor text = m_themeManager ? m_themeManager->token("text") : QColor(245, 245, 247);
    m_colorText = text;

    m_colorTextDim = m_colorText;
    m_colorTextDim.setAlphaF(0.35);

    m_fontActive = QFont("Microsoft YaHei UI", kActiveFontPx, QFont::DemiBold);
    m_fontNear   = QFont("Microsoft YaHei UI", kNearFontPx);
    m_fontOther  = QFont("Microsoft YaHei UI", kOtherFontPx);

    m_cacheDirty = true;
    m_layoutCache.clear();
    update();
}

// ========== 绘制 ==========

void LyricCanvas::paintEvent(QPaintEvent* e)
{
    Q_UNUSED(e)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    if (m_lines.isEmpty()) return;

    if (m_cacheDirty || m_cache.size() != size() * devicePixelRatioF())
        rebuildCache();

    p.drawPixmap(0, 0, m_cache);

    if (m_currentLine >= 0 && m_currentLine < m_layoutCache.size()) {
        const LineLayout& layout = m_layoutCache[m_currentLine];
        p.save();

        // 1. 绘制预渲染的外发光层
        if (!m_glowCache.isNull()) {
            p.drawPixmap(layout.textRect.topLeft().toPoint(), m_glowCache);
        }

        // 2. 绘制呼吸主文本（仅改变透明度）
        double breathOp = kBreathOpMin + (kBreathOpMax - kBreathOpMin) * (qSin(m_breathPhase) * 0.5 + 0.5);
        QColor activeColor = m_colorAccent;
        activeColor.setAlphaF(breathOp);
        p.setPen(activeColor);

        QFont f = m_fontActive;
        f.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
        p.setFont(f);

        QString displayText = "♪ " + m_lines[m_currentLine].text;
        int flags = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;
        p.drawText(layout.textRect, flags, displayText);

        // 3. 绘制翻译文本（在原词下方，更小字号，淡色）
        const QString& trans = m_lines[m_currentLine].translation;
        if (!trans.isEmpty()) {
            QFont transFont("Microsoft YaHei UI", 14);
            transFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.6);
            p.setFont(transFont);
            QColor transColor = m_colorText;
            transColor.setAlphaF(0.7);
            p.setPen(transColor);

            QRectF transRect(layout.textRect.left(), 
                            layout.textRect.bottom() + 4,
                            layout.textRect.width(),
                            layout.textRect.height() * 0.6);
            p.drawText(transRect, flags, trans);
        }

        p.restore();
    }
}

void LyricCanvas::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    m_cacheDirty = true;
    m_layoutCache.clear();
}

void LyricCanvas::mousePressEvent(QMouseEvent* e)
{
    for (int i = 0; i < m_layoutCache.size() && i < m_lines.size(); ++i) {
        if (m_layoutCache[i].drawRect.contains(e->pos())) {
            emit seekRequested(m_lines[i].time);
            return;
        }
    }
}

// ========== 核心布局逻辑 ==========

void LyricCanvas::rebuildCache()
{
    if (m_lines.isEmpty()) return;

    const int W = (std::max)(1, width());
    const int H = (std::max)(1, height());
    
    // 【修复高清屏模糊】引入 Device Pixel Ratio
    qreal dpr = devicePixelRatioF();
    m_cache = QPixmap(W * dpr, H * dpr);
    m_cache.setDevicePixelRatio(dpr);
    m_cache.fill(Qt::transparent);

    QPainter p(&m_cache);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);

    m_layoutCache.clear();
    m_layoutCache.resize(m_lines.size());

    // ==================== 参数调优区 ====================
    const double LINE_SPACING = 1.42;      // 关键：增大行间距
    const double ACTIVE_EXTRA = 32.0;
    const double NEAR_EXTRA   = 14.0;
    const double INACTIVE_PADDING = 20.0;

    QList<double> lineHeights(m_lines.size());
    QList<double> textHeights(m_lines.size());

    for (int i = 0; i < m_lines.size(); ++i) {
        bool isActive = (i == m_currentLine);
        int dist = m_currentLine >= 0 ? qAbs(i - m_currentLine) : 100;
        bool isNear = (dist > 0 && dist <= 3);

        QFont f = isActive ? m_fontActive : (isNear ? m_fontNear : m_fontOther);
        if (isActive) f.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);

        // 【修复重叠】计算高度时，当前活动行的文本必须带上 "♪ " 前缀，保持高度一致
        QString textToLayout = isActive ? ("♪ " + m_lines[i].text) : m_lines[i].text;

        QTextLayout layout(textToLayout, f);
        layout.beginLayout();
        qreal textH = 0.0;
        while (true) {
            QTextLine line = layout.createLine();
            if (!line.isValid()) break;
            line.setLineWidth(W - 32);
            line.setPosition(QPointF(0, textH));
            textH += line.height();
        }
        layout.endLayout();

        textHeights[i] = textH;

        double h = textH;
        if (isActive) h += ACTIVE_EXTRA;
        else if (isNear) h += NEAR_EXTRA;
        else h += INACTIVE_PADDING;

        h = (std::max)(h, f.pointSizeF() * LINE_SPACING);
        lineHeights[i] = h;
    }

    // 居中当前行
    double targetCenterY = H * 0.46;
    double currentYOffset = 0.0;
    if (m_currentLine >= 0 && m_currentLine < m_lines.size()) {
        for (int i = 0; i < m_currentLine; ++i)
            currentYOffset += lineHeights[i];
        currentYOffset += lineHeights[m_currentLine] * 0.5;
    }

    double baseY = targetCenterY - currentYOffset;
    double yCursor = baseY;

    for (int i = 0; i < m_lines.size(); ++i) {
        bool isActive = (i == m_currentLine);
        int dist = m_currentLine >= 0 ? qAbs(i - m_currentLine) : 100;
        bool isNear = (dist > 0 && dist <= 3);

        double h = lineHeights[i];
        double textH = textHeights[i];

        if (yCursor + h < 0 || yCursor > H) {
            yCursor += h;
            continue;
        }

        double textTop = yCursor + (isActive ? 14.0 : 6.0);

        QRectF drawRect(16, yCursor, W - 32, h);
        QRectF textRect(16, textTop, W - 32, textH);

        m_layoutCache[i].drawRect = drawRect;
        m_layoutCache[i].textRect = textRect;
        m_layoutCache[i].totalHeight = h;
        m_layoutCache[i].fontSize = isActive ? kActiveFontPx : (isNear ? kNearFontPx : kOtherFontPx);

        // 【关键改动】如果是当前活跃行，直接跳过在 Pixmap 缓存中的绘制
        // 活动行将由 paintEvent 实时绘制，以此避免重叠、锯齿和双重前缀 bug
        if (isActive) {
            yCursor += h;
            continue; 
        }

        int flags = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;
        if (isNear) {
            p.setFont(m_fontNear);
            QColor c = m_colorText;
            c.setAlphaF(kNearOpacity);
            p.setPen(c);
            p.drawText(textRect, flags, m_lines[i].text);
        }
        else {
            p.setFont(m_fontOther);
            p.setPen(m_colorTextDim);
            p.drawText(textRect, flags, m_lines[i].text);
        }

        yCursor += h;
    }

    // ★ 预渲染当前活动行的外发光层（只在 glowCacheDirty 时生成）
    if (m_glowCacheDirty && m_currentLine >= 0 && m_currentLine < m_lines.size()) {
        const LineLayout& activeLayout = m_layoutCache[m_currentLine];
        const QString& activeText = "♪ " + m_lines[m_currentLine].text;
        
        int glowW = (std::max)(1, static_cast<int>(activeLayout.textRect.width()));
        int glowH = (std::max)(1, static_cast<int>(activeLayout.textRect.height()));
        
        qreal dpr = devicePixelRatioF();
        m_glowCache = QPixmap(glowW * dpr, glowH * dpr);
        m_glowCache.setDevicePixelRatio(dpr);
        m_glowCache.fill(Qt::transparent);
        
        QPainter gp(&m_glowCache);
        gp.setRenderHint(QPainter::Antialiasing);
        gp.setRenderHint(QPainter::TextAntialiasing);
        
        QFont glowFont = m_fontActive;
        glowFont.setLetterSpacing(QFont::AbsoluteSpacing, 0.8);
        gp.setFont(glowFont);
        
        QColor glow = m_colorAccent;
        glow.setAlphaF(0.16);
        gp.setPen(glow);
        
        int flags = Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap;
        QRectF localRect(0, 0, glowW, glowH);
        
        for (int dx = -2; dx <= 2; dx += 2) {
            for (int dy = -2; dy <= 2; dy += 2) {
                if (dx != 0 || dy != 0) {
                    gp.drawText(localRect.translated(dx, dy), flags, activeText);
                }
            }
        }
        
        gp.end();
        m_glowCacheDirty = false;
    } else if (!m_glowCacheDirty && m_currentLine < 0) {
        m_glowCache = QPixmap();
    }

    p.end();
    m_cacheDirty = false;
}

void LyricCanvas::onBreathTick()
{
    m_breathPhase += kBreathSpeed;
    if (m_breathPhase > 2.0 * M_PI)
        m_breathPhase -= 2.0 * M_PI;

    if (m_currentLine >= 0 && m_currentLine < m_layoutCache.size()) {
        QRectF dirty = m_layoutCache[m_currentLine].drawRect.adjusted(-35, -25, 35, 25);
        update(dirty.toRect());
    }
}

void LyricCanvas::hideEvent(QHideEvent*) { m_breathTimer->stop(); }
void LyricCanvas::showEvent(QShowEvent*) { if (m_isPlaying && m_currentLine >= 0) m_breathTimer->start(); }