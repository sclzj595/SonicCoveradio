#pragma once

#include "ui/widgets/SCCard.h"

#include <QLabel>
#include <QJsonObject>
#include <QGraphicsOpacityEffect>

class ImageLoader;
class ThemeManager;

class SCSongCard : public SCCard
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SCSongCard)

public:
    enum class Mode {
        Song,
        Ranking
    };

    explicit SCSongCard(ImageLoader* imageLoader, ThemeManager* themeManager,
                        Mode mode = Mode::Song, QWidget* parent = nullptr);
    ~SCSongCard() override = default;

    void setSong(const QJsonObject& song);

    void setRanking(const QJsonObject& ranking, int index);

    void setSkeleton();

    void clear();

    QJsonObject song() const { return m_song; }

    QString coverUrl() const { return m_coverUrl; }

    void loadCoverIfNeeded();

    void applyTheme();

signals:
    void playRequested(const QJsonObject& song);
    void playNextRequested(const QJsonObject& song);
    void likeRequested(const QJsonObject& song);
    void addToPlaylistRequested(const QJsonObject& song);
    void viewAlbumRequested(const QJsonObject& song);
    void copySongNameRequested(const QString& name);

protected:
    void showEvent(QShowEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    void buildUi();
    void loadCover(const QString& url);
    void startSkeletonAnimation();
    void resetSkeletonStyle();

    ImageLoader*    m_imageLoader;
    ThemeManager*   m_themeManager;
    Mode            m_mode;

    QLabel* m_indexLabel = nullptr;
    QLabel* m_coverLabel = nullptr;
    QLabel* m_nameLabel  = nullptr;
    QLabel* m_artistLabel = nullptr;
    QLabel* m_durationLabel = nullptr;

    QGraphicsOpacityEffect* m_coverOpacityEffect = nullptr;

    QJsonObject m_song;
    QString     m_coverUrl;
    bool        m_coverLoaded = false;
    QString     m_contextMenuStyle;
};
