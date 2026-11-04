#include "PlaylistWidget.h"
#include "service/playlist/PlaylistService.h"
#include "utils/Logger.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QUrl>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "widgets/cards/SCPlaylistCard.h"
#include "widgets/FlowLayout.h"
#include <QMenu>
#include <QClipboard>
#include <QApplication>
#include "utils/IconHelper.h"

PlaylistWidget::PlaylistWidget(PlaylistService* playlistService, ImageLoader* imageLoader,
                               ThemeManager* themeManager, QWidget* parent)
    : QWidget(parent)
    , m_playlistService(playlistService)
    , m_imageLoader(imageLoader)
    , m_themeManager(themeManager)
{
    setupUi();
    connect(m_playlistService, &PlaylistService::playlistsLoaded,
            this, &PlaylistWidget::onPlaylistsLoaded);
    connect(m_playlistService, &PlaylistService::playlistCreated,
            this, &PlaylistWidget::onPlaylistCreated);
    connect(m_playlistService, &PlaylistService::syncTriggered,
            this, &PlaylistWidget::onSyncTriggered);
    connect(m_playlistService, &PlaylistService::syncProgress,
            this, &PlaylistWidget::onSyncProgress);
    connect(m_playlistService, &PlaylistService::syncCompleted,
            this, &PlaylistWidget::onSyncCompleted);
    connect(m_playlistService, &PlaylistService::syncFailed,
            this, &PlaylistWidget::onSyncFailed);
}

void PlaylistWidget::setupUi()
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 16, 24, 16);
    layout->setSpacing(12);

    QHBoxLayout* header = new QHBoxLayout();
    QLabel* title = new QLabel(QString::fromUtf8("我的歌单"));
    title->setObjectName("title");
    header->addWidget(title);
    header->addStretch();

    m_syncBtn = new QPushButton(QString::fromUtf8("同步网易云歌单"));
    m_syncBtn->setObjectName("primaryBtn");
    connect(m_syncBtn, &QPushButton::clicked, this, &PlaylistWidget::doSync);
    header->addWidget(m_syncBtn);

    m_createBtn = new QPushButton("+ 新建歌单");
    m_createBtn->setObjectName("primaryBtn");
    connect(m_createBtn, &QPushButton::clicked, this, &PlaylistWidget::createPlaylist);
    header->addWidget(m_createBtn);

    layout->addLayout(header);

    m_syncLabel = new QLabel;
    m_syncLabel->setObjectName("subtitle");
    m_syncLabel->setVisible(false);
    layout->addWidget(m_syncLabel);

    m_scrollArea = new QScrollArea;
    m_scrollArea->setObjectName("playlistScrollArea");
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    QWidget* scrollContent = new QWidget;
    scrollContent->setObjectName("playlistScrollContent");
    m_flowLayout = new FlowLayout(scrollContent);
    m_flowLayout->setSpacing(16);
    m_flowLayout->setContentsMargins(4, 4, 4, 4);

    m_scrollArea->setWidget(scrollContent);
    layout->addWidget(m_scrollArea, 1);

    m_errLabel = new QLabel;
    m_errLabel->setObjectName("errLabel");
    m_errLabel->setVisible(false);
    layout->addWidget(m_errLabel);
}

void PlaylistWidget::loadPlaylists()
{
    m_errLabel->setVisible(false);
    if (m_playlistService) {
        m_playlistService->loadPlaylists();
    }
}

void PlaylistWidget::onPlaylistsLoaded(const QJsonArray& playlists)
{
    m_data = playlists;
    populateList(playlists);
}

void PlaylistWidget::onPlaylistCreated(bool success, const QString& error)
{
    if (!success) {
        m_errLabel->setText(error);
        m_errLabel->setVisible(true);
    }
}

void PlaylistWidget::onSyncTriggered(bool success)
{
    if (!success) {
        m_syncLabel->setText(QString::fromUtf8("同步失败"));
        m_syncBtn->setEnabled(true);
        return;
    }
    m_syncLabel->setText(QString::fromUtf8("同步已启动，请稍候..."));
}

void PlaylistWidget::onSyncProgress(int successCount, const QString& status)
{
    m_syncLabel->setText(QString::fromUtf8("同步中... %1 首").arg(successCount));
}

void PlaylistWidget::onSyncCompleted(int successCount)
{
    m_syncLabel->setText(QString::fromUtf8("同步完成！%1 首").arg(successCount));
    m_syncBtn->setEnabled(true);
}

void PlaylistWidget::onSyncFailed(const QString& error)
{
    m_syncLabel->setText(error);
    m_syncBtn->setEnabled(true);
}

void PlaylistWidget::populateList(const QJsonArray& playlists)
{
    // ★ 完整清理：先从 layout 移除，再 delete
    QLayoutItem* item;
    while ((item = m_flowLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    m_cards.clear();

    if (playlists.isEmpty()) {
        QLabel* emptyLabel = new QLabel(QString::fromUtf8("暂无歌单，请先同步网易云歌单或新建歌单"));
        emptyLabel->setObjectName("emptyLabel");
        emptyLabel->setAlignment(Qt::AlignCenter);
        m_flowLayout->addWidget(emptyLabel);
        return;
    }

    for (const QJsonValue& v : playlists) {
        QJsonObject pl = v.toObject();

        // ★ 修复独立窗口 Bug：必须传递 parent 参数（scrollContent）
        //   parent=nullptr 时 Qt 会将其视为顶级窗口，出现独立标题栏
        SCPlaylistCard* card = new SCPlaylistCard(m_imageLoader, m_themeManager, m_scrollArea->widget());
        card->setFixedWidth(180);
        card->setPlaylist(pl, pl["source"].toString());

        // ★ 修复多弹窗 Bug：只连接 viewDetailRequested（单一入口）
        //   SCPlaylistCard::mousePressEvent 左键单击 → emit viewDetailRequested
        //   右键菜单"查看详情" → emit viewDetailRequested
        //   两个路径互斥，不会双触发
        connect(card, &SCPlaylistCard::viewDetailRequested, this, [this](int id) {
            emit playlistClicked(id);
        });
        connect(card, &SCPlaylistCard::deleteRequested, this, [this](int id) {
            emit deletePlaylistRequested(id);
        });
        connect(card, &SCPlaylistCard::copyLinkRequested, this, &PlaylistWidget::copyPlaylistLink);

        m_flowLayout->addWidget(card);
        m_cards.push_back(card);
    }
}

void PlaylistWidget::copyPlaylistLink(qint64 playlistId)
{
    QString shareUrl = QString("https://soniccoveradio.com/playlist/%1").arg(playlistId);
    QApplication::clipboard()->setText(shareUrl);
}

void PlaylistWidget::createPlaylist()
{
    QString name = QInputDialog::getText(this, QString::fromUtf8("新建歌单"), QString::fromUtf8("歌单名称:"));
    if (name.trimmed().isEmpty()) return;
    if (m_playlistService) {
        m_playlistService->createPlaylist(name);
    }
}

void PlaylistWidget::doSync()
{
    m_syncBtn->setEnabled(false);
    m_syncLabel->setText(QString::fromUtf8("正在触发同步..."));
    m_syncLabel->setVisible(true);
    if (m_playlistService) {
        m_playlistService->triggerSync();
    }
}
