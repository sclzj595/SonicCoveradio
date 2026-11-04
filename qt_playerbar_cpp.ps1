$content = @"
#include "PlayerBar.h"
#include "LyricOverlay.h"
#include "application/PlayerController.h"
#include "core/audio/AudioEngine.h"
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "service/sync/SyncClient.h"
#include "ui/sync/ContinuePlaybackDialog.h"
#include "utils/Logger.hpp"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QJsonObject>
#include <QUrl>
#include <QPixmap>
#include <QStyle>
#include <QMenu>
#include <QGuiApplication>
#include <QIcon>
#include <QSlider>
#include <QSettings>
#include <algorithm>

PlayerBar::PlayerBar(PlayerController* controller, ThemeManager* themeManager,
                       ImageLoader* imageLoader, QWidget* parent)
    : SCGlassWidget(parent)
    , m_controller(controller)
    , m_themeManager(themeManager)
    , m_imageLoader(imageLoader)
    , m_playlistMenu(new PlaylistMenu(imageLoader, themeManager, this))
{
    setupUi();

    QSettings settings("SonicCoveradio", "Player");
    m_lyricVisible = settings.value("lyricOverlayVisible", false).toBool();
    QTimer::singleShot(0, this, [this]() { applyLyricVisibility(false); });

    connect(m_controller, &PlayerController::songChanged,
            this, &PlayerBar::onSongChanged);
    connect(m_controller, &PlayerController::playbackStateChanged,
            this, &PlayerBar::onPlaybackStateChanged);
    connect(m_controller, &PlayerController::progressUpdated,
            this, &PlayerBar::onProgressUpdated);
    connect(m_controller, &PlayerController::modeChanged,
            this, &PlayerBar::onModeChanged);
    connect(m_controller, &PlayerController::lyricReady,
            this, &PlayerBar::onLyricReady);
    connect(m_controller, &PlayerController::statusMessageChanged,
            this, &PlayerBar::onStatusMessage);
    connect(m_controller, &PlayerController::queueChanged,
            this, &PlayerBar::onQueueChanged);

    connect(m_playlistMenu, &PlaylistMenu::trackSelected,
            this, &PlayerBar::onPlaylistTrackSelected);
    connect(m_playlistMenu, &PlaylistMenu::clearQueue,
            m_controller, &PlayerController::clearQueue);
    connect(m_playlistMenu, &PlaylistMenu::removeTrack,
            m_controller, &PlayerController::removeTrack);

    connect(m_themeManager, &ThemeManager::themeChanged,
            this, &PlayerBar::updateIcons);

    setVisible(false);
}

PlayerBar::~PlayerBar()
{
    delete m_progressTip;
    m_progressTip = nullptr;
}

void PlayerBar::setSyncClient(SyncClient* syncClient)
{
    m_syncClient = syncClient;
    if (m_syncClient) {
        connect(m_syncClient, &SyncClient::resumeAvailable,
                this, &PlayerBar::onResumeAvailable);
    }
}

void PlayerBar::onResumeAvailable(const QJsonObject& state)
{
    if (m_resumeDialog) {
        delete m_resumeDialog;
        m_resumeDialog = nullptr;
    }

    m_pendingResumeState = state;
    m_resumeDialog = new ContinuePlaybackDialog(state, this);
    connect(m_resumeDialog, &ContinuePlaybackDialog::continueRequested,
            this, &PlayerBar::onContinuePlaybackRequested);
    connect(m_resumeDialog, &ContinuePlaybackDialog::skipRequested,
            this, &PlayerBar::onSkipPlaybackRequested);

    m_resumeDialog->setAttribute(Qt::WA_DeleteOnClose);
    m_resumeDialog->exec();
}

void PlayerBar::onContinuePlaybackRequested()
{
    if (m_pendingResumeState.isEmpty()) return;

    QJsonObject song;
    song["musicId"] = m_pendingResumeState["musicId"];
    song["name"] = m_pendingResumeState["name"];
    song["artist"] = m_pendingResumeState["artist"];
    song["cover"] = m_pendingResumeState["coverUrl"];
    song["duration"] = m_pendingResumeState["durationMs"].toDouble() / 1000.0;

    playSong(song);

    qint64 posMs = m_pendingResumeState["positionMs"].toInt(0);
    m_controller->seekTo(posMs / 1000.0);

    m_pendingResumeState = QJsonObject();
}

void PlayerBar::onSkipPlaybackRequested()
{
    m_pendingResumeState = QJsonObject();
}
"@

$existing = Get-Content "g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\ui\playbar\PlayerBar.cpp" -Raw
$endOfDestructor = "PlayerBar::~PlayerBar\(\)\s*\{\s*delete m_progressTip;\s*m_progressTip = nullptr;\s*\}"
$replaceWith = "PlayerBar::~PlayerBar() { delete m_progressTip; m_progressTip = nullptr; }`n`n" + $content.Substring($content.IndexOf("void PlayerBar::setSyncClient"))

$result = $existing -replace $endOfDestructor, $replaceWith
Set-Content "g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\ui\playbar\PlayerBar.cpp" -Value $result -Encoding UTF8
