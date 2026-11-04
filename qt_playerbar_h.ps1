$content = @"
#pragma once

#include <QPushButton>
#include <QSlider>
#include <QLabel>
#include <QJsonObject>
#include <QJsonArray>

#include "ui/widgets/SCGlassWidget.h"
#include "ui/playbar/PlaylistMenu.h"

class LyricOverlay;
class PlayerController;
class ThemeManager;
class ImageLoader;
class QHBoxLayout;
class SyncClient;
class ContinuePlaybackDialog;

class PlayerBar : public SCGlassWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlayerBar)

public:
    explicit PlayerBar(PlayerController* controller, ThemeManager* themeManager,
                       ImageLoader* imageLoader, QWidget* parent = nullptr);
    ~PlayerBar() override;

    void setLyricOverlay(LyricOverlay* overlay);
    void setVisibilitySuppressed(bool suppressed);
    void initEngine();
    void setSyncClient(SyncClient* syncClient);

    PlayerController* controller() const { return m_controller; }

signals:
    void fullLyricRequested(const QJsonObject& song);
    void progressUpdated(double currentTime, double duration, bool isPlaying);

public slots:
    void playSong(const QJsonObject& song);
    void playPlaylist(const QJsonArray& tracks, int startIndex);
    void togglePlay();
    void playNext();
    void playPrev();
    void seekTo(double fraction);
    void togglePlayMode();
    void setSpeed(double rate);
    void toggleABRepeat();
    void toggleLyricOverlay();
    void volumeUp();
    void volumeDown();
    void toggleMute();
    bool resumeLastPlay();
    bool resumeLastPlaySilent();
    void savePlayState();

protected:
    bool eventFilter(QObject* obj, QEvent* ev) override;

private slots:
    void onSongChanged(const QJsonObject& song);
    void onPlaybackStateChanged(bool playing);
    void onProgressUpdated(double cur, double dur, bool playing);
    void onModeChanged(int mode);
    void onLyricReady(const QString& lrc);
    void onStatusMessage(const QString& suffix);
    void onQueueChanged(const QJsonArray& tracks, int index);
    void onPlaylistTrackSelected(int index);
    void onResumeAvailable(const QJsonObject& state);
    void onContinuePlaybackRequested();
    void onSkipPlaybackRequested();

private:
    void setupUi();
    void setupCoverArea(QHBoxLayout* layout);
    void setupInfoSection(QHBoxLayout* layout);
    void setupProgressBar(QHBoxLayout* layout);
    void setupTransportControls(QHBoxLayout* layout);
    void setupAdvancedControls(QHBoxLayout* layout);
    void setupVolumeControl(QHBoxLayout* layout);
    void loadCover(const QString& url);
    void updateModeBtn(int mode);
    void updateIcons();
    QString elideText(QLabel* lbl, const QString& text) const;
    void updateProgressTooltip(const QPoint& pos);
    void applyLyricVisibility(bool save);

    QPushButton* m_cover = nullptr;
    QLabel* m_nameLabel = nullptr;
    QLabel* m_artistLabel = nullptr;
    QSlider* m_progress = nullptr;
    QSlider* m_volumeSlider = nullptr;
    QPushButton* m_playBtn = nullptr;
    QPushButton* m_prevBtn = nullptr;
    QPushButton* m_nextBtn = nullptr;
    QPushButton* m_modeBtn = nullptr;
    QPushButton* m_speedBtn = nullptr;
    QPushButton* m_abBtn = nullptr;
    QPushButton* m_playlistBtn = nullptr;
    QLabel* m_progressTip = nullptr;
    QPushButton* m_lyricBtn = nullptr;
    QPushButton* m_volBtn = nullptr;
    PlaylistMenu* m_playlistMenu = nullptr;

    LyricOverlay* m_lyricOverlay = nullptr;
    PlayerController* m_controller = nullptr;
    ThemeManager* m_themeManager = nullptr;
    ImageLoader* m_imageLoader = nullptr;
    SyncClient* m_syncClient = nullptr;
    ContinuePlaybackDialog* m_resumeDialog = nullptr;

    bool m_sliderPressed = false;
    bool m_lyricVisible = false;
    QString m_currentName;
    QString m_statusSuffix;
    QJsonObject m_currentSong;
    QJsonArray m_currentQueue;
    int m_currentQueueIndex = -1;

    bool m_abActive = false;
    double m_abPointA = -1;
    double m_abPointB = -1;

    bool m_isMuted = false;
    int m_lastVolume = 70;
    double m_currentDuration = 0.0;

    bool m_visibilitySuppressed = false;

    QPixmap m_currentCover;

    QJsonObject m_pendingResumeState;
};
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\ui\playbar\PlayerBar.h" -Value $content -Encoding UTF8
