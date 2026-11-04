$content = @"
#pragma once

#include <QObject>
#include <QTimer>
#include <QString>
#include <QSettings>
#include <QJsonObject>
#include <QMutex>
#include <QJsonArray>

class HttpClient;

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
                   const QString& playMode = QString());

    void pushNow();

    void pollNow();

    void checkResume();

    QString deviceName() const { return m_deviceName; }
    QString deviceId() const { return m_deviceId; }

signals:
    void remoteStateChanged(const QJsonObject& state);
    void syncStatusChanged(const QString& status);
    void lastSyncTimeChanged(const QString& isoTime);
    void started();
    void stopped();
    void resumeAvailable(const QJsonObject& state);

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

    HttpClient* m_http = nullptr;
    QTimer* m_pollTimer = nullptr;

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

    QJsonArray m_offlineQueue;

    mutable QMutex m_mutex;

    static constexpr int kPollIntervalMs = 5000;
    static constexpr int kMaxOfflineQueueSize = 20;
    static constexpr const char* kSettingsGroup = "sync";
    static constexpr const char* kOfflineQueueKey = "offline_queue";
};
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\service\sync\SyncClient.h" -Value $content -Encoding UTF8
