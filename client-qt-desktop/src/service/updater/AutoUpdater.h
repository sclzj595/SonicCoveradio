#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>

/**
 * 自动更新器 —— 启动时检查版本 → 下载新版本 → 安装提示
 *
 * 架构设计：
 *   - 独立 QNetworkAccessManager，不依赖 NetworkService（避免鉴权 token 干扰）
 *   - 版本检查：GET {updateUrl}/version.json → 对比当前版本号
 *   - 下载：GET {updateUrl}/installer.exe → %TEMP%/SonicCoveradio_update.exe
 *   - 安装：启动下载的 exe，然后退出应用
 *
 * 使用示例：
 *   auto* updater = new AutoUpdater("https://your-server/updates/win", "0.0.2", this);
 *   connect(updater, &AutoUpdater::updateAvailable, []{ ... });
 *   updater->checkForUpdate();
 *
 * ============================================================
 * 下载管理器架构设计（暂存，后续实现）
 * ============================================================
 *
 * DownloadManager —— 通用文件下载管理器
 *
 * 核心类：
 *   DownloadManager    —— 管理器（单例，管理全局下载队列）
 *   DownloadTask       —— 单个下载任务（URL + 目标路径 + 进度 + 状态）
 *   DownloadRepository —— 持久化下载记录（LocalCache 表：download_task）
 *
 * 表结构：
 *   download_task (
 *     task_id     TEXT PRIMARY KEY,   -- UUID
 *     music_id    INTEGER,             -- 歌曲 musicId
 *     url         TEXT,                -- 下载 URL
 *     file_path   TEXT,                -- 目标路径
 *     file_name   TEXT,                -- 文件名
 *     total_bytes INTEGER DEFAULT 0,   -- 总大小
 *     received    INTEGER DEFAULT 0,   -- 已下载
 *     status      TEXT DEFAULT 'pending', -- pending/downloading/paused/completed/failed
 *     created_at  INTEGER,
 *     completed_at INTEGER
 *   )
 *
 * 功能：
 *   - 多线程下载（QThreadPool + QNetworkAccessManager）
 *   - 断点续传（Range 头 + resume）
 *   - 队列管理（FIFO，最多3个并发）
 *   - 状态持久化（重启后恢复未完成任务）
 *   - 进度信号（downloadProgress → UI 进度条）
 *   - 下载列表 UI（DownloadWidget，后续新建）
 *
 * 信号：
 *   downloadStarted(taskId)
 *   downloadProgress(taskId, received, total)
 *   downloadCompleted(taskId, filePath)
 *   downloadFailed(taskId, error)
 */
class AutoUpdater : public QObject
{
    Q_OBJECT

public:
    explicit AutoUpdater(const QString& updateUrl,
                         const QString& currentVersion,
                         QObject* parent = nullptr);

    /** 异步检查更新（启动时自动调用一次） */
    void checkForUpdate();

    /** 当前是否有可用更新 */
    bool hasUpdate() const { return m_hasUpdate; }
    QString latestVersion() const { return m_latestVersion; }

signals:
    /** 有可用更新 */
    void updateAvailable(const QString& version, const QString& releaseNotes);
    /** 无可用更新 */
    void noUpdate();
    /** 下载进度 */
    void downloadProgress(qint64 received, qint64 total);
    /** 更新下载完成，等待安装 */
    void readyToInstall(const QString& installerPath);
    /** 检查/下载出错 */
    void updateError(const QString& message);

private:
    void onVersionReply(QNetworkReply* reply);
    void downloadInstaller(const QString& downloadUrl);

    QString m_updateUrl;
    QString m_currentVersion;
    QString m_latestVersion;
    QString m_installerPath;
    QString m_expectedHash;
    bool m_hasUpdate = false;

    QNetworkAccessManager* m_nam;
};
