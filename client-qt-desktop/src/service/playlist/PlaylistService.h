#pragma once

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>
#include <QPair>

class NetworkService;
struct NetResponse;

class PlaylistService : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistService)

public:
    explicit PlaylistService(NetworkService* net, QObject* parent = nullptr);

    void loadPlaylists();
    void createPlaylist(const QString& name);
    void triggerSync();
    void pollSyncProgress();

    // ====== 右键菜单歌单扩展（对齐后端 POST/DELETE /playlist/{id}/tracks/{musicId}） ======
    void addToPlaylist(qint64 playlistId, qint64 musicId);
    void removeFromPlaylist(qint64 playlistId, qint64 musicId);
    void createAndAddToPlaylist(const QString& name, qint64 musicId);

signals:
    void playlistsLoaded(const QJsonArray& playlists);
    void playlistCreated(bool success, const QString& error);
    void syncTriggered(bool success);
    void syncProgress(int successCount, const QString& status);
    void syncCompleted(int successCount);
    void syncFailed(const QString& error);

    void addToPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error);
    void removeFromPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error);
    void createAndAddToPlaylistResult(bool success, qint64 playlistId, const QString& name, const QString& error);

private slots:
    void onNetResponse(quint64 reqId, const NetResponse& resp);

private:
    /// addToPlaylist 内部实现（createAndAddToPlaylist 第二步复用此方法）
    void addTrackInternal(qint64 playlistId, qint64 musicId,
                          bool fromCreateAndAdd, const QString& name);

    struct AddTrackContext {
        qint64 playlistId = 0;
        qint64 musicId = 0;
        bool fromCreateAndAdd = false;
        QString playlistName;
    };

    NetworkService* m_net = nullptr;
    quint64 m_playlistsReqId = 0;
    quint64 m_createReqId = 0;
    quint64 m_syncReqId = 0;
    quint64 m_syncPollReqId = 0;
    int m_syncPollRetry = 0;

    /// 添加歌曲到歌单的请求追踪
    QHash<quint64, AddTrackContext> m_addTrackReqs;
    /// 从歌单移除歌曲的请求追踪：reqId → (playlistId, musicId)
    QHash<quint64, QPair<qint64, qint64>> m_removeTrackReqs;
    /// "新建歌单并添加歌曲"第一步（创建歌单）的请求追踪
    quint64 m_createAndAddReqId = 0;
    qint64 m_createAndAddMusicId = 0;
    QString m_createAndAddName;
};
