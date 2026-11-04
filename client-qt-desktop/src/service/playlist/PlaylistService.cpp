#include "PlaylistService.h"
#include "core/network/NetworkService.h"
#include "core/network/NetworkTypes.h"
#include "utils/Logger.hpp"
#include <QJsonDocument>
#include <QTimer>

PlaylistService::PlaylistService(NetworkService* net, QObject* parent)
    : QObject(parent)
    , m_net(net)
{
    if (m_net) {
        connect(m_net, &NetworkService::responseReceived,
                this, &PlaylistService::onNetResponse, Qt::QueuedConnection);
    }
}

void PlaylistService::loadPlaylists()
{
    if (!m_net) return;
    NetRequest req = NetRequest::makeGet(0, "/playlist", "playlist");
    m_playlistsReqId = m_net->send(req);
}

void PlaylistService::createPlaylist(const QString& name)
{
    if (!m_net || name.trimmed().isEmpty()) return;
    NetRequest req = NetRequest::makePost(0, "/playlist",
        QJsonObject{{"name", name.trimmed()}}, "playlist-create");
    m_createReqId = m_net->send(req);
}

void PlaylistService::triggerSync()
{
    if (!m_net) return;
    m_syncPollRetry = 0;
    NetRequest req = NetRequest::makePost(0, "/netease/sync/playlists",
        QJsonObject(), "sync");
    m_syncReqId = m_net->send(req);
}

void PlaylistService::pollSyncProgress()
{
    if (!m_net) return;
    NetRequest req = NetRequest::makeGet(0, "/netease/sync/latest", "sync-poll");
    m_syncPollReqId = m_net->send(req);
}

// ============================================================
// 右键菜单歌单扩展（对齐后端 /playlist/{id}/tracks/{musicId}）
// ============================================================

void PlaylistService::addToPlaylist(qint64 playlistId, qint64 musicId)
{
    addTrackInternal(playlistId, musicId, false, QString());
}

void PlaylistService::removeFromPlaylist(qint64 playlistId, qint64 musicId)
{
    if (!m_net || playlistId <= 0 || musicId <= 0) return;
    QString path = QStringLiteral("/playlist/%1/tracks/%2").arg(playlistId).arg(musicId);
    NetRequest req = NetRequest::makeDelete(0, path, "playlist-remove-track");
    quint64 reqId = m_net->send(req);
    m_removeTrackReqs.insert(reqId, qMakePair(playlistId, musicId));
}

void PlaylistService::createAndAddToPlaylist(const QString& name, qint64 musicId)
{
    if (!m_net || name.trimmed().isEmpty() || musicId <= 0) return;
    NetRequest req = NetRequest::makePost(0, "/playlist",
        QJsonObject{{"name", name.trimmed()}}, "playlist-create-add");
    m_createAndAddReqId = m_net->send(req);
    m_createAndAddMusicId = musicId;
    m_createAndAddName = name.trimmed();
}

void PlaylistService::addTrackInternal(qint64 playlistId, qint64 musicId,
                                        bool fromCreateAndAdd, const QString& name)
{
    if (!m_net || playlistId <= 0 || musicId <= 0) return;
    QString path = QStringLiteral("/playlist/%1/tracks/%2").arg(playlistId).arg(musicId);
    NetRequest req = NetRequest::makePost(0, path, QJsonObject{}, "playlist-add-track");
    quint64 reqId = m_net->send(req);
    m_addTrackReqs.insert(reqId, AddTrackContext{playlistId, musicId, fromCreateAndAdd, name});
}

void PlaylistService::onNetResponse(quint64 reqId, const NetResponse& resp)
{
    if (reqId == m_playlistsReqId) {
        m_playlistsReqId = 0;
        QJsonArray arr;
        if (resp.jsonData.contains("list")) {
            arr = resp.jsonData["list"].toArray();
        } else {
            QJsonDocument doc = QJsonDocument::fromJson(resp.rawBody);
            QJsonValue dv = doc.isObject() ? doc.object()["data"] : QJsonValue();
            if (dv.isArray()) {
                arr = dv.toArray();
            } else if (dv.isObject() && dv.toObject().contains("list")) {
                arr = dv.toObject()["list"].toArray();
            }
        }
        emit playlistsLoaded(arr);
        return;
    }

    if (reqId == m_createReqId) {
        m_createReqId = 0;
        if (resp.isHttpOk()) {
            emit playlistCreated(true, QString());
            loadPlaylists();
        } else {
            emit playlistCreated(false, resp.jsonData["__msg__"].toString(QString::fromUtf8("创建失败")));
        }
        return;
    }

    // ===== 添加歌曲到歌单 =====
    auto addIt = m_addTrackReqs.find(reqId);
    if (addIt != m_addTrackReqs.end()) {
        AddTrackContext ctx = addIt.value();
        m_addTrackReqs.erase(addIt);
        if (resp.isHttpOk()) {
            if (ctx.fromCreateAndAdd) {
                emit createAndAddToPlaylistResult(true, ctx.playlistId, ctx.playlistName, QString());
            } else {
                emit addToPlaylistResult(true, ctx.playlistId, ctx.musicId, QString());
            }
        } else {
            QString err = resp.jsonData["__msg__"].toString(QString::fromUtf8("添加失败"));
            if (ctx.fromCreateAndAdd) {
                emit createAndAddToPlaylistResult(false, ctx.playlistId, ctx.playlistName, err);
            } else {
                emit addToPlaylistResult(false, ctx.playlistId, ctx.musicId, err);
            }
        }
        return;
    }

    // ===== 从歌单移除歌曲 =====
    auto removeIt = m_removeTrackReqs.find(reqId);
    if (removeIt != m_removeTrackReqs.end()) {
        auto pair = removeIt.value();
        m_removeTrackReqs.erase(removeIt);
        if (resp.isHttpOk()) {
            emit removeFromPlaylistResult(true, pair.first, pair.second, QString());
        } else {
            QString err = resp.jsonData["__msg__"].toString(QString::fromUtf8("移除失败"));
            emit removeFromPlaylistResult(false, pair.first, pair.second, err);
        }
        return;
    }

    // ===== 新建歌单并添加歌曲（第一步：创建歌单） =====
    if (reqId == m_createAndAddReqId) {
        m_createAndAddReqId = 0;
        if (!resp.isHttpOk()) {
            QString err = resp.jsonData["__msg__"].toString(QString::fromUtf8("创建歌单失败"));
            emit createAndAddToPlaylistResult(false, 0, m_createAndAddName, err);
            return;
        }
        // 从响应中提取新建歌单的 ID（兼容 data 字段嵌套）
        qint64 newPlaylistId = resp.jsonData["id"].toVariant().toLongLong();
        if (newPlaylistId <= 0) {
            QJsonObject data = resp.jsonData["data"].toObject();
            newPlaylistId = data["id"].toVariant().toLongLong();
        }
        if (newPlaylistId <= 0) {
            emit createAndAddToPlaylistResult(false, 0, m_createAndAddName,
                QString::fromUtf8("创建歌单成功但无法获取歌单ID"));
            return;
        }
        // 第二步：添加歌曲到新建歌单
        addTrackInternal(newPlaylistId, m_createAndAddMusicId, true, m_createAndAddName);
        return;
    }

    if (reqId == m_syncReqId) {
        if (!resp.isHttpOk()) {
            emit syncFailed(QString::fromUtf8("同步失败"));
            return;
        }
        emit syncTriggered(true);
        m_syncPollRetry = 0;
        QTimer::singleShot(2000, this, &PlaylistService::pollSyncProgress);
        return;
    }

    if (reqId == m_syncPollReqId) {
        m_syncPollReqId = 0;
        if (!resp.isHttpOk() && m_syncPollRetry < 120) {
            m_syncPollRetry++;
            QTimer::singleShot(2000, this, &PlaylistService::pollSyncProgress);
            return;
        }

        QString status = resp.jsonData["status"].toString();
        int successCount = resp.jsonData["successCount"].toInt(0);

        if (status == "success") {
            emit syncCompleted(successCount);
        } else if (status == "failed") {
            emit syncFailed(QString::fromUtf8("同步失败"));
        } else if (m_syncPollRetry < 120) {
            emit syncProgress(successCount, status);
            m_syncPollRetry++;
            QTimer::singleShot(2000, this, &PlaylistService::pollSyncProgress);
        } else {
            emit syncFailed(QString::fromUtf8("同步超时"));
        }
        return;
    }
}
