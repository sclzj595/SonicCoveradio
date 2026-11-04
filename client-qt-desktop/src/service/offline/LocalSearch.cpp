#include "LocalSearch.h"
#include "LocalCache.h"
#include "BoostSearchEngine.h"
#include <QDebug>
#include <QTimer>

LocalSearch::LocalSearch(LocalCache* cache, QObject* parent)
    : QObject(parent)
    , m_engine(std::make_unique<BoostSearchEngine>())
    , m_cache(cache)
{
    QTimer::singleShot(0, this, [this]() { rebuildBoostIndex(); });
}

LocalSearch::~LocalSearch() = default;

void LocalSearch::rebuildBoostIndex()
{
    QMutexLocker lock(&m_mutex);
    if (!m_cache) return;
    QJsonArray all = m_cache->getAllMusicCache();
    m_engine->buildIndex(all);
    qDebug() << "[LocalSearch] Boost index rebuilt from SQLite, total:" << m_engine->size();
}

int LocalSearch::boostIndexSize() const
{
    return m_engine->size();
}

QJsonArray LocalSearch::search(const QString& keywords, int limit)
{
    QMutexLocker lock(&m_mutex);
    m_lastSource.clear();
    if (keywords.trimmed().isEmpty()) return {};

    QJsonArray results = m_engine->search(keywords.trimmed(), limit);
    if (!results.isEmpty()) {
        m_lastSource = "boost";
        qDebug() << "[LocalSearch] Tier1 BOOST hit, results:" << results.size()
                 << "keyword:" << keywords << "indexSize:" << m_engine->size();
        return results;
    }

    if (!m_cache) return {};
    results = m_cache->searchMusicCache(keywords.trimmed(), limit);
    if (!results.isEmpty()) {
        m_lastSource = "cache";
        qDebug() << "[LocalSearch] Tier2 SQLITE hit, results:" << results.size() << "keyword:" << keywords;
        return results;
    }

    qDebug() << "[LocalSearch] No local results for keyword:" << keywords
             << "boostIndexSize:" << m_engine->size();
    return {};
}

void LocalSearch::cacheResults(const QJsonArray& songs)
{
    if (songs.isEmpty()) return;

    QMutexLocker lock(&m_mutex);

    if (m_cache) m_cache->saveMusicCacheBatch(songs);

    for (const QJsonValue& v : songs) {
        QJsonObject obj = v.toObject();
        if (!obj.isEmpty()) m_engine->addEntry(obj);
    }

    qDebug() << "[LocalSearch] Cached" << songs.size() << "songs, boost index now:" << m_engine->size();
}
