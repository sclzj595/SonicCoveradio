#include "application/PlayerController.h"

#include "core/audio/AudioEngine.h"
#include "core/network/NetworkService.h"
#include "service/offline/LocalCache.h"
#include "service/offline/OfflineModeManager.h"

#include "domain/PlaybackStateMachine.h"
#include "domain/PlaybackSessionManager.h"
#include "domain/PlaybackEventBus.h"
#include "domain/PlaylistQueue.h"
#include "repository/PlaybackRepository.h"

#include "application/PlayHistoryReporter.h"

#include "utils/Logger.hpp"

#include <QThread>
#include <QTimer>
#include <algorithm>

PlayerController::PlayerController(NetworkService* net, AudioEngine* engine,
                                   LocalCache* cache, OfflineModeManager* offline,
                                   PlaybackStatsService* stats, PlaybackEventBus* eventBus,
                                   LyricCache* lyricCache, QObject* parent)
    : QObject(parent)
    , m_net(net)
    , m_engine(engine)
    , m_stateMachine(std::make_unique<PlaybackStateMachine>(this))
    , m_sessionManager(std::make_unique<PlaybackSessionManager>(this))
    , m_repository(std::make_unique<PlaybackRepository>(net, this))
    , m_queue(std::make_unique<PlaylistQueue>())
    , m_eventBus(eventBus)
    , m_historyReporter(new PlayHistoryReporter(net, stats, this))
    , m_cache(cache)
    , m_offline(offline)
{
    m_repository->setLyricCache(lyricCache);

    connect(m_engine, &AudioEngine::positionChanged,
            this, &PlayerController::onEnginePositionChanged);
    connect(m_engine, &AudioEngine::durationChanged,
            this, &PlayerController::onEngineDurationChanged);
    connect(m_engine, &AudioEngine::stateChanged,
            this, &PlayerController::onEngineStateChanged);
    connect(m_engine, &AudioEngine::mediaStatusChanged,
            this, &PlayerController::onEngineMediaStatusChanged);
    connect(m_engine, &AudioEngine::errorOccurred,
            this, &PlayerController::onEngineError);

    connect(m_stateMachine.get(), &PlaybackStateMachine::stateChanged,
            m_eventBus, &PlaybackEventBus::publishStateChanged);

    LOG_INFO("[PlayerController]" << "v3.0 created, thread=" << QThread::currentThreadId());
}

PlayerController::~PlayerController() = default;

// ============================================================
// 队列 JSON 转换（UI 兼容层）
// ============================================================
QJsonArray PlayerController::tracksToJsonArray() const
{
    QJsonArray arr;
    for (const auto& song : m_queue->tracks())
        arr.append(song.toJson());
    return arr;
}

const QVector<Song>& PlayerController::queueTracks() const
{
    return m_queue->tracks();
}

void PlayerController::clearQueue()
{
    m_queue->clear();
    emit queueChanged(tracksToJsonArray(), m_queue->currentIndex());
}

void PlayerController::removeTrack(int index)
{
    if (index < 0 || index >= m_queue->size()) return;
    m_queue->removeAt(index);
    emit queueChanged(tracksToJsonArray(), m_queue->currentIndex());
}

// ============================================================
// 右键菜单队列扩展（D-1-A）
// ============================================================

void PlayerController::insertNext(const QJsonObject& songObj)
{
    Song song = Song::fromJson(songObj);
    if (!song.isValid()) {
        LOG_WARN("[PlayerController]" << "insertNext: invalid song");
        return;
    }
    bool moved = m_queue->insertAfterCurrent(song);
    emit queueChanged(tracksToJsonArray(), m_queue->currentIndex());
    // D-2-C: 去重移动时 Toast 提示（Phase 2+ 连接 SCToastWidget）
    if (moved) {
        emit queueToastRequested(QString::fromUtf8("已在队列中,已移动到下一首位置"));
    }
}

void PlayerController::appendToQueue(const QJsonObject& songObj)
{
    Song song = Song::fromJson(songObj);
    if (!song.isValid()) {
        LOG_WARN("[PlayerController]" << "appendToQueue: invalid song");
        return;
    }
    // 队列已存在同曲时提示，不重复追加
    if (m_queue->findSong(song.musicId) >= 0) {
        emit queueToastRequested(QString::fromUtf8("已在队列中"));
        return;
    }
    m_queue->append(song);
    emit queueChanged(tracksToJsonArray(), m_queue->currentIndex());
}

// ============================================================
// 播放控制
// ============================================================

void PlayerController::playSong(const QJsonObject& songObj)
{
    if (songObj.isEmpty()) return;

    if (m_currentSongDomain.musicId > 0 && m_currentSongDomain.musicId != Song::fromJson(songObj).musicId) {
        qint64 pos = m_engine->position();
        qint64 dur = m_engine->duration();
        if (dur > 0 && pos >= dur * 0.95)
            m_historyReporter->recordSongEnded(m_currentSongDomain.musicId, dur, pos);
        else
            m_historyReporter->recordSongSkipped(m_currentSongDomain.musicId, pos);
    }

    Song song = Song::fromJson(songObj);
    if (!song.isPlayable()) {
        // ★ Bug诊断：打印完整JSON，定位播放失败的解析原因
        LOG_WARN("[PlayerController]" << "playSong: unplayable song"
                  << "| musicId=" << song.musicId
                  << "| name=" << song.name.left(30)
                  << "| artist=" << song.artist.left(20)
                  << "| cover=" << song.coverUrl.left(50)
                  << "| duration=" << song.durationMs
                  << "| source=" << song.sourcePlatform
                  << "| sourceId=" << song.sourceId
                  << "| rawKeys=" << songObj.keys().join(","));
        return;
    }

    // ★ 切歌/快速操作：如果当前有进行中的请求，先取消它，不阻塞新请求
    if (m_playInFlight) {
        LOG_INFO("[PlayerController]" << "playSong: interrupting in-flight request for new song=" << song.musicId);
        m_sessionManager->cancelCurrent();
        stopFetchUrlTimer();
        m_engine->stop();
        m_stateMachine->reset();
        m_playInFlight = false;
    }
    m_playInFlight = true;

    // ★ 取消上一个请求的 supervisor 超时计时器（切歌场景）
    stopFetchUrlTimer();

    // 更新 Song 队列
    int found = m_queue->findSong(song.musicId);
    if (found >= 0) {
        m_queue->moveTo(found);
    } else {
        if (m_queue->isEmpty()) {
            m_queue->setSingle(song);
        } else {
            m_queue->append(song);
            m_queue->moveTo(m_queue->size() - 1);
        }
    }

    m_currentSongDomain = song;
    m_currentSongJson = songObj;
    // ★ 五级网络韧性重试（仿 Mineradio 服务端降级模式）：
    // Mineradio 的 5 级降级在 Node 服务端执行（song_url_v1 逐级探测），
    // Qt 客户端侧的 5 次重试用于处理网络瞬断、网关异常等恢复场景，
    // 每次间隔指数退避（300ms → 390ms → 507ms → 659ms → 857ms）。
    // Node proxy 内部已自行完成 jymaster→hires→lossless→exhigh→standard 音质探测。
    m_retryPolicy = RetryPolicies::standardQualityDegradation();

    // 通知 UI
    emit songChanged(songObj);
    emit queueChanged(tracksToJsonArray(), m_queue->currentIndex());

    m_historyReporter->recordSongStarted(song.musicId, song.durationMs);
    m_historyReporter->recordPlayHistory(song.musicId);

    // 持久化
    if (m_cache) m_cache->savePlayHistory(songObj);
    savePlayState();

    // 状态机
    if (!m_stateMachine->fire(PlaybackTrigger::RequestPlay)) {
        LOG_WARN("[PlayerController]" << "state machine denied play request, state="
                  << playbackStateLabel(m_stateMachine->state()));
        m_playInFlight = false;  // ★ 防止锁泄漏：状态机拒绝时释放重入锁
        return;
    }

    executePlay(song);
}

void PlayerController::executePlay(const Song& song)
{
    auto* session = m_sessionManager->createSession(song, m_retryPolicy.qualityForAttempt(0));
    if (!session) {
        m_playInFlight = false;
        emit statusMessageChanged(QString::fromUtf8(" (播放失败)"));
        return;
    }
    session->markFetching();

    quint64 sessionId = session->sessionId;

    // ★ 立即请求歌词（不依赖 URL 获取成功）
    m_repository->fetchLyric(song, [this, sessionId](const LyricData& data) {
        if (m_sessionManager->activeSessionId() != sessionId) return;
        if (!data.lyric.isEmpty()) {
            m_currentLyric = data.lyric;
            emit lyricReady(data.lyric);
        }
        if (!data.translation.isEmpty()) {
            m_currentTranslation = data.translation;
            emit translationReady(data.translation);
        }
    });

    m_fetchUrlTimer = new QTimer(this);
    m_fetchUrlTimer->setSingleShot(true);
    connect(m_fetchUrlTimer, &QTimer::timeout, this, [this, sessionId]() {
        m_playInFlight = false;
        if (m_sessionManager->activeSessionId() == sessionId
            && m_stateMachine->state() == PlaybackState::FetchingUrl) {
            LOG_WARN("[PlayerController]" << "fetchUrl supervisor timeout, forcing state recovery"
                      << " sessionId=" << sessionId);
            m_stateMachine->fire(PlaybackTrigger::UrlFetchFailed);
            m_stateMachine->fire(PlaybackTrigger::RetryExhausted);
            emit statusMessageChanged(QString::fromUtf8(" (请求超时)"));
        }
        m_fetchUrlTimer->deleteLater();
        m_fetchUrlTimer = nullptr;
    });
    m_fetchUrlTimer->start(12000);

    if (m_offline && !m_offline->isOnline()) {
        QString cachedUrl = m_offline->cachedUrl(song.musicId);
        if (!cachedUrl.isEmpty()) {
            LOG_INFO("[PlayerController]" << "offline mode: using cached URL for" << song.musicId);
            PlaybackUrl pbUrl;
            pbUrl.url = QUrl(cachedUrl);
            pbUrl.quality = AudioQuality::Standard;
            pbUrl.isTrial = false;
            onUrlResult(Result<PlaybackUrl>::success(pbUrl));
            return;
        }
    }

    m_repository->fetchWithRetry(song, m_retryPolicy,
        [this, sessionId](Result<PlaybackUrl> result) {
            if (m_sessionManager->activeSessionId() != sessionId) {
                LOG_DEBUG("[PlayerController]" << "session expired, discarding url result"
                          << " sessionId=" << sessionId);
                return;
            }
            onUrlResult(std::move(result));
        });
}

void PlayerController::stopFetchUrlTimer()
{
    if (m_fetchUrlTimer) {
        m_fetchUrlTimer->stop();
        m_fetchUrlTimer->deleteLater();
        m_fetchUrlTimer = nullptr;
    }
}

void PlayerController::onUrlResult(Result<PlaybackUrl> result)
{
    // ★ 收到网络响应后立即停止 supervisor 超时计时器，无论成功/失败
    stopFetchUrlTimer();

    auto* session = m_sessionManager->activeSession();
    if (!session) { m_playInFlight = false; return; }

    if (result.isSuccess()) {
        m_playInFlight = false;  // ★ URL 获取成功，释放重入锁

        auto& url = result.value();
        // ★ Iter5: 缓存播放URL（供离线模式使用）
        if (m_offline) m_offline->cacheUrl(session->song.musicId, url.url.toString());

        m_stateMachine->fire(PlaybackTrigger::UrlFetched);
        session->markPreparing(url);

        m_engine->setSource(url.url);
        m_engine->play();

        if (url.isTrial)
            emit statusMessageChanged(QString::fromUtf8("  (试听片段)"));

    } else {
        // ★ 兜底降级：如果当前失败不是 Standard 音质，最后一搏试用 Standard
        if (result.error().attemptedQuality != AudioQuality::Standard
            && result.error().attemptedQuality != AudioQuality::Unknown) {
            LOG_INFO("[PlayerController]" << "last-resort fallback to Standard, attempted="
                      << audioQualityLabel(result.error().attemptedQuality));

            RetryPolicy fallbackPolicy;
            fallbackPolicy.maxRetries = 1;
            fallbackPolicy.qualityChain = {AudioQuality::Standard};

            auto fallbackSessionId = session->sessionId;
            m_repository->fetchWithRetry(session->song, fallbackPolicy,
                [this, fallbackSessionId](Result<PlaybackUrl> fallbackResult) {
                    if (m_sessionManager->activeSessionId() != fallbackSessionId) return;
                    if (fallbackResult.isSuccess()) {
                        onUrlResult(std::move(fallbackResult));
                    } else {
                        handleUrlExhausted(fallbackResult.error());
                    }
                });
            return;
        }

        handleUrlExhausted(result.error());
    }
}

void PlayerController::playPlaylist(const QJsonArray& tracks, int startIndex)
{
    QVector<Song> songs;
    for (const auto& t : tracks) {
        Song s = Song::fromJson(t.toObject());
        if (s.isValid()) songs.append(s);
    }
    m_queue->setQueue(songs, startIndex);
    emit queueChanged(tracksToJsonArray(), m_queue->currentIndex());

    if (startIndex >= 0 && startIndex < songs.size()) {
        Song song = songs[startIndex];
        m_currentSongDomain = song;
        m_currentSongJson = tracks[startIndex].toObject();
        m_retryPolicy = RetryPolicies::standardQualityDegradation();

        emit songChanged(m_currentSongJson);
        m_historyReporter->recordSongStarted(song.musicId, song.durationMs);
        m_historyReporter->recordPlayHistory(song.musicId);
        if (m_cache) m_cache->savePlayHistory(m_currentSongJson);
        savePlayState();

        if (m_stateMachine->fire(PlaybackTrigger::RequestPlay)) {
            executePlay(song);
        } else {
            LOG_WARN("[PlayerController]" << "state machine denied play request, state="
                      << playbackStateLabel(m_stateMachine->state()));
        }
    }
}

void PlayerController::togglePlay()
{
    auto state = m_stateMachine->state();
    if (state == PlaybackState::Playing) {
        m_engine->pause();
    } else if (state == PlaybackState::Paused) {
        if (m_engine->hasSource()) m_engine->play();
    } else if (state == PlaybackState::Buffering) {
        m_engine->pause();
    } else if (state == PlaybackState::Error) {
        if (!m_currentSongJson.isEmpty()) {
            playSong(m_currentSongJson);
        }
    }
}

void PlayerController::playNext()
{
    int next = m_queue->nextIndex(m_playMode);
    if (next < 0) return;
    m_queue->moveTo(next);
    playSong(m_queue->current().toJson());
}

void PlayerController::playPrev()
{
    int prev = m_queue->prevIndex(m_playMode);
    if (prev < 0) return;
    m_queue->moveTo(prev);
    playSong(m_queue->current().toJson());
}

void PlayerController::seekTo(double fraction)
{
    qint64 d = m_engine->duration();
    if (d > 0) m_engine->setPosition(static_cast<qint64>(fraction * d));
}

void PlayerController::togglePlayMode()
{
    m_playMode = (m_playMode + 1) % 3;
    emit modeChanged(m_playMode);
}

bool PlayerController::resumeLastPlay()
{
    if (!loadLastState()) return false;
    playSong(m_currentSongJson);
    return true;
}

bool PlayerController::resumeLastPlaySilent()
{
    if (!loadLastState()) return false;
    emit songChanged(m_currentSongJson);
    emit queueChanged(tracksToJsonArray(), m_queue->currentIndex());
    if (m_cache) m_cache->savePlayHistory(m_currentSongJson);
    return true;
}

bool PlayerController::loadLastState()
{
    if (!m_cache) return false;
    QJsonObject state = m_cache->loadPlayState();
    if (state.isEmpty() || !state.contains("song")) return false;
    QJsonObject song = state["song"].toObject();
    if (song.isEmpty()) return false;

    Song s = Song::fromJson(song);
    m_queue->setSingle(s);
    m_playMode = state["playMode"].toInt(0);
    emit modeChanged(m_playMode);
    m_pendingSeekMs = state["positionMs"].toVariant().toLongLong();

    m_currentSongDomain = s;
    m_currentSongJson = song;
    return true;
}

void PlayerController::savePlayState()
{
    if (m_currentSongJson.isEmpty() || m_queue->isEmpty() || !m_cache) return;
    m_cache->savePlayState(
        m_currentSongJson, m_queue->currentIndex(),
        m_engine->position(), m_playMode);
}

void PlayerController::handleAutoNext()
{
    // ★ 防止无限递归：队列只有1首歌时 nextIndex 返回自身，导致 playSong → fail → autoNext → 重入
    int curIdx = m_queue->currentIndex();
    int nextIdx = m_queue->nextIndex(m_playMode);
    if (nextIdx >= 0 && nextIdx != curIdx) {
        m_queue->moveTo(nextIdx);
        // ★ 异步调度：切断 onUrlResult → handleAutoNext → playSong 同步调用链
        // 原理：handleAutoNext 立即返回 → EventLoop 下一帧才执行 playSong
        // 即使队列所有歌都无效，也只会逐帧失败，不会同步递归爆栈
        auto nextSong = m_queue->current();
        QMetaObject::invokeMethod(this, [this, nextSong]() {
            playSong(nextSong.toJson());
        }, Qt::QueuedConnection);
        emit statusMessageChanged(QString::fromUtf8(" (当前歌曲不可播放，已自动跳过)"));
    } else {
        // 没有其他歌曲可切换 → 停止
        m_engine->stop();
        m_stateMachine->fire(PlaybackTrigger::Cancel);
        emit statusMessageChanged(QString::fromUtf8(" (歌曲无法播放)"));
    }
}

void PlayerController::handleUrlExhausted(const PlaybackError& error)
{
    m_playInFlight = false;  // ★ 释放重入锁（在 handleAutoNext 可能触发新 playSong 之前）
    m_stateMachine->fire(PlaybackTrigger::UrlFetchFailed);
    m_stateMachine->fire(PlaybackTrigger::RetryExhausted);
    if (auto* s = m_sessionManager->activeSession())
        s->markError(error);
    emit statusMessageChanged(QString::fromUtf8(" (") + error.userFriendlyMessage()
                              + QString::fromUtf8(")"));
    if (m_autoNextOnExhausted)
        handleAutoNext();
}

void PlayerController::applyPendingSeek()
{
    if (m_pendingSeekMs > 0) {
        qint64 dur = m_engine->duration();
        if (dur > 1000) {
            m_engine->setPosition((std::min)(m_pendingSeekMs, dur));
            m_pendingSeekMs = -1;
        }
    }
}

QJsonObject PlayerController::currentSong() const { return m_currentSongJson; }
bool PlayerController::isPlaying() const { return m_stateMachine->state() == PlaybackState::Playing; }
PlaybackState PlayerController::currentState() const { return m_stateMachine->state(); }

// ============================================================
// AudioEngine 信号转发
// ============================================================

void PlayerController::onEnginePositionChanged(qint64 pos)
{
    double sec = pos / 1000.0;
    double dur = m_engine->duration() > 0 ? m_engine->duration() / 1000.0 : 0;
    emit progressUpdated(sec, dur, isPlaying());
}

void PlayerController::onEngineDurationChanged(qint64 dur)
{
    Q_UNUSED(dur);
    applyPendingSeek();
}

void PlayerController::onEngineStateChanged(QMediaPlayer::PlaybackState s)
{
    bool playing = (s == QMediaPlayer::PlayingState);

    if (playing) {
        m_stateMachine->fire(PlaybackTrigger::MediaPlaying);
        if (auto* session = m_sessionManager->activeSession())
            session->markPlaying();
    } else if (s == QMediaPlayer::PausedState) {
        m_stateMachine->fire(PlaybackTrigger::MediaPaused);
        if (auto* session = m_sessionManager->activeSession())
            session->markPaused();
    } else if (s == QMediaPlayer::StoppedState) {
        m_stateMachine->fire(PlaybackTrigger::MediaStopped);
    }

    emit playbackStateChanged(playing);
}

void PlayerController::onEngineMediaStatusChanged(QMediaPlayer::MediaStatus st)
{
    if (st == QMediaPlayer::EndOfMedia) {
        m_stateMachine->fire(PlaybackTrigger::MediaEnded);
        m_sessionManager->finishCurrent(PlaybackSessionState::Finished);

        // ★ P2: 播放统计 - 歌曲自然结束
        if (m_currentSongDomain.musicId > 0) {
            qint64 dur = m_engine->duration();
            m_historyReporter->recordSongEnded(m_currentSongDomain.musicId, dur, dur);
        }

        if (m_playMode == 1) {
            m_engine->setPosition(0);
            m_engine->play();
        } else {
            int nextIdx = m_queue->nextIndex(m_playMode);
            if (nextIdx >= 0) {
                m_queue->moveTo(nextIdx);
                // ★ 异步调度：切断 Qt 信号 → playSong 的同步调用链，与 handleAutoNext 统一风格
                auto nextSong = m_queue->current();
                QMetaObject::invokeMethod(this, [this, nextSong]() {
                    playSong(nextSong.toJson());
                }, Qt::QueuedConnection);
            }
        }
    } else if (st == QMediaPlayer::BufferingMedia || st == QMediaPlayer::BufferedMedia) {
        m_stateMachine->fire(PlaybackTrigger::MediaBuffering);
    } else if (st == QMediaPlayer::LoadedMedia) {
        m_stateMachine->fire(PlaybackTrigger::MediaLoaded);
    }
}

void PlayerController::onEngineError(const QString& err)
{
    LOG_WARN("[PlayerController]" << "audio engine error:" << err);

    PlaybackError pErr = {PlaybackErrorCode::MediaError, err};
    if (auto* session = m_sessionManager->activeSession())
        session->markError(pErr);

    m_stateMachine->fire(PlaybackTrigger::MediaError);
    emit statusMessageChanged(QString::fromUtf8(" (播放失败)"));
}


