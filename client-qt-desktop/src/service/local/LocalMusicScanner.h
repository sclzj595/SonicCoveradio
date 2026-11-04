#pragma once

#include <QObject>
#include <QMutex>
#include <QAtomicInt>
#include <QStringList>
#include <QJsonArray>
#include <QThread>

class LocalMusicScanner : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LocalMusicScanner)

public:
    explicit LocalMusicScanner(QObject* parent = nullptr);

    void addDirectory(const QString& path);
    void setDirectories(const QStringList& paths);
    QStringList directories() const;

    void startScan();
    void stopScan();
    bool isScanning() const;

    QJsonArray getLocalMusic(int limit = 50, int offset = 0) const;
    void removeLocalMusic(const QString& filePath);
    int localMusicCount() const;

signals:
    void scanStarted(int totalDirs);
    void scanProgress(int found, int indexed, const QString& currentFile);
    void scanFinished(int totalFound, int newlyIndexed);
    void scanError(const QString& message);

private:
    struct ScanResult { int found = 0; int indexed = 0; };
    ScanResult doScan(QAtomicInt& cancelled);

    static constexpr int kMaxDirectories = 100;
    static const QStringList s_audioExtensions;
    QStringList m_directories;
    mutable QMutex m_dirsMutex;
    QAtomicInt m_scanning;
    QAtomicInt m_cancelled;
    QThread* m_thread = nullptr;
};
