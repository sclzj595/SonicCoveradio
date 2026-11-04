#include "AudioEngine.h"
#include "utils/Logger.hpp"

#include <QThread>

// ====== QMediaPlayerBackend ======
QMediaPlayerBackend::QMediaPlayerBackend(QObject* parent)
    : IAudioBackend(parent)
    , m_player(new QMediaPlayer(this))
    , m_audioOut(new QAudioOutput(this))
{
    m_player->setAudioOutput(m_audioOut);
    m_audioOut->setVolume(0.8);

    // 直接连接（都在主线程）
    connect(m_player, &QMediaPlayer::positionChanged, this, &QMediaPlayerBackend::positionChanged);
    connect(m_player, &QMediaPlayer::durationChanged, this, &QMediaPlayerBackend::durationChanged);
    connect(m_player, &QMediaPlayer::playbackStateChanged, this, &QMediaPlayerBackend::stateChanged);
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, &QMediaPlayerBackend::mediaStatusChanged);
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString& err) {
        LOG_WARN("[QMediaPlayerBackend]" << "tid=" << QThread::currentThreadId() << " error:" << err);
        emit errorOccurred(err);
    });

    LOG_INFO("[QMediaPlayerBackend]" << "created on thread:" << QThread::currentThreadId());
}

void QMediaPlayerBackend::setSource(const QUrl& url) { m_player->setSource(url); }
bool QMediaPlayerBackend::hasSource() const { return !m_player->source().isEmpty(); }
void QMediaPlayerBackend::play() { m_player->play(); }
void QMediaPlayerBackend::pause() { m_player->pause(); }
void QMediaPlayerBackend::stop() { m_player->stop(); }
void QMediaPlayerBackend::setPosition(qint64 ms) { m_player->setPosition(ms); }
qint64 QMediaPlayerBackend::position() const { return m_player->position(); }
qint64 QMediaPlayerBackend::duration() const { return m_player->duration(); }
void QMediaPlayerBackend::setVolume(float v) { m_audioOut->setVolume(v); }
float QMediaPlayerBackend::volume() const { return m_audioOut->volume(); }
QMediaPlayer::PlaybackState QMediaPlayerBackend::state() const { return m_player->playbackState(); }


// ====== AudioEngine（Facade） ======
AudioEngine::AudioEngine(QObject* parent)
    : QObject(parent)
{
    // ★ 延迟初始化：QMediaPlayer/QAudioOutput 的 WMF 后端初始化可能阻塞主线程数百毫秒，
    // 构造时不创建后端，由调用方在事件循环启动后通过 initialize() 完成
}

void AudioEngine::initialize()
{
    if (m_initialized) return;
    m_initialized = true;

    auto* backend = new QMediaPlayerBackend(this);
    setBackend(backend);
}

void AudioEngine::setBackend(IAudioBackend* backend)
{
    if (!backend) return;

    // 断开旧后端
    if (m_backend) {
        disconnect(m_backend, nullptr, this, nullptr);
        if (m_ownsBackend) delete m_backend;
    }

    m_backend = backend;
    m_ownsBackend = (backend->parent() == this);

    // 转发新后端信号（Qt::AutoConnection：同线程直连，跨线程自动排队，适配未来 FFmpeg 后端）
    connect(m_backend, &IAudioBackend::positionChanged, this, &AudioEngine::positionChanged);
    connect(m_backend, &IAudioBackend::durationChanged, this, &AudioEngine::durationChanged);
    connect(m_backend, &IAudioBackend::stateChanged, this, &AudioEngine::stateChanged);
    connect(m_backend, &IAudioBackend::mediaStatusChanged, this, &AudioEngine::mediaStatusChanged);
    connect(m_backend, &IAudioBackend::errorOccurred, this, &AudioEngine::errorOccurred);

    LOG_INFO("[AudioEngine]" << "backend set, threadId=" << QThread::currentThreadId());
}

void AudioEngine::setSource(const QUrl& url) { if (!m_backend) { LOG_WARN("[AudioEngine] setSource: backend not initialized"); return; } m_backend->setSource(url); }
bool AudioEngine::hasSource() const { if (!m_backend) return false; return m_backend->hasSource(); }
void AudioEngine::play() { if (!m_backend) { LOG_WARN("[AudioEngine] play: backend not initialized"); return; } m_backend->play(); }
void AudioEngine::pause() { if (!m_backend) { LOG_WARN("[AudioEngine] pause: backend not initialized"); return; } m_backend->pause(); }
void AudioEngine::stop() { if (!m_backend) { LOG_WARN("[AudioEngine] stop: backend not initialized"); return; } m_backend->stop(); }
void AudioEngine::setPosition(qint64 ms) { if (!m_backend) { LOG_WARN("[AudioEngine] setPosition: backend not initialized"); return; } m_backend->setPosition(ms); }
qint64 AudioEngine::position() const { if (!m_backend) return 0; return m_backend->position(); }
qint64 AudioEngine::duration() const { if (!m_backend) return 0; return m_backend->duration(); }
void AudioEngine::setVolume(float v) { if (!m_backend) { LOG_WARN("[AudioEngine] setVolume: backend not initialized"); return; } m_backend->setVolume(v); }
float AudioEngine::volume() const { if (!m_backend) return 0.0f; return m_backend->volume(); }
QMediaPlayer::PlaybackState AudioEngine::state() const { if (!m_backend) return QMediaPlayer::StoppedState; return m_backend->state(); }

QMediaPlayer* AudioEngine::player() const
{
    if (auto* qmb = qobject_cast<QMediaPlayerBackend*>(m_backend))
        return qmb->player();
    return nullptr;
}

QString AudioEngine::threadDiagnostic() const
{
    return QString("AudioEngine(tid=%1) backend(tid=%2)")
        .arg(reinterpret_cast<quintptr>(QThread::currentThreadId()))
        .arg(reinterpret_cast<quintptr>(m_backend ? m_backend->thread()->currentThreadId() : 0));
}
