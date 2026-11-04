#pragma once

#include <QObject>
#include <QTimer>
#include <QString>
#include <QSettings>
#include <QJsonObject>
#include <QMutex>
#include <QJsonArray>
#include <QPointer>

class HttpClient;
class QWebSocket;

class SyncClient : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SyncClient)

public:
    explicit SyncClient(QObject* parent = nullptr);
    ~SyncClient() override;

    void setHttpClient(HttpClient* http);

    void start();
    void stop();
    bool isRunning() const { return m_running; }

    bool syncEnabled() const;
    void setSyncEnabled(bool enabled);

    enum SyncItem {
        Playlist    = 0,
        Likes       = 1,
        History     = 2,
        Progress    = 3,
        Preferences = 4
    };

    bool isSyncItemEnabled(SyncItem item) const;
    void setSyncItemEnabled(SyncItem item, bool enabled);

    void pushState(qint64 musicId, double currentTime, bool isPlaying,
                   const QString& playMode = QString(),
                   const QString& musicName = QString(),
                   const QString& artist = QString(),
                   const QString& coverUrl = QString());

    void pushNow();

    void pollNow();

    void checkResume();

    void listDevices();

    QString deviceName() const { return m_deviceName; }
    QString deviceId() const { return m_deviceId; }

signals:
    void remoteStateChanged(const QJsonObject& state);
    void syncStatusChanged(const QString& status);
    void lastSyncTimeChanged(const QString& isoTime);
    void started();
    void stopped();
    void resumeAvailable(const QJsonObject& state);
    void devicesListChanged(const QJsonArray& devices);

private:
    void onPollTimer();
    void handlePollResponse(int code, const QJsonObject& data);
    void doPush(const QJsonObject& state);
    void handlePushResponse(int code, const QJsonObject& data);
    void enqueueOffline(const QJsonObject& state);
    void flushOfflineQueue();
    void loadOfflineQueue();
    void saveOfflineQueue();
    void handleResumeResponse(int code, const QJsonObject& data);
    void checkNetworkStatus();
    static QString settingsKey(SyncItem item);
    void loadSettings();
    void saveSettings();

    // ====== WebSocket 实时通道 ======
    void connectWebSocket();
    void disconnectWebSocket();
    void onWsConnected();
    void onWsDisconnected();
    void onWsTextMessageReceived(const QString& message);
    void onWsError();
    void sendHeartbeat();

    HttpClient* m_http = nullptr;
    QTimer* m_pollTimer = nullptr;

    // WebSocket 通道
    QPointer<QWebSocket> m_ws;
    QTimer* m_wsHeartbeatTimer = nullptr;
    QTimer* m_wsReconnectTimer = nullptr;
    bool m_wsConnected = false;
    int m_wsReconnectDelayMs = 2000;
    int m_maxReconnectAttempts{10};   // 最大快速重连次数，超过后切换为慢速重试
    int m_reconnectAttempts{0};       // 当前快速重连已尝试次数

    bool m_running = false;
    bool m_syncEnabled = false;
    bool m_itemEnabled[5] = { true, true, true, true, true };
    bool m_isOnline = true;

    QString m_deviceId;
    QString m_deviceName;

    qint64  m_lastPushedMusicId = 0;
    double  m_lastPushedTime = -1;
    bool    m_lastPushedPlaying = false;
    QString m_lastPushedMode;
    QString m_lastPushedMusicName;
    QString m_lastPushedArtist;
    QString m_lastPushedCoverUrl;

    QJsonArray m_offlineQueue;

    mutable QMutex m_mutex;

    static constexpr int kPollIntervalMs = 5000;
    static constexpr int kMaxOfflineQueueSize = 20;
    static constexpr int kWsHeartbeatIntervalMs = 30000;
    static constexpr int kWsMaxReconnectDelayMs = 30000;
    static constexpr int kWsSlowRetryDelayMs = 300000; // 5 分钟慢速重试（达到最大重连次数后）
    static constexpr const char* kSettingsGroup = "sync";
    static constexpr const char* kOfflineQueueKey = "offline_queue";
};
