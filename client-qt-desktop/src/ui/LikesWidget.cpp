#include "LikesWidget.h"
#include "service/like/LikeService.h"
#include "ui/widgets/TrackRowBuilder.h"
#include "utils/Logger.hpp"
#include <QVBoxLayout>

LikesWidget::LikesWidget(ImageLoader* imageLoader, LikeService* likeService, QWidget* parent)
    : QWidget(parent)
    , m_imageLoader(imageLoader)
    , m_likeService(likeService)
{
    setupUi();

    // ★ D-6-A：通过 LikeService Facade 取数，监听其信号异步填充列表
    //   原直接 connect NetworkService::responseReceived 已移除（不再处理裸网络响应）
    if (m_likeService) {
        connect(m_likeService, &LikeService::likesLoaded,
                this, &LikesWidget::onLikesLoaded, Qt::QueuedConnection);
        connect(m_likeService, &LikeService::likeChanged,
                this, &LikesWidget::onLikeChanged, Qt::QueuedConnection);
    } else {
        LOG_WARN("[LikesWidget]" << "LikeService is null, loadLikes will be no-op");
    }
}

void LikesWidget::setupUi()
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 16, 24, 16);
    layout->setSpacing(12);

    m_title = new QLabel(QString::fromUtf8("我喜欢"));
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

void LikesWidget::loadLikes()
{
    if (!m_likeService) {
        LOG_WARN("[LikesWidget]" << "loadLikes called but LikeService is null");
        return;
    }
    // 委托给 Facade：结果通过 likesLoaded 信号异步返回 → onLikesLoaded
    m_likeService->loadLikes(50);
}

void LikesWidget::onLikesLoaded(const QJsonArray& songs)
{
    m_data = songs;
    buildTrackRows(m_list, m_data, 50, m_imageLoader);
    LOG_INFO("[LikesWidget]" << "loaded" << songs.size() << "liked songs");
}

void LikesWidget::onLikeChanged(qint64 musicId, bool liked)
{
    // ★ 仅处理"取消收藏"（liked=false）：从列表移除对应曲目
    //   liked=true 时不追加（缺完整歌曲信息，且非当前页关注点，用户可手动刷新）
    if (liked || musicId <= 0) return;

    // 线性扫描（列表通常 < 50 行，无需索引优化）
    for (int i = 0; i < m_data.size(); ++i) {
        QJsonObject song = m_data[i].toObject();
        qint64 mid = song["musicId"].toVariant().toLongLong();
        if (mid == musicId) {
            // 先从 QJsonArray 移除，再从 QListWidget 移除对应 row
            m_data.removeAt(i);
            if (i < m_list->count()) {
                QListWidgetItem* item = m_list->takeItem(i);
                delete item;
            }
            LOG_INFO("[LikesWidget]" << "removed unliked song, musicId=" << musicId);
            break;
        }
    }
}
