#pragma once

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QMediaPlayer>
#include <QTimer>
#include <QVector>
#include <memory>
#include <atomic>

#include "domain/PlaybackModels.h"
#include "domain/PlaybackStateMachine.h"
#include "domain/RetryPolicy.h"

class AudioEngine;
class PlaybackStateMachine;
class PlaybackSessionManager;
class PlaybackRepository;
class PlaylistQueue;
class PlaybackEventBus;
class NetworkService;
class PlayHistoryReporter;
class LocalCache;
class OfflineModeManager;
class PlaybackStatsService;
class LyricCache;

/**
 * @brief 播放器控制器（Phase 3：新架构唯一编排器）
 *
 * 职责：
 *  - 接收 UI 播放命令
 *  - 操作 PlaybackStateMachine（状态迁移）
 *  - 操作 PlaybackSessionManager（Session 生命周期）
 *  - 通过 PlaybackRepository 获取 URL
 *  - 驱动 AudioEngine
 */
class PlayerController : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlayerController)
public:
    explicit PlayerController(NetworkService* net, AudioEngine* engine,
                             LocalCache* cache, OfflineModeManager* offline,
                             PlaybackStatsService* stats, PlaybackEventBus* eventBus,
                             LyricCache* lyricCache, QObject* parent = nullptr);
    ~PlayerController() override;

    // ====== 播放控制 ======
    void playSong(const QJsonObject& song);
    void playPlaylist(const QJsonArray& tracks, int startIndex);
    void togglePlay();
    void playNext();
    void playPrev();
    void seekTo(double fraction);
    void togglePlayMode();
    bool resumeLastPlay();
    bool resumeLastPlaySilent();
    void savePlayState();

    // ====== 状态查询 ======
    QJsonObject currentSong() const;
    bool isPlaying() const;
    int playMode() const { return m_playMode; }
    AudioEngine* audioEngine() const { return m_engine; }
    PlaybackState currentState() const;

    // ====== 重试策略 ======
    void setRetryPolicy(const RetryPolicy& policy) { m_retryPolicy = policy; }
    const RetryPolicy& retryPolicy() const { return m_retryPolicy; }

    // ====== 自动切歌策略（与 RetryPolicy 解耦，独立控制） ======
    void setAutoNextOnExhausted(bool enabled) { m_autoNextOnExhausted = enabled; }
    bool autoNextOnExhausted() const { return m_autoNextOnExhausted; }

    // ====== 队列接口 ======
    const QVector<Song>& queueTracks() const;
    void clearQueue();
    void removeTrack(int index);

    // ====== 右键菜单队列扩展（D-1-A） ======
    void insertNext(const QJsonObject& song);      ///< 插入到当前曲之后（"下一首播放"）
    void appendToQueue(const QJsonObject& song);   ///< 追加到队尾（"最后播放"）

    QString currentLyric() const { return m_currentLyric; }
    QString currentTranslation() const { return m_currentTranslation; }

signals:
    void songChanged(const QJsonObject& song);
    void playbackStateChanged(bool playing);
    void progressUpdated(double currentTime, double duration, bool isPlaying);
    void modeChanged(int mode);
    void lyricReady(const QString& lrc);
    void translationReady(const QString& trans);
    void statusMessageChanged(const QString& suffix);
    void queueChanged(const QJsonArray& tracks, int index);
    /// 队列操作 Toast 提示（D-2-C：去重移动时触发，Phase 2+ 连接 SCToastWidget）
    void queueToastRequested(const QString& message);

private slots:
    void onEnginePositionChanged(qint64 pos);
    void onEngineDurationChanged(qint64 dur);
    void onEngineStateChanged(QMediaPlayer::PlaybackState state);
    void onEngineMediaStatusChanged(QMediaPlayer::MediaStatus status);
    void onEngineError(const QString& err);

private:
    void executePlay(const Song& song);
    void onUrlResult(Result<PlaybackUrl> result);
    void handleAutoNext();
    void handleUrlExhausted(const PlaybackError& error);  // ★ onUrlResult 最终失败处理
    void applyPendingSeek();
    bool loadLastState();  // ★ resumeLastPlay 公共逻辑
    QJsonArray tracksToJsonArray() const;
    void stopFetchUrlTimer();

    NetworkService* m_net = nullptr;
    AudioEngine* m_engine;
    std::unique_ptr<PlaybackStateMachine> m_stateMachine;
    std::unique_ptr<PlaybackSessionManager> m_sessionManager;
    std::unique_ptr<PlaybackRepository> m_repository;
    std::unique_ptr<PlaylistQueue> m_queue;
    PlaybackEventBus* m_eventBus;
    PlayHistoryReporter* m_historyReporter = nullptr;
    LocalCache* m_cache = nullptr;
    OfflineModeManager* m_offline = nullptr;

    RetryPolicy m_retryPolicy = RetryPolicies::standardQualityDegradation();
    int m_playMode = 0;

    Song m_currentSongDomain;
    QJsonObject m_currentSongJson;
    QString m_currentLyric;
    QString m_currentTranslation;

    qint64 m_pendingSeekMs = -1;
    bool m_sliderPressed = false;

    // ★ supervisor 超时计时器（Node 总超时 7s + 5s 缓冲 = 12s）
    QTimer* m_fetchUrlTimer = nullptr;

    std::atomic<bool> m_playInFlight{false};

    // ★ 自动切歌开关（从 RetryPolicy 中抽出，播放策略不应混入重试策略）
    bool m_autoNextOnExhausted = true;
};
