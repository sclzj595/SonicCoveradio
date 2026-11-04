#pragma once

#include "ui/widgets/SCCard.h"

#include <QLabel>
#include <QJsonObject>
#include <QGraphicsOpacityEffect>
#include <QPushButton>

class ImageLoader;
class ThemeManager;

/**
 * @brief 歌单网格卡片（首页推荐歌单 + 歌单列表页使用）
 *
 * 职责：
 *  - 内部布局在构造时一次性创建（cover + name + 来源标签 + 歌曲数）
 *  - 通过 setPlaylist() / setSkeleton() 更新数据，避免反复 new/delete
 *  - 持有 m_coverUrl 用于图片回调校验，防止控件复用导致串图
 *  - 支持响应式封面（占满卡片宽度）
 *  - 支持悬停效果（上移 + 阴影 + 边框高亮）
 *  - 支持操作按钮（删除/复制，hover 显示）
 *
 * 复用模式同 SCSongCard。
 */
class SCPlaylistCard : public SCCard
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SCPlaylistCard)

public:
    explicit SCPlaylistCard(ImageLoader* imageLoader, ThemeManager* themeManager,
                            QWidget* parent = nullptr);
    ~SCPlaylistCard() override = default;

    void setPlaylist(const QJsonObject& playlist, const QString& source = QString());
    void setSkeleton();
    void clear();

    int playlistId() const { return m_playlistId; }
    QString coverUrl() const { return m_coverUrl; }
    QJsonObject playlist() const { return m_playlist; }
    void loadCoverIfNeeded();

signals:
    void playRequested(int playlistId);
    void playNextRequested(int playlistId);
    void viewDetailRequested(int playlistId);
    void deleteRequested(int playlistId);
    void copyLinkRequested(int playlistId);
    void clicked();

protected:
    void showEvent(QShowEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    void buildUi();
    void loadCover(const QString& url);
    void updateCoverSize();
    void resetSkeletonStyle();

    ImageLoader*    m_imageLoader;
    ThemeManager*   m_themeManager;

    QLabel* m_coverLabel = nullptr;
    QLabel* m_nameLabel  = nullptr;
    QLabel* m_sourceBadge = nullptr;
    QLabel* m_countLabel = nullptr;
    QPushButton* m_deleteBtn = nullptr;
    QPushButton* m_copyBtn = nullptr;

    QGraphicsOpacityEffect* m_coverOpacityEffect = nullptr;

    int     m_playlistId = 0;
    QString m_coverUrl;
    bool    m_coverLoaded = false;
    QJsonObject m_playlist;
};
