#pragma once

#include <QMenu>
#include <QListWidget>
#include <QJsonObject>
#include <QJsonArray>
#include <QPixmap>
#include <QWidget>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>

class ImageLoader;
class ThemeManager;

/**
 * @brief 播放队列中的单个曲目行
 *
 * 特点：
 *  - 序号 + 歌曲名 + 歌手 + 时长
 *  - resizeEvent 中自动重新计算文字省略，不再硬编码宽度
 *  - 当前播放曲目名称使用主题色
 *  - 支持右键菜单
 */
class PlaylistTrackRow : public QWidget
{
    Q_OBJECT
public:
    explicit PlaylistTrackRow(int index, const QJsonObject& song, bool isCurrent, QWidget* parent = nullptr);

    void setCurrent(bool isCurrent);
    int trackIndex() const { return m_index; }
    QString songName() const { return m_songName; }
    QString artistName() const { return m_artistName; }

signals:
    void playRequested(int index);
    void removeRequested(int index);
    void likeRequested(int index);
    void copyNameRequested(int index);

protected:
    void resizeEvent(QResizeEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    void updateElidedText();

    int     m_index;
    QString m_songName;
    QString m_artistName;
    QString m_duration;
    bool    m_isCurrent;

    QLabel* m_numLabel;
    QLabel* m_nameLabel;
    QLabel* m_artistLabel;
    QLabel* m_timeLabel;
    QVBoxLayout* m_infoLayout;
    QHBoxLayout* m_rootLayout;
};

class PlaylistMenu : public QMenu
{
    Q_OBJECT

public:
    explicit PlaylistMenu(ImageLoader* imageLoader, ThemeManager* themeManager, QWidget* parent = nullptr);

    void setTracks(const QJsonArray& tracks, int currentIndex);

signals:
    void trackSelected(int index);
    void clearQueue();
    void removeTrack(int index);
    void likeTrack(int index);

private slots:
    void onItemClicked(QListWidgetItem* item);

private:
    QListWidget* m_listWidget;
    QLabel* m_countLabel;
    int m_currentIndex;
    ImageLoader* m_imageLoader;
    ThemeManager* m_themeManager;
};
