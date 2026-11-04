#include "SCVinylWidget.h"
#include "core/theme/ThemeManager.h"
#include <algorithm>

SCVinylWidget::SCVinylWidget(ThemeManager* themeManager, QWidget* parent)
    : QWidget(parent)
    , m_themeManager(themeManager)
{
    setObjectName("scVinyl");
    setAttribute(Qt::WA_StyledBackground, false);
    setMinimumSize(180, 180);

    m_timer = new QTimer(this);
    m_timer->setInterval(33);
    m_accelCurve = new QEasingCurve(QEasingCurve::InOutCubic);
    m_decelCurve = new QEasingCurve(QEasingCurve::OutCubic);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        if (m_isAccelerating) {
            m_accelProgress += 1.0 / kAccelFrames;
            m_speed = kTargetSpeed * m_accelCurve->valueForProgress(m_accelProgress);
            if (m_accelProgress >= 1.0) {
                m_isAccelerating = false;
                m_speed = kTargetSpeed;
            }
        } else if (m_isDecelerating) {
            m_accelProgress += 1.0 / kDecelFrames;
            m_speed = kTargetSpeed * (1.0 - m_decelCurve->valueForProgress(m_accelProgress));
            if (m_accelProgress >= 1.0) {
                m_isDecelerating = false;
                m_speed = 0.0;
            }
        }

        const bool hasActivity = m_spinning || m_speed > 0 || m_isAccelerating || m_isDecelerating;
        if (!hasActivity) {
            m_timer->stop();
            return;
        }

        if (m_spinning || m_speed > 0) {
            m_angle = (m_angle + static_cast<int>(m_speed)) % 360;
            m_breathPhase += m_breathSpeed;
        }
        update();
    });

    if (m_themeManager) {
        connect(m_themeManager, &ThemeManager::themeChanged,
                this, [this](const QString&) { update(); });
    }
}

void SCVinylWidget::setSpinning(bool on)
{
    if (m_spinning == on) return;
    m_spinning = on;

    if (on) {
        m_isDecelerating = false;
        m_isAccelerating = true;
        m_accelProgress = 0.0;
        if (!m_timer->isActive()) {
            m_timer->start();
        }
    } else {
        m_isAccelerating = false;
        m_isDecelerating = true;
        m_accelProgress = 0.0;
    }
}

void SCVinylWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    drawVinyl(p);
}

void SCVinylWidget::drawVinyl(QPainter& p)
{
    const int sz = (std::min)(width(), height());
    const QPointF c = rect().center();

    double breathScale = kBreathMinScale + (kBreathMaxScale - kBreathMinScale) * (1.0 + cos(m_breathPhase)) / 2.0;

    p.save();
    p.translate(c);
    p.scale(breathScale, breathScale);
    p.rotate(m_angle);
    p.translate(-sz / 2.0, -sz / 2.0);

    // 黑胶主体（径向渐变，颜色从 ThemeManager 取）
    QRadialGradient rg(QPointF(sz / 2.0, sz / 2.0), sz / 2.0);
    QColor bgDark    = m_themeManager->token("bg");
    QColor bgElevated= m_themeManager->token("bg.elevated");
    if (!bgDark.isValid())    bgDark = QColor(13, 13, 18);
    if (!bgElevated.isValid()) bgElevated = QColor(34, 34, 40);
    rg.setColorAt(0.0,  bgElevated.darker(150));
    rg.setColorAt(0.18, bgElevated.darker(120));
    rg.setColorAt(0.5,  bgDark);
    rg.setColorAt(1.0,  bgDark.darker(120));
    p.setBrush(rg);
    p.setPen(Qt::NoPen);
    p.drawEllipse(0, 0, sz, sz);

    // 同心纹理（白色低透明）
    p.setPen(QPen(QColor(255, 255, 255, 8), 1));
    for (int r = 30; r < sz / 2; r += 8) {
        p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), r, r);
    }

    // 中心标签（品牌双色渐变，对齐 Vue 端 linear-gradient(135deg, #FF6B35, #A855F7)）
    QColor orange = m_themeManager->token("brand.orange");
    QColor purple = m_themeManager->token("brand.purple");
    if (!orange.isValid()) orange = QColor("#ff6b35");
    if (!purple.isValid()) purple = QColor("#a855f7");
    const double centerR = 12.0;
    QLinearGradient cg(QPointF(sz / 2.0 - centerR, sz / 2.0 - centerR),
                       QPointF(sz / 2.0 + centerR, sz / 2.0 + centerR));
    cg.setColorAt(0.0, orange);
    cg.setColorAt(1.0, purple);
    p.setBrush(cg);
    p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), centerR, centerR);

    // 中心孔（Vue 端 18px白圆 + 黑内圈）
    const double spindleRadius = sz / 8.0;   // ~22.5px on 180px disc
    QColor text = m_themeManager->token("text");
    QColor bg = m_themeManager->token("bg");
    if (!text.isValid()) text = QColor(255, 255, 255);
    if (!bg.isValid()) bg = QColor(13, 13, 18);
    p.setBrush(QColor(text.red(), text.green(), text.blue(), 60));   // 主题色底
    p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), spindleRadius, spindleRadius);
    p.setBrush(QColor(bg.red(), bg.green(), bg.blue(), 200));        // 主题背景内圈
    p.drawEllipse(QPointF(sz / 2.0, sz / 2.0), spindleRadius * 0.4, spindleRadius * 0.4);

    p.restore();
}

void SCVinylWidget::hideEvent(QHideEvent*)
{
    m_timer->stop();
}

void SCVinylWidget::showEvent(QShowEvent*)
{
    if (m_spinning || m_isAccelerating || m_isDecelerating || m_speed > 0) {
        m_timer->start();
    }
}
