$content = @"
#include "service/sync/SyncClient.h"
#include "core/network/HttpClient.h"
#include "utils/Logger.hpp"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSettings>
#include <QSysInfo>
#include <QDateTime>
#include <QNetworkConfigurationManager>

SyncClient::SyncClient(QObject* parent)
    : QObject(parent)
    , m_pollTimer(new QTimer(this))
{
    m_deviceName = QSysInfo::machineHostName();
    m_deviceId   = QStringLiteral("qt-%1-%2")
                       .arg(QSysInfo::machineUniqueId().left(8))
                       .arg(QSysInfo::productType().left(4));

    m_pollTimer->setInterval(kPollIntervalMs);
    connect(m_pollTimer, &QTimer::timeout, this, &SyncClient::onPollTimer);

    loadSettings();
    loadOfflineQueue();

    LOG_INFO("[SyncClient] created deviceId=" << m_deviceId
              << " deviceName=" << m_deviceName
              << " syncEnabled=" << m_syncEnabled);
}

SyncClient::~SyncClient()
{
    stop();
    LOG_INFO("[SyncClient] destroyed");
}

void SyncClient::setHttpClient(HttpClient* http)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    m_http = http;
}

void SyncClient::start()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (m_running) return;
    if (!m_http) {
        LOG_WARN("[SyncClient] start() called without HttpClient, ignored");
        return;
    }
    if (!m_syncEnabled) {
        LOG_INFO("[SyncClient] sync disabled, not starting poll");
        return;
    }

    m_running = true;
    lock.unlock();
    m_pollTimer->start();
    checkResume();
    checkNetworkStatus();
    emit started();
    LOG_INFO("[SyncClient] started, poll interval=" << kPollIntervalMs << "ms");
}

void SyncClient::stop()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (!m_running) return;

    m_running = false;
    lock.unlock();
    m_pollTimer->stop();
    saveOfflineQueue();
    emit stopped();
    LOG_INFO("[SyncClient] stopped");
}

bool SyncClient::syncEnabled() const
{
    QMutexLocker<QMutex> lock(&m_mutex);
    return m_syncEnabled;
}

void SyncClient::setSyncEnabled(bool enabled)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (m_syncEnabled == enabled) return;
    m_syncEnabled = enabled;

    lock.unlock();
    QSettings s;
    s.beginGroup(kSettingsGroup);
    s.setValue("enabled", enabled);
    s.endGroup();

    if (enabled) {
        start();
    } else {
        stop();
    }
}

bool SyncClient::isSyncItemEnabled(SyncItem item) const
{
    int idx = static_cast<int>(item);
    if (idx < 0 || idx > 4) return false;
    return m_itemEnabled[idx];
}

void SyncClient::setSyncItemEnabled(SyncItem item, bool enabled)
{
    int idx = static_cast<int>(item);
    if (idx < 0 || idx > 4) return;
    m_itemEnabled[idx] = enabled;

    QSettings s;
    s.beginGroup(kSettingsGroup);
    s.setValue(settingsKey(item), enabled);
    s.endGroup();
}

void SyncClient::pushState(qint64 musicId, double currentTime, bool isPlaying,
                           const QString& playMode)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (!m_http) return;

    if (musicId == m_lastPushedMusicId
        && isPlaying == m_lastPushedPlaying
        && playMode == m_lastPushedMode
        && qAbs(currentTime - m_lastPushedTime) < 2.0) {
        return;
    }

    m_lastPushedMusicId = musicId;
    m_lastPushedTime   = currentTime;
    m_lastPushedPlaying = isPlaying;
    m_lastPushedMode   = playMode;

    QJsonObject state;
    state["musicId"]           = musicId;
    state["positionMs"]        = static_cast<qint64>(currentTime * 1000);
    state["isPlaying"]         = isPlaying;
    state["playMode"]          = playMode;
    state["deviceId"]          = m_deviceId;
    state["deviceName"]        = m_deviceName;
    state["clientTimestamp"]   = QDateTime::currentMSecsSinceEpoch();

    if (!m_isOnline) {
        enqueueOffline(state);
        lock.unlock();
        return;
    }

    lock.unlock();
    doPush(state);
}

void SyncClient::pushNow()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (!m_http) return;

    QJsonObject state;
    state["musicId"]           = m_lastPushedMusicId;
    state["positionMs"]        = static_cast<qint64>(m_lastPushedTime * 1000);
    state["isPlaying"]         = m_lastPushedPlaying;
    state["playMode"]          = m_lastPushedMode;
    state["deviceId"]          = m_deviceId;
    state["deviceName"]        = m_deviceName;
    state["clientTimestamp"]   = QDateTime::currentMSecsSinceEpoch();

    if (!m_isOnline) {
        enqueueOffline(state);
        lock.unlock();
        return;
    }

    lock.unlock();
    doPush(state);
}

void SyncClient::doPush(const QJsonObject& state)
{
    m_http->post("/v1/sync/push", state,
        [this](int code, const QJsonObject& data) {
            handlePushResponse(code, data);
        });
}

void SyncClient::handlePushResponse(int code, const QJsonObject& /*data*/)
{
    if (code == 0) {
        QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
        emit lastSyncTimeChanged(now);
    } else {
        LOG_WARN("[SyncClient] push failed, code=" << code);
    }
}

void SyncClient::enqueueOffline(const QJsonObject& state)
{
    m_offlineQueue.append(state);
    while (m_offlineQueue.size() > kMaxOfflineQueueSize) {
        m_offlineQueue.removeFirst();
    }
    saveOfflineQueue();
    LOG_DEBUG("[SyncClient] enqueued offline state, queue size=" << m_offlineQueue.size());
}

void SyncClient::flushOfflineQueue()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (m_offlineQueue.isEmpty()) return;
    if (!m_isOnline) return;

    QJsonArray queueCopy = m_offlineQueue;
    m_offlineQueue = QJsonArray();
    saveOfflineQueue();
    lock.unlock();

    for (const QJsonValue& val : queueCopy) {
        if (!val.isObject()) continue;
        QJsonObject state = val.toObject();
        m_http->post("/v1/sync/push", state,
            [this](int code, const QJsonObject&) {
                if (code != 0) {
                    LOG_WARN("[SyncClient] flush offline failed, code=" << code);
                }
            });
    }
    LOG_INFO("[SyncClient] flushed offline queue, size=" << queueCopy.size());
}

void SyncClient::loadOfflineQueue()
{
    QSettings s;
    s.beginGroup(kSettingsGroup);
    QString json = s.value(kOfflineQueueKey, QString()).toString();
    s.endGroup();

    if (!json.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
        if (doc.isArray()) {
            m_offlineQueue = doc.array();
            LOG_INFO("[SyncClient] loaded offline queue, size=" << m_offlineQueue.size());
        }
    }
}

void SyncClient::saveOfflineQueue()
{
    QSettings s;
    s.beginGroup(kSettingsGroup);
    QJsonDocument doc(m_offlineQueue);
    s.setValue(kOfflineQueueKey, QString(doc.toJson(QJsonDocument::Compact)));
    s.endGroup();
}

void SyncClient::pollNow()
{
    onPollTimer();
}

void SyncClient::onPollTimer()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (!m_http || !m_running) return;
    lock.unlock();

    m_http->get("/v1/sync/poll",
        [this](int code, const QJsonObject& data) {
            handlePollResponse(code, data);
        });
}

void SyncClient::handlePollResponse(int code, const QJsonObject& data)
{
    if (code != 0 || data.isEmpty()) return;

    if (data.contains("activeDeviceId")) {
        QString remoteDevice = data["activeDeviceId"].toString();
        if (remoteDevice == m_deviceId) return;
    }

    if (!data.contains("musicId") || data["musicId"].isNull()) return;

    emit remoteStateChanged(data);
}

void SyncClient::checkResume()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (!m_http || !m_running) return;
    lock.unlock();

    QJsonObject params;
    params["deviceId"] = m_deviceId;

    m_http->get("/v1/sync/resume", params,
        [this](int code, const QJsonObject& data) {
            handleResumeResponse(code, data);
        });
}

void SyncClient::handleResumeResponse(int code, const QJsonObject& data)
{
    if (code != 0 || data.isEmpty()) return;
    if (!data.contains("musicId") || data["musicId"].isNull()) return;

    emit resumeAvailable(data);
    LOG_INFO("[SyncClient] resume available: musicId=" << data["musicId"].toInt());
}

void SyncClient::checkNetworkStatus()
{
    QNetworkConfigurationManager manager;
    bool online = manager.isOnline();

    QMutexLocker<QMutex> lock(&m_mutex);
    if (online != m_isOnline) {
        m_isOnline = online;
        lock.unlock();

        if (online) {
            emit syncStatusChanged("online");
            flushOfflineQueue();
        } else {
            emit syncStatusChanged("offline");
        }
        LOG_INFO("[SyncClient] network status changed: " << (online ? "online" : "offline"));
    }
}

QString SyncClient::settingsKey(SyncItem item)
{
    switch (item) {
        case Playlist:    return QStringLiteral("items/playlist");
        case Likes:       return QStringLiteral("items/likes");
        case History:     return QStringLiteral("items/history");
        case Progress:    return QStringLiteral("items/progress");
        case Preferences: return QStringLiteral("items/preferences");
    }
    return {};
}

void SyncClient::loadSettings()
{
    QSettings s;
    s.beginGroup(kSettingsGroup);
    m_syncEnabled = s.value("enabled", true).toBool();
    m_itemEnabled[0] = s.value(settingsKey(Playlist),    true).toBool();
    m_itemEnabled[1] = s.value(settingsKey(Likes),       true).toBool();
    m_itemEnabled[2] = s.value(settingsKey(History),     true).toBool();
    m_itemEnabled[3] = s.value(settingsKey(Progress),    true).toBool();
    m_itemEnabled[4] = s.value(settingsKey(Preferences), true).toBool();
    s.endGroup();
}

void SyncClient::saveSettings()
{
    QSettings s;
    s.beginGroup(kSettingsGroup);
    s.setValue("enabled", m_syncEnabled);
    s.setValue(settingsKey(Playlist),    m_itemEnabled[0]);
    s.setValue(settingsKey(Likes),       m_itemEnabled[1]);
    s.setValue(settingsKey(History),     m_itemEnabled[2]);
    s.setValue(settingsKey(Progress),    m_itemEnabled[3]);
    s.setValue(settingsKey(Preferences), m_itemEnabled[4]);
    s.endGroup();
}
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\service\sync\SyncClient.cpp" -Value $content -Encoding UTF8
