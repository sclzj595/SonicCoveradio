#include "HistoryWidget.h"
#include "core/network/NetworkService.h"
#include "service/offline/LocalCache.h"
#include "core/image/ImageLoader.h"
#include "ui/widgets/TrackRowBuilder.h"
#include "utils/Logger.hpp"
#include <QVBoxLayout>

HistoryWidget::HistoryWidget(NetworkService* net, LocalCache* localCache,
                             ImageLoader* imageLoader, QWidget* parent)
    : QWidget(parent)
    , m_net(net)
    , m_localCache(localCache)
    , m_imageLoader(imageLoader)
{
    setupUi();
    connect(m_net, &NetworkService::responseReceived, this, &HistoryWidget::onNetResponse, Qt::QueuedConnection);
    connect(m_localCache, &LocalCache::historyUpdated, this, &HistoryWidget::onHistoryUpdated, Qt::QueuedConnection);
}

void HistoryWidget::setupUi()
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 16, 24, 16);
    layout->setSpacing(12);

    m_title = new QLabel(QString::fromUtf8("播放历史"));
    m_title->setObjectName("title");
    layout->addWidget(m_title);

    m_list = new QListWidget;
    m_list->setSpacing(2);
    m_list->setObjectName("trackList");
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        int row = m_list->row(item);
        if (row >= 0 && row < m_data.size()) {
            emit playRequested(m_data[row].toObject());
        }
    });
    layout->addWidget(m_list, 1);
}

void HistoryWidget::onHistoryUpdated()
{
    QJsonArray local = m_localCache->getRecentHistory(50);
    m_data = local;
    buildTrackRows(m_list, m_data, 50, m_imageLoader);
}

void HistoryWidget::onNetResponse(quint64 reqId, const NetResponse& resp)
{
    if (reqId != m_historyReqId) return;
    m_historyReqId = 0;
    if (!resp.isHttpOk()) return;
    QJsonArray arr = resp.arrayData();
    if (!arr.isEmpty()) {
        m_data = arr;
        buildTrackRows(m_list, m_data, 50, m_imageLoader);
    }
}

void HistoryWidget::loadHistory()
{
    m_list->clear();
    QJsonArray local = m_localCache->getRecentHistory(50);
    m_data = local;
    buildTrackRows(m_list, m_data, 50, m_imageLoader);

    NetRequest req = NetRequest::makeGet(0, "/history/recent?limit=50", "history");
    m_historyReqId = m_net->send(req);
}
