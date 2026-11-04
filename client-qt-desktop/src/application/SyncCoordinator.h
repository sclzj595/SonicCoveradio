#pragma once

#include <QObject>
#include <QJsonObject>
#include <memory>

class MainWindow;
class PlayerBar;
class NetworkService;
class SyncClient;

/**
 * @brief 跨端同步协调器 — 从 MainWindow 中拆出的独立类
 *
 * 职责：
 *   - 连接 SyncClient 信号到 MainWindow 的播放控制
 *   - 本地播放状态变更 → pushState 上报
 *   - 远端状态到达 → 提取歌曲信息 → 恢复播放
 *   - 设备信息上报
 *
 * 设计：单一职责，不持有任何 UI Widget 引用（仅依赖 PlayerBar + NetworkService）
 */
class SyncCoordinator : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SyncCoordinator)

public:
    /**
     * @param playerBar 播放栏（用于 playSong/seekTo/togglePlay）
     * @param net       网络服务（用于 fetch 远端歌曲信息）
     * @param sync      同步客户端
     * @param parent    父 QObject
     */
    explicit SyncCoordinator(PlayerBar* playerBar, NetworkService* net,
                             SyncClient* sync, QObject* parent = nullptr);
    ~SyncCoordinator() override;

    /// 启动同步客户端并上报设备信息
    void start();

    /// 停止同步（登出时调用）
    void stop();

private:
    void setupConnections();
    void handleRemoteState(const QJsonObject& state);
    void fetchAndResume(qint64 musicId, double curTime, bool isPlaying,
                        const QString& deviceName);

    PlayerBar* m_playerBar;
    NetworkService* m_net;
    SyncClient* m_sync;
    bool m_connected = false;
};

