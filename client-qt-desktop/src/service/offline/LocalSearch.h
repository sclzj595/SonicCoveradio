#pragma once

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QMutex>
#include <memory>

class BoostSearchEngine;
class LocalCache;

class LocalSearch : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LocalSearch)

public:
    explicit LocalSearch(LocalCache* cache, QObject* parent = nullptr);
    ~LocalSearch() override;

    QJsonArray search(const QString& keywords, int limit = 30);

    void cacheResults(const QJsonArray& songs);

    QString lastSource() const { return m_lastSource; }

    void rebuildBoostIndex();

    int boostIndexSize() const;

private:
    std::unique_ptr<BoostSearchEngine> m_engine;
    QString m_lastSource;
    QMutex m_mutex;
    LocalCache* m_cache = nullptr;
};
