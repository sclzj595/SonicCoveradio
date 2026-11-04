#include "LikeService.h"
#include "core/network/NetworkService.h"
#include "core/network/NetworkTypes.h"
#include "utils/Logger.hpp"

LikeService::LikeService(NetworkService* net, QObject* parent)
    : QObject(parent)
    , m_net(net)
{
    if (m_net) {
        connect(m_net, &NetworkService::responseReceived,
                this, &LikeService::onNetResponse, Qt::QueuedConnection);
    }
}

void LikeService::loadLikes(int limit)
{
    if (!m_net) return;
    QString path = QStringLiteral("/like/my?limit=%1").arg(limit);
    NetRequest req = NetRequest::makeGet(0, path, "likes");
    m_loadReqId = m_net->send(req);
}

void LikeService::checkLike(qint64 musicId)
{
    if (!m_net || musicId <= 0) return;

    // 命中缓存则直接返回，避免重复网络请求
    if (m_likeCache.contains(musicId)) {
        emit likeChecked(musicId, m_likeCache.value(musicId));
        return;
    }

    QString path = QStringLiteral("/like/check/%1").arg(musicId);
    NetRequest req = NetRequest::makeGet(0, path, "like-check");
    quint64 reqId = m_net->send(req);
    m_checkReqs.insert(reqId, musicId);
}

void LikeService::toggleLike(qint64 musicId, bool liked)
{
    if (!m_net || musicId <= 0) return;

    QString path = QStringLiteral("/like/%1").arg(musicId);
    NetRequest req = liked
        ? NetRequest::makePost(0, path, QJsonObject{}, "like-add")
        : NetRequest::makeDelete(0, path, "like-remove");

    quint64 reqId = m_net->send(req);
    m_toggleReqs.insert(reqId, qMakePair(musicId, liked));

    // 乐观更新缓存（失败时在 onNetResponse 回滚）
    m_likeCache[musicId] = liked;
}

void LikeService::onNetResponse(quint64 reqId, const NetResponse& resp)
{
    // ===== 收藏列表加载 =====
    if (reqId == m_loadReqId) {
        m_loadReqId = 0;
        if (!resp.isHttpOk()) {
            emit operationFailed(resp.jsonData["__msg__"].toString(
                QString::fromUtf8("加载收藏列表失败")));
            return;
        }
        QJsonArray arr = resp.arrayData();
        // 兼容后端可能返回的 likes 字段
        if (arr.isEmpty() && resp.jsonData.contains("likes")) {
            arr = resp.jsonData["likes"].toArray();
        }
        // 刷新本地缓存
        m_likeCache.clear();
        for (const auto& item : arr) {
            QJsonObject song = item.toObject();
            qint64 mid = song["musicId"].toVariant().toLongLong();
            if (mid <= 0) mid = song["id"].toVariant().toLongLong();
            if (mid > 0) m_likeCache[mid] = true;
        }
        emit likesLoaded(arr);
        return;
    }

    // ===== 收藏状态查询 =====
    auto checkIt = m_checkReqs.find(reqId);
    if (checkIt != m_checkReqs.end()) {
        qint64 musicId = checkIt.value();
        m_checkReqs.erase(checkIt);

        if (!resp.isHttpOk()) {
            LOG_WARN("[LikeService]" << "checkLike failed, musicId=" << musicId
                     << " http=" << resp.httpStatusCode);
            emit likeChecked(musicId, false);
            return;
        }
        bool liked = resp.jsonData["liked"].toBool(false);
        m_likeCache[musicId] = liked;
        emit likeChecked(musicId, liked);
        return;
    }

    // ===== 收藏状态切换 =====
    auto toggleIt = m_toggleReqs.find(reqId);
    if (toggleIt != m_toggleReqs.end()) {
        auto pair = toggleIt.value();
        qint64 musicId = pair.first;
        bool targetLiked = pair.second;
        m_toggleReqs.erase(toggleIt);

        if (!resp.isHttpOk()) {
            // 回滚乐观更新
            m_likeCache[musicId] = !targetLiked;
            emit operationFailed(resp.jsonData["__msg__"].toString(
                QString::fromUtf8("收藏操作失败")));
            return;
        }
        // 确认缓存状态
        m_likeCache[musicId] = targetLiked;
        emit likeChanged(musicId, targetLiked);
        return;
    }
}
