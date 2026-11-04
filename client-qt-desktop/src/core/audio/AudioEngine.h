#pragma once

#include <QObject>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QUrl>
#include <memory>

/**
 * @brief 音频后端抽象接口（Strategy 模式）
 *
 * 设计意图：
 *  - 当前实现：QMediaPlayerBackend（Qt6 原生，运行在主线程）
 *  - 未来实现：FFmpegBackend（可在独立 AudioThread 运行，支持更多格式）
 *  - AudioEngine 通过此接口切换后端，业务层无感知
 *
 * 注意：Qt6 QMediaPlayer 必须在主线程创建和使用，
 * 因此当前后端仍运行在主线程。Future FFmpeg 后端将移入 AudioThread。
 */
class IAudioBackend : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(IAudioBackend)
public:
    explicit IAudioBackend(QObject* parent = nullptr) : QObject(parent) {}
    ~IAudioBackend() override = default;

    virtual void setSource(const QUrl& url) = 0;
    virtual bool hasSource() const = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    virtual void setPosition(qint64 ms) = 0;
    virtual qint64 position() const = 0;
    virtual qint64 duration() const = 0;
    virtual void setVolume(float v) = 0;
    virtual void setPlaybackRate(qreal rate) = 0;
    virtual float volume() const = 0;
    virtual QMediaPlayer::PlaybackState state() const = 0;

signals:
    void positionChanged(qint64 pos);
    void durationChanged(qint64 dur);
    void stateChanged(QMediaPlayer::PlaybackState state);
    void mediaStatusChanged(QMediaPlayer::MediaStatus status);
    void errorOccurred(const QString& errorString);
};


/**
 * @brief Qt6 QMediaPlayer 后端（默认实现）
 *
 * 运行在主线程（Qt6 QMediaPlayer 限制）。
 * 所有信号通过直接连接转发给 AudioEngine。
 */
class QMediaPlayerBackend : public IAudioBackend
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(QMediaPlayerBackend)
public:
    explicit QMediaPlayerBackend(QObject* parent = nullptr);
    ~QMediaPlayerBackend() override = default;

    void setSource(const QUrl& url) override;
    bool hasSource() const override;
    void play() override;
    void pause() override;
    void stop() override;
    void setPosition(qint64 ms) override;
    qint64 position() const override;
    qint64 duration() const override;
    void setVolume(float v) override;
    void setPlaybackRate(qreal rate) override { if (m_player) m_player->setPlaybackRate(rate); }
    float volume() const override;
    QMediaPlayer::PlaybackState state() const override;

    QMediaPlayer* player() const { return m_player; }

private:
    QMediaPlayer* m_player;
    QAudioOutput* m_audioOut;
};


/**
 * @brief 音频引擎门面（Facade + Strategy 模式）
 *
 * 职责：
 *  - 封装音频后端（可替换 QMediaPlayer / BASS / VLC / FFmpeg）
 *  - 提供 play()/pause()/stop() 等统一接口
 *  - 转发播放状态、进度、错误信号
 *  - 不依赖 UI / Service 层
 *
 * 线程安全：
 *  - 当前后端（QMediaPlayerBackend）在主线程
 *  - 未来 FFmpeg 后端运行在 AudioThread，通过 QueuedConnection 通信
 */
class AudioEngine : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AudioEngine)
public:
    explicit AudioEngine(QObject* parent = nullptr);

    /**
     * @brief 延迟初始化后端（QMediaPlayer + QAudioOutput）
     *
     * 构造时不创建后端（WMF 初始化可能阻塞主线程数百毫秒），
     * 由 PlayerBar::initEngine() 在事件循环启动后通过 QTimer 延迟调用。
     */
    void initialize();
    /** @brief 后端是否已初始化 */
    bool isInitialized() const { return m_initialized; }

    /** @brief 设置/替换音频后端（Strategy 模式入口） */
    void setBackend(IAudioBackend* backend);
    /** @brief 当前音频后端 */
    IAudioBackend* backend() const { return m_backend; }

    void setSource(const QUrl& url);
    bool hasSource() const;

    void play();
    void pause();
    void stop();

    void setPosition(qint64 ms);
    qint64 position() const;
    qint64 duration() const;

    void setVolume(float v);
    void setPlaybackRate(qreal rate) { if (m_backend) m_backend->setPlaybackRate(rate); }
    float volume() const;

    QMediaPlayer::PlaybackState state() const;
    QMediaPlayer* player() const;

    /// 打印当前线程 ID（用于验证线程分离）
    QString threadDiagnostic() const;

signals:
    void positionChanged(qint64 pos);
    void durationChanged(qint64 dur);
    void stateChanged(QMediaPlayer::PlaybackState state);
    void mediaStatusChanged(QMediaPlayer::MediaStatus status);
    void errorOccurred(const QString& errorString);

private:
    IAudioBackend* m_backend = nullptr;
    bool m_ownsBackend = true;
    bool m_initialized = false;
};
