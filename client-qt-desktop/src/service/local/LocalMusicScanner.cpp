#include "LocalMusicScanner.h"
#include "../offline/LocalCache.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QJsonObject>
#include <QDebug>
#include <QMetaObject>
#include <QMediaPlayer>
#include <QEventLoop>
#include <QTimer>
#include <QMutexLocker>

const QStringList LocalMusicScanner::s_audioExtensions = {
    "mp3", "flac", "wav", "ape", "m4a", "aac", "ogg", "wma", "wav", "aiff", "opus"
};

LocalMusicScanner::LocalMusicScanner(QObject* parent)
    : QObject(parent)
{
    m_scanning.storeRelaxed(0);
}

void LocalMusicScanner::addDirectory(const QString& path)
{
    QMutexLocker lock(&m_dirsMutex);
    if (!m_directories.contains(path) && m_directories.size() < kMaxDirectories)
        m_directories.append(path);
}

void LocalMusicScanner::setDirectories(const QStringList& paths)
{
    QMutexLocker lock(&m_dirsMutex);
    m_directories = paths;
}

QStringList LocalMusicScanner::directories() const
{
    // ★ P0: 同样需要加锁（与 setter 保持对称）
    QMutexLocker lock(&m_dirsMutex);
    return m_directories;
}

bool LocalMusicScanner::isScanning() const
{
    return m_scanning.loadRelaxed() != 0;
}

// ========== 异步扫描 ==========
void LocalMusicScanner::startScan()
{
    if (m_scanning.loadRelaxed()) return;
    m_scanning.storeRelaxed(1);
    m_cancelled.storeRelaxed(0);
    // ★ P0: emit scanStarted 也要在锁内获取 size（与 doScan 一致）
    int dirCount = 0;
    {
        QMutexLocker lock(&m_dirsMutex);
        dirCount = m_directories.size();
    }
    emit scanStarted(dirCount);

    m_thread = QThread::create([this]() {
        connect(m_thread, &QThread::finished, this, [this]() { m_thread = nullptr; });

        ScanResult result = doScan(m_cancelled);

        if (!m_cancelled.loadRelaxed()) {
            QMetaObject::invokeMethod(this, [this, result]() {
                m_scanning.storeRelaxed(0);
                emit scanFinished(result.found, result.indexed);
            }, Qt::QueuedConnection);
        }
    });
    connect(m_thread, &QThread::finished, m_thread, &QObject::deleteLater);
    m_thread->start();
}

void LocalMusicScanner::stopScan()
{
    m_cancelled.storeRelaxed(1);
    m_scanning.storeRelaxed(0);
    if (m_thread) {
        m_thread->quit();
        m_thread->wait(3000);
        m_thread = nullptr;
    }
}

// ========== 核心扫描逻辑（运行在后台线程） ==========
LocalMusicScanner::ScanResult LocalMusicScanner::doScan(QAtomicInt& cancelled)
{
    ScanResult result;
    QSet<QString> knownPaths;

    QStringList dirs;
    {
        QMutexLocker lock(&m_dirsMutex);
        dirs = m_directories;
    }

    QString threadConnName = QString("local_cache_%1").arg((quintptr)QThread::currentThreadId());
    QSqlDatabase db;
    if (QSqlDatabase::contains(threadConnName)) {
        db = QSqlDatabase::database(threadConnName);
    } else {
        db = QSqlDatabase::addDatabase("QSQLITE", threadConnName);
        db.setDatabaseName(QSqlDatabase::database("local_cache").databaseName());
        if (!db.open()) {
            qWarning() << "[LocalMusicScanner] thread db open failed:" << db.lastError().text();
            return result;
        }
    }

    {
        QSqlQuery q0(db);
        q0.exec("SELECT file_path FROM local_music");
        while (q0.next()) knownPaths.insert(q0.value(0).toString());
    }

    // 2. 遍历目录（使用拷贝的安全副本）
    for (const QString& dirPath : dirs) {
        if (cancelled.loadRelaxed()) break;

        QDir dir(dirPath);
        if (!dir.exists()) {
            emit scanError(QString("目录不存在: %1").arg(dirPath));
            continue;
        }

        QDirIterator it(dirPath, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext() && !cancelled.loadRelaxed()) {
            QString filePath = it.next();
            QFileInfo fi(filePath);
            QString ext = fi.suffix().toLower();

            if (!s_audioExtensions.contains(ext)) continue;
            result.found++;

            // 已入库，跳过
            if (knownPaths.contains(filePath)) continue;

            // 3. 提取元数据（文件名兜底）
            QString name = fi.completeBaseName();
            QString artist;
            QString album = dir.dirName();

            // 尝试从文件名分离 "歌手 - 歌名" 格式
            int dash = name.indexOf(" - ");
            if (dash > 0) {
                artist = name.left(dash).trimmed();
                name = name.mid(dash + 3).trimmed();
            }

            // 4. 写入 LocalCache
            QSqlQuery q(db);
            q.prepare("INSERT OR IGNORE INTO local_music "
                      "(file_path, file_name, name, artist, album, duration, file_size, "
                      " format, modified_at, indexed_at) "
                      "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
            q.addBindValue(filePath);
            q.addBindValue(fi.fileName());
            q.addBindValue(name);
            q.addBindValue(artist);
            q.addBindValue(album);
            q.addBindValue(0);
            q.addBindValue(fi.size());
            q.addBindValue(ext);
            q.addBindValue(fi.lastModified().toMSecsSinceEpoch());
            q.addBindValue(QDateTime::currentMSecsSinceEpoch());

            if (q.exec()) {
                result.indexed++;
            }

            // 进度通知（每 20 个发一次）
            if (result.found % 20 == 0) {
                emit scanProgress(result.found, result.indexed, filePath);
            }
        }
    }

    return result;
}

// ========== 查询已入库的本地音乐 ==========
QJsonArray LocalMusicScanner::getLocalMusic(int limit, int offset) const
{
    QJsonArray arr;
    QSqlQuery q(QSqlDatabase::database("local_cache"));
    q.prepare("SELECT file_path, file_name, name, artist, album, duration, file_size, format, "
              "modified_at, indexed_at FROM local_music ORDER BY indexed_at DESC LIMIT ? OFFSET ?");
    q.addBindValue(limit);
    q.addBindValue(offset);
    if (!q.exec()) return arr;

    while (q.next()) {
        QJsonObject obj;
        obj["filePath"]  = q.value(0).toString();
        obj["fileName"]  = q.value(1).toString();
        obj["name"]      = q.value(2).toString();
        obj["artist"]    = q.value(3).toString();
        obj["album"]     = q.value(4).toString();
        obj["duration"]  = q.value(5).toInt();
        obj["fileSize"]  = q.value(6).toLongLong();
        obj["format"]    = q.value(7).toString();
        obj["modifiedAt"] = q.value(8).toLongLong();
        obj["source"]    = "local";
        arr.append(obj);
    }
    return arr;
}

void LocalMusicScanner::removeLocalMusic(const QString& filePath)
{
    QSqlQuery q(QSqlDatabase::database("local_cache"));
    q.prepare("DELETE FROM local_music WHERE file_path = ?");
    q.addBindValue(filePath);
    q.exec();
}

int LocalMusicScanner::localMusicCount() const
{
    QSqlQuery q(QSqlDatabase::database("local_cache"));
    // ★ P0: 错误检查
    if (!q.exec("SELECT COUNT(*) FROM local_music")) {
        qWarning() << "[LocalMusicScanner] count query failed:" << q.lastError().text();
        return 0;
    }
    return q.next() ? q.value(0).toInt() : 0;
}
