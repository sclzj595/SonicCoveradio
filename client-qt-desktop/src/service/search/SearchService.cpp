#include "SearchService.h"
#include "core/network/NetworkService.h"
#include "service/offline/LocalSearch.h"
#include "service/offline/LocalCache.h"
#include "utils/Logger.hpp"
#include <QDebug>
#include <QElapsedTimer>
#include <QUrl>
#include <memory>

SearchService::SearchService(NetworkService* net, LocalSearch* localSearch,
                             LocalCache* cache, QObject* parent)
    : QObject(parent)
    , m_net(net)
    , m_localSearch(localSearch)
    , m_cache(cache)
{
    connect(m_net, &NetworkService::responseReceived,
            this, &SearchService::onNetResponse, Qt::QueuedConnection);
    connect(m_net, &NetworkService::requestFailed,
            this, &SearchService::onNetError, Qt::QueuedConnection);
}

void SearchService::search(const QString& keyword)
{
    QString kw = keyword.trimmed();
    if (kw.isEmpty()) return;

    QMutexLocker<QMutex> lock(&m_mutex);
    m_pendingKeyword = kw;
    lock.unlock();

    emit searchStatusChanged("searching");

    QElapsedTimer timer;
    timer.start();
    QJsonArray localResults = m_localSearch->search(kw, 30);
    qint64 elapsed = timer.elapsed();

    if (!localResults.isEmpty()) {
        qDebug() << "[SearchService] Local hit, source:" << m_localSearch->lastSource()
                 << "count:" << localResults.size() << "took:" << elapsed << "ms";
        emit localResultsReady(localResults, m_localSearch->lastSource());
        emit searchStatusChanged("local_ready");
    }

    lock.relock();
    NetRequest req = NetRequest::makeGet(0,
        QString("/search?keywords=%1&page=1&size=30").arg(m_pendingKeyword),
        "search");
    m_pendingReqId = m_net->send(req);
}

void SearchService::saveHistory(const QString& keyword)
{
    QString kw = keyword.trimmed();
    if (kw.isEmpty()) return;
    // 本地缓存兜底 + 后端跨端同步（后端使用 @RequestParam，keyword 放 query string）
    m_cache->saveSearchHistory(kw);
    // ★ 对 keyword 进行 URL 编码，避免中文等特殊字符导致后端参数解析异常
    NetRequest req = NetRequest::makePut(0,
        QString("/search/history?keyword=%1").arg(QString::fromUtf8(QUrl::toPercentEncoding(kw))),
        QJsonObject(),
        "search-history-save");
    m_saveHistoryReqId = m_net->send(req);
}

void SearchService::fetchHistory(int limit)
{
    NetRequest req = NetRequest::makeGet(0,
        QString("/search/history?limit=%1").arg(limit), "search-history");
    m_historyReqId = m_net->send(req);
}

void SearchService::clearHistory()
{
    // 本地兜底 + 后端跨端同步
    m_cache->clearSearchHistory();
    NetRequest req = NetRequest::makeDelete(0, "/search/history", "search-history-clear");
    m_net->send(req);
}

void SearchService::onNetResponse(quint64 reqId, const NetResponse& resp)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (reqId == m_saveHistoryReqId) {
        m_saveHistoryReqId = 0;
        lock.unlock();
        if (!resp.isHttpOk()) {
            LOG_WARN("[SearchService] saveHistory remote failed, http=" << resp.httpStatusCode);
        }
        return;
    }

    if (reqId == m_historyReqId) {
        m_historyReqId = 0;
        lock.unlock();
        if (!resp.isHttpOk()) {
            emit historyReady(m_cache->getSearchHistory(8));
            return;
        }
        QStringList list;
        QJsonArray arr = resp.arrayData();
        for (const auto& v : arr) {
            QString kw;
            if (v.isObject()) kw = v.toObject()["keyword"].toString();
            if (kw.isEmpty()) kw = v.toString();
            if (!kw.isEmpty()) list.append(kw);
        }
        m_cache->clearSearchHistory();
        for (const QString& kw : list) m_cache->saveSearchHistory(kw);
        emit historyReady(list);
        return;
    }

    if (reqId != m_pendingReqId) return;
    m_pendingReqId = 0;

    if (!resp.isHttpOk()) {
        emit searchStatusChanged("done");
        return;
    }

    QJsonArray netResults = resp.jsonData["list"].toArray();
    if (netResults.isEmpty()) {
        emit searchStatusChanged("done");
        return;
    }

    // ★ 诊断远程搜索返回结构
    LOG_DEBUG("[SearchService]" << "onNetResponse: keys=" << resp.jsonData.keys().join(",")
              << "listSize=" << netResults.size());
    if (!netResults.isEmpty()) {
        QJsonObject first = netResults.first().toObject();
        LOG_DEBUG("[SearchService]" << "first song keys=" << first.keys().join(",")
                  << "name=" << first["name"].toString()
                  << "musicId=" << first["musicId"].toVariant().toLongLong()
                  << "sourceId=" << first["sourceId"].toString());
    }

    // 缓存到本地
    m_localSearch->cacheResults(netResults);

    qDebug() << "[SearchService] Remote hit, count:" << netResults.size();
    emit remoteResultsReady(netResults, "netease");
    emit searchStatusChanged("done");
}

void SearchService::onNetError(quint64 reqId, const QString& error, bool isTimeout)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (reqId == m_pendingReqId) {
        m_pendingReqId = 0;
        lock.unlock();
        emit searchStatusChanged("done");
    } else if (reqId == m_hotReqId) {
        m_hotReqId = 0;
    } else if (reqId == m_historyReqId) {
        m_historyReqId = 0;
        lock.unlock();
        emit historyReady(m_cache->getSearchHistory(8));
    }
    Q_UNUSED(error);
    Q_UNUSED(isTimeout);
}

void SearchService::fetchHotSearch()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    NetRequest req = NetRequest::makeGet(0, "/search/hot", "hot");
    m_hotReqId = m_net->send(req);

    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(m_net, &NetworkService::responseReceived, this,
        [this, conn](quint64 reqId, const NetResponse& resp) {
            QMutexLocker<QMutex> lock(&m_mutex);
            if (reqId != m_hotReqId) return;
            QObject::disconnect(*conn);
            m_hotReqId = 0;

            if (!resp.isHttpOk()) return;
            QJsonArray arr;
            if (resp.jsonData.contains("list"))
                arr = resp.jsonData["list"].toArray();
            else if (resp.jsonData["data"].isArray())
                arr = resp.jsonData["data"].toArray();
            else {
                QJsonArray rawArr = resp.jsonData["data"].toObject()["list"].toArray();
                if (!rawArr.isEmpty()) arr = rawArr;
                else arr = resp.jsonData["data"].toArray();
            }
            if (!arr.isEmpty())
                emit hotSearchReady(arr);
        });
}
