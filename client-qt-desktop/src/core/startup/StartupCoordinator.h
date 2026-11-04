#pragma once

#include <QObject>
#include <QSet>
#include <QTimer>

/**
 * @brief 启动协调器 — Ready Gate 模式（工业级）
 *
 * 职责：
 *   - 管理应用启动阶段的就绪门控（Gate）
 *   - 各模块（HomeWidget、AudioEngine、LocalSearch 等）就绪后调用 signalReady()
 *   - 所有已注册门控就绪 + 最小展示时间到期 → 发出 allReady()
 *
 * 设计原则：
 *   - 纯状态协调，不依赖任何具体 Widget / Service
 *   - 后续新增启动项只需 registerGate() + signalReady()，不改协调器本身
 *   - 最小展示时间确保入场动画不被跳过
 *
 * 用法：
 * @code
 *   auto* coord = new StartupCoordinator(this);
 *   coord->registerGates("audio", "home", "profile");
 *   coord->setMinDisplayMs(1500);
 *
 *   connect(coord, &StartupCoordinator::allReady, this, [this]() {
 *       // 动画结束，淡入主界面
 *   });
 *
 *   // 各模块就绪时：
 *   coord->signalReady("home");
 *
 *   // 启动最小展示计时器（registerGate 完成 + 开始发起请求后调用）
 *   coord->startMinDisplayTimer();
 * @endcode
 */
class StartupCoordinator : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief 构造协调器
     * @param parent 父 QObject（通常为 MainWindow）
     */
    explicit StartupCoordinator(QObject* parent = nullptr)
        : QObject(parent) {}

    /**
     * @brief 注册一个启动门控
     * @param name 门控名称，如 "home" / "audio" / "profile"
     * @note 必须在 signalReady() 之前调用；重复注册同名无额外效果
     */
    void registerGate(const QString& name) { m_pending.insert(name); }

    /**
     * @brief 批量注册门控（变参模板）
     * @param names 门控名称序列
     * @code registerGates("home", "audio", "profile"); @endcode
     */
    template<typename... Args>
    void registerGates(Args... names) {
        (registerGate(names), ...);
    }

    /**
     * @brief 标记某个门控就绪
     * @param name 门控名称，未注册的名称会被忽略
     * @note 所有已注册门控都就绪 + 最小展示时间到期后发出 allReady()
     */
    void signalReady(const QString& name) {
        if (!m_pending.contains(name)) return;
        m_ready.insert(name);
        m_pending.remove(name);
        checkAllReady();
    }

    /**
     * @brief 设置最小展示时间（防止动画一闪而过）
     * @param ms 毫秒数，0 表示不需要最小展示时间
     */
    void setMinDisplayMs(int ms) { m_minMs = ms; }

    /**
     * @brief 启动最小展示计时器
     * @note 在所有门控注册完成、开始发起首屏请求后调用
     */
    void startMinDisplayTimer() {
        if (m_minMs <= 0) { checkAllReady(); return; }
        if (m_minTimer) return;
        m_minTimer = new QTimer(this);
        m_minTimer->setSingleShot(true);
        connect(m_minTimer, &QTimer::timeout, this, [this]() {
            m_minElapsed = true;
            checkAllReady();
        });
        m_minTimer->start(m_minMs);
    }

    /**
     * @brief 查询是否所有条件满足
     * @return true = 所有门控就绪 + 最小展示时间已过
     */
    bool isAllReady() const { return m_pending.isEmpty() && m_minElapsed; }

signals:
    /**
     * @brief 所有启动条件满足时发出
     * @note 只发出一次（m_fired 防重）
     */
    void allReady();

private:
    /** 内部：检查是否可以发出 allReady() */
    void checkAllReady() {
        if (isAllReady()) {
            if (m_fired) return;
            m_fired = true;
            if (m_minTimer) { m_minTimer->stop(); m_minTimer->deleteLater(); m_minTimer = nullptr; }
            emit allReady();
        }
    }

    QSet<QString> m_pending;                ///< 尚未就绪的门控集合
    QSet<QString> m_ready;                  ///< 已就绪的门控集合
    QTimer* m_minTimer = nullptr;           ///< 最小展示计时器
    bool m_minElapsed = true;               ///< 最小展示时间是否已过（默认为 true，minMs=0 时不阻塞）
    int m_minMs = 0;                        ///< 最小展示毫秒数
    bool m_fired = false;                   ///< 防重：allReady() 只发一次
};
