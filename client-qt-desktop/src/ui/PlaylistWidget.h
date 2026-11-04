#pragma once

#include <QWidget>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>
#include <QScrollArea>
#include <QPushButton>
#include <QLabel>

class PlaylistService;
class ImageLoader;
class ThemeManager;
class SCPlaylistCard;
class FlowLayout;

/**
 * @brief 歌单页面组件（响应式网格布局）
 *
 * 展示用户的歌单列表，支持从网络加载歌单数据。
 * 采用响应式网格卡片布局，与 Vue 前端保持一致。
 *
 * @note 数据来源：PlaylistService /api/playlists 接口
 */
class PlaylistWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistWidget)

public:
    explicit PlaylistWidget(PlaylistService* service, ImageLoader* imageLoader,
                            ThemeManager* themeManager, QWidget* parent = nullptr);

    void loadPlaylists();

signals:
    void playlistDetailRequested(qint64 playlistId);
    void playRequested(const QJsonObject& song);
    void playlistClicked(qint64 playlistId);
    void deletePlaylistRequested(qint64 playlistId);

private:
    void setupUi();
    void populateList(const QJsonArray& playlists);
    void createPlaylist();
    void doSync();
    void copyPlaylistLink(qint64 playlistId);

    void onPlaylistsLoaded(const QJsonArray& playlists);
    void onPlaylistCreated(bool success, const QString& error);
    void onSyncTriggered(bool success);
    void onSyncProgress(int successCount, const QString& status);
    void onSyncCompleted(int successCount);
    void onSyncFailed(const QString& error);

    PlaylistService* m_playlistService = nullptr;
    ImageLoader* m_imageLoader = nullptr;
    ThemeManager* m_themeManager = nullptr;

    QScrollArea* m_scrollArea = nullptr;
    FlowLayout* m_flowLayout = nullptr;
    QPushButton* m_syncBtn = nullptr;
    QPushButton* m_createBtn = nullptr;
    QLabel* m_syncLabel = nullptr;
    QLabel* m_errLabel = nullptr;

    QJsonArray m_data;
    QVector<SCPlaylistCard*> m_cards;
};
