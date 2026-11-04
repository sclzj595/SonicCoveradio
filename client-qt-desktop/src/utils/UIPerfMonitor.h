#pragma once

#include <QElapsedTimer>
#include <qglobal.h>

/**
 * @brief UI 性能诊断工具 — 从 MainWindow 中拆出的独立类
 *
 * 拦截 showEvent / paintEvent / layout requests / polish events，
 * 统计帧耗时、布局刷新次数，用于发现首帧渲染风暴等问题。
 *
 * 用法：
 *   1. 在构造函数前调用 startCtorTimer()
 *   2. 在 showEvent 中调用 logFirstShow()
 *   3. 在 paintEvent 中调用 logFrame(costNs)
 *   4. 在 event() 中调用 countLayoutPolish(event)
 *   5. 每50帧自动输出统计摘要
 */
class UIPerfMonitor
{
public:
    /// 标记构造开始（在构造函数首行调用）
    void startCtorTimer() { m_showTimer.start(); }

    /// 从 startCtorTimer() 到当前的毫秒数
    qint64 elapsedFromCtor() const { return m_showTimer.elapsed(); }

    /// 首次 showEvent 时调用，输出从构造到显示的耗时
    void logFirstShow(qint64 elapsedFromCtor) {
        if (!m_firstShowLogged) {
            m_firstShowLogged = true;
            qInfo("[MainWindow::showEvent] first show, elapsed since ctor = %lld ms",
                  elapsedFromCtor);
        }
    }
    bool firstShowLogged() const { return m_firstShowLogged; }

    /// 每帧在 paintEvent 中调用，自动统计
    void logFrame(qint64 costNs) {
        m_paintCount++;
        m_totalPaintNs += costNs;

        // 每50帧输出一次统计摘要
        if (m_paintCount % 50 == 0) {
            qint64 avgUs = m_totalPaintNs / m_paintCount / 1000;
            qDebug("[MainWindow::paintEvent] #%d avg=%lld us total=%lld ms "
                   "layoutRequests=%d polishRequests=%d",
                   m_paintCount, avgUs, m_totalPaintNs / 1000000,
                   m_layoutCount, m_polishCount);
        }

        // 输出前10帧详细耗时 + 慢帧（>16ms）
        if (m_paintCount <= 10 || costNs > 16'000'000) {
            qDebug("[MainWindow::paintEvent] #%d cost=%lld us%s",
                   m_paintCount, costNs / 1000,
                   costNs > 16'000'000 ? " [SLOW]" : "");
        }
    }

    /// 在 event() 中调用，统计 LayoutRequest 和 Polish 事件
    void countLayoutPolish(QEvent::Type type) {
        switch (type) {
        case QEvent::LayoutRequest: m_layoutCount++; break;
        case QEvent::Polish:        m_polishCount++; break;
        default: break;
        }
    }

    /// 开始计帧（在 paintEvent 首行调用）
    void startFrame() { m_paintTimer.start(); }
    /// 结束计帧（在 paintEvent 末行调用），自动触发 logFrame
    void endFrame() { logFrame(m_paintTimer.nsecsElapsed()); }

private:
    QElapsedTimer m_showTimer;
    QElapsedTimer m_paintTimer;
    bool m_firstShowLogged = false;
    int  m_paintCount = 0;
    qint64 m_totalPaintNs = 0;
    int  m_layoutCount = 0;
    int  m_polishCount = 0;
};
