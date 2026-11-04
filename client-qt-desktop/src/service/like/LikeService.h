#pragma once

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>

class NetworkService;
struct NetResponse;

/**
 * @brief 收藏服务（Facade 层）
 *
 * 封装后端 /like/* 接口，对齐项目硬约束：
 *  "RedisSearch、MinIO、第三方接口必须通过 Facade 封装，禁止散落在业务 Service 中"
 *  "一个 Service 不允许承载多领域逻辑" —— 收藏领域独立于歌单/搜索/播放
 *
 * 职责：
 *  - 加载用户收藏列表（GET /like/my）
 *  - 查询单曲收藏状态（GET /like/check/{musicId}）
 *  - 切换收藏状态（POST /like/{musicId} 或 DELETE /like/{musicId}）
 *  - 维护本地收藏缓存，避免重复 check 请求
 *
 * 后端 API 对账（详见 docx/右键功能集成_后端API对账.md §2.1）：
 *  - 路径单数 /like（非 /likes）
 *  - check 用 path 参数 /like/check/{musicId}（非 query）
 *  - 无 toggle 接口，POST=收藏 / DELETE=取消收藏
 *
 * @note 线程安全：同 PlaylistService，通过 Qt::QueuedConnection 在主线程响应
 */
class LikeService : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LikeService)

public:
    explicit LikeService(NetworkService* net, QObject* parent = nullptr);

    /// 加载收藏列表（默认 50 条）
    void loadLikes(int limit = 50);

    /// 查询单曲收藏状态（异步，结果通过 likeChecked 信号返回）
    void checkLike(qint64 musicId);

    /// 切换收藏状态（liked=true→POST 收藏，liked=false→DELETE 取消收藏）
    void toggleLike(qint64 musicId, bool liked);

    /// 同步查询本地缓存（未缓存返回 false，不触发网络请求）
    bool isLiked(qint64 musicId) const { return m_likeCache.value(musicId, false); }

    /// 清空缓存（登出场景调用）
    void clearCache() { m_likeCache.clear(); }

signals:
    /// 收藏列表加载完成
    void likesLoaded(const QJsonArray& songs);

    /// 单曲收藏状态查询完成
    void likeChecked(qint64 musicId, bool liked);

    /// 收藏状态切换成功（全局同步信号，所有页面应连接以更新 UI）
    void likeChanged(qint64 musicId, bool liked);

    /// 操作失败
    void operationFailed(const QString& error);

private slots:
    void onNetResponse(quint64 reqId, const NetResponse& resp);

private:
    NetworkService* m_net = nullptr;

    quint64 m_loadReqId = 0;

    /// check 请求追踪：reqId → musicId
    QHash<quint64, qint64> m_checkReqs;

    /// toggle 请求追踪：reqId → (musicId, targetLiked)
    QHash<quint64, QPair<qint64, bool>> m_toggleReqs;

    /// 本地收藏缓存：musicId → liked
    QHash<qint64, bool> m_likeCache;
};
