#include "AutoUpdater.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QProcess>
#include <QApplication>
#include <QMessageBox>
#include <QDebug>
#include <QCryptographicHash>

AutoUpdater::AutoUpdater(const QString& updateUrl,
                         const QString& currentVersion,
                         QObject* parent)
    : QObject(parent)
    , m_updateUrl(updateUrl)
    , m_currentVersion(currentVersion)
{
    m_nam = new QNetworkAccessManager(this);
    connect(m_nam, &QNetworkAccessManager::sslErrors, this, [](QNetworkReply* reply, const QList<QSslError>&) {
        reply->abort();
    });
}

void AutoUpdater::checkForUpdate()
{
    QUrl versionUrl(m_updateUrl + "/version.json");
    if (versionUrl.scheme() != "https") {
        emit updateError("更新服务必须使用 HTTPS");
        return;
    }

    QNetworkRequest req{versionUrl};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(10000);

    QNetworkReply* reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        onVersionReply(reply);
    });
}

void AutoUpdater::onVersionReply(QNetworkReply* reply)
{
    reply->deleteLater();

    if (reply->error() != QNetworkReply::NoError) {
        qDebug() << "[AutoUpdater] version check failed:" << reply->errorString();
        emit updateError(reply->errorString());
        return;
    }

    QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
    if (doc.isNull()) {
        qDebug() << "[AutoUpdater] version.json parse failed";
        emit updateError("版本信息解析失败");
        return;
    }
    QJsonObject obj = doc.object();
    QString latest = obj["version"].toString();
    QString notes  = obj["releaseNotes"].toString();
    QString url    = obj["downloadUrl"].toString();
    m_expectedHash = obj["sha256"].toString();

    if (latest.isEmpty() || latest == m_currentVersion) {
        m_hasUpdate = false;
        emit noUpdate();
        return;
    }

    m_latestVersion = latest;
    m_hasUpdate = true;
    emit updateAvailable(latest, notes);

    if (!url.isEmpty()) {
        downloadInstaller(url);
    }
}

void AutoUpdater::downloadInstaller(const QString& downloadUrl)
{
    qDebug() << "[AutoUpdater] downloading:" << downloadUrl;

    QUrl downloadQUrl(downloadUrl);
    if (downloadQUrl.scheme() != "https") {
        emit updateError("安装包下载必须使用 HTTPS");
        return;
    }

    QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    m_installerPath = tempDir + "/SonicCoveradio_update.exe";

    QNetworkRequest req{downloadQUrl};
    req.setTransferTimeout(300000);

    QNetworkReply* reply = m_nam->get(req);

    connect(reply, &QNetworkReply::downloadProgress, this,
            [this](qint64 received, qint64 total) {
        emit downloadProgress(received, total);
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            emit updateError(QString("下载失败: %1").arg(reply->errorString()));
            return;
        }

        QByteArray data = reply->readAll();

        if (!m_expectedHash.isEmpty()) {
            QString actualHash = QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
            if (actualHash.compare(m_expectedHash, Qt::CaseInsensitive) != 0) {
                emit updateError("安装包完整性校验失败");
                return;
            }
        }

        QFile file(m_installerPath);
        if (!file.open(QIODevice::WriteOnly)) {
            emit updateError(QString("无法写入安装文件: %1").arg(m_installerPath));
            return;
        }
        file.write(data);
        file.close();

        qDebug() << "[AutoUpdater] downloaded to:" << m_installerPath;
        emit readyToInstall(m_installerPath);
    });
}
