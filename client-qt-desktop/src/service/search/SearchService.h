#pragma once

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QMutex>



class NetworkService;
class LocalSearch;
class LocalCache;
struct NetResponse;

/**
 * @brief 搜索业务编排（Service 层，符合开发规范 §三）
 *
 * 职责：三级降级搜索协调
 * ┌─────────────────────────────────────────┐
 * │  search(keywords)
 * │    ├─ Tier1: LocalSearch::search()       ← Boost Trie 内存索引
 * │    │   → 命中 → emit localResultsReady   ✅
 * │    │   → 未命中 ↓
 * │    ├─ Tier1/Tier2 由 LocalSearch 内部完成
 * │    │   → 命中 → emit localResultsReady   ✅
 * │    │   → 未命中 ↓
 * │    └─ Tier3: NetworkService::send()      ← 网易云代理
 * │         → 返回 → cache + emit remoteResultsReady
 * └─────────────────────────────────────────┘
 *
 * 不持有 UI 引用，不操作 Widget，仅通过信号驱动。
 */
class SearchService : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SearchService)

public:
    explicit SearchService(NetworkService* net, LocalSearch* localSearch,
                           LocalCache* cache, QObject* parent = nullptr);

    /// 执行搜索（防抖内部处理，底层驱动三级降级）
    void search(const QString& keyword);

    /// 保存搜索历史（POST /search/history，跨端同步）
    void saveHistory(const QString& keyword);

    /// 获取搜索历史（GET /search/history，异步）
    void fetchHistory(int limit = 8);

    /// 清空搜索历史（DELETE /search/history，跨端同步）
    void clearHistory();

    /// 获取热搜榜（Tier3 异步）
    void fetchHotSearch();

signals:
    /// 本地搜索结果（Tier1/2 Boost/SQLite）
    void localResultsReady(const QJsonArray& results, const QString& sourceLabel);

    /// 远程搜索结果（Tier3 网易云）
    void remoteResultsReady(const QJsonArray& results, const QString& sourceLabel);

    /// 热搜榜就绪
    void hotSearchReady(const QJsonArray& items);

    /// 搜索历史就绪（GET /search/history 返回）
    void historyReady(const QStringList& history);

    /// 搜索出错（网络不可达等）
    void searchFailed(const QString& error);

    /// 搜索中状态
    void searchStatusChanged(const QString& status);

private:
    void onNetResponse(quint64 reqId, const NetResponse& resp);
    void onNetError(quint64 reqId, const QString& error, bool isTimeout);

    NetworkService* m_net;
    LocalSearch* m_localSearch;
    LocalCache* m_cache;

    quint64 m_pendingReqId = 0;
    quint64 m_hotReqId = 0;
    quint64 m_historyReqId = 0;
    quint64 m_saveHistoryReqId = 0;
    QString m_pendingKeyword;
    mutable QMutex m_mutex;
};
