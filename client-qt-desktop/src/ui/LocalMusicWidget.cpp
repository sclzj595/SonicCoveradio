#include "LocalMusicWidget.h"
#include "service/local/LocalMusicScanner.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QMenu>
#include <QHeaderView>
#include <QJsonDocument>
#include <QDesktopServices>
#include <QFileInfo>
#include <QUrl>

LocalMusicWidget::LocalMusicWidget(NetworkService* net, LocalMusicScanner* scanner, QWidget* parent)
    : QWidget(parent)
    , m_net(net)
    , m_scanner(scanner)
{
    setupUi();
    connect(m_scanner, &LocalMusicScanner::scanProgress, this, &LocalMusicWidget::onScanProgress);
    connect(m_scanner, &LocalMusicScanner::scanFinished, this, &LocalMusicWidget::onScanFinished);
}

void LocalMusicWidget::setupUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(16);

    // 标题行
    auto* headerRow = new QHBoxLayout;
    m_title = new QLabel(QString::fromUtf8("本地音乐"));
    m_title->setObjectName("pageTitle");
    headerRow->addWidget(m_title);

    headerRow->addStretch();

    m_countLabel = new QLabel(QString::fromUtf8("0 首"));
    m_countLabel->setObjectName("countLabel");
    headerRow->addWidget(m_countLabel);

    m_scanBtn = new QPushButton(QString::fromUtf8("扫描目录"));
    m_scanBtn->setObjectName("primaryBtn");
    m_scanBtn->setCursor(Qt::PointingHandCursor);
    connect(m_scanBtn, &QPushButton::clicked, this, &LocalMusicWidget::startScan);
    headerRow->addWidget(m_scanBtn);
    root->addLayout(headerRow);

    // 进度条
    m_progressBar = new QProgressBar;
    m_progressBar->setObjectName("scanProgress");
    m_progressBar->setRange(0, 0);
    m_progressBar->setVisible(false);
    root->addWidget(m_progressBar);

    // ★ 扫描当前文件提示
    m_currentFileLabel = new QLabel;
    m_currentFileLabel->setObjectName("scanCurrentFile");
    m_currentFileLabel->setVisible(false);
    root->addWidget(m_currentFileLabel);

    // 歌曲列表
    m_list = new QListWidget;
    m_list->setObjectName("localMusicList");
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);

    // ★ 双击播放
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        if (!item) return;
        QJsonObject song = QJsonDocument::fromJson(item->data(Qt::UserRole).toByteArray()).object();
        if (!song.isEmpty()) emit playRequested(song);
    });
    connect(m_list, &QListWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QListWidgetItem* item = m_list->itemAt(pos);
        if (!item) return;
        QJsonObject song = QJsonDocument::fromJson(item->data(Qt::UserRole).toByteArray()).object();
        if (song.isEmpty()) return;
        QMenu menu;
        QAction* play = menu.addAction(QString::fromUtf8("播放"));
        QAction* openDir = menu.addAction(QString::fromUtf8("打开文件位置"));
        QAction* remove = menu.addAction(QString::fromUtf8("从列表移除"));
        QAction* chosen = menu.exec(m_list->mapToGlobal(pos));
        if (!chosen) return;
        if (chosen == play) {
            emit playRequested(song);
        } else if (chosen == openDir) {
            QFileInfo info(song["filePath"].toString());
            QUrl url = QUrl::fromLocalFile(info.dir().absolutePath());
            QDesktopServices::openUrl(url);
        } else if (chosen == remove) {
            m_scanner->removeLocalMusic(song["filePath"].toString());
            loadLocalMusic();
        }
    });
    root->addWidget(m_list, 1);
}

void LocalMusicWidget::refresh()
{
    loadLocalMusic();
}

void LocalMusicWidget::loadLocalMusic()
{
    m_data = m_scanner->getLocalMusic(200);
    m_countLabel->setText(QString::fromUtf8("%1 首").arg(m_data.size()));

    m_list->clear();
    for (int i = 0; i < m_data.size(); ++i) {
        QJsonObject song = m_data[i].toObject();
        QString name     = song["name"].toString(QString::fromUtf8("未知"));
        QString artist   = song["artist"].toString(QString::fromUtf8("未知歌手"));
        QString album    = song["album"].toString(QString::fromUtf8("未知专辑"));
        QString format   = song["format"].toString().toUpper();
        QString year     = song["year"].toString();     // 预留字段（无 tag 库时为 empty）
        QString genre    = song["genre"].toString();    // 预留字段

        int durationMs = song["duration"].toInt();
        QString durationStr;
        if (durationMs > 0) {
            int sec = durationMs / 1000;
            durationStr = QString("%1:%2").arg(sec / 60).arg(sec % 60, 2, 10, QChar('0'));
        }

        // 列表项使用自定义 widget，展示完整元数据
        QWidget* row = new QWidget;
        QHBoxLayout* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(14, 10, 14, 10);
        rowLayout->setSpacing(16);

        QLabel* num = new QLabel(QString::number(i + 1));
        num->setObjectName("localMusicNum");
        num->setFixedWidth(24);
        num->setAlignment(Qt::AlignCenter);
        rowLayout->addWidget(num);

        QVBoxLayout* infoLayout = new QVBoxLayout;
        infoLayout->setSpacing(4);
        QLabel* nameLbl = new QLabel(name);
        nameLbl->setObjectName("localMusicName");
        infoLayout->addWidget(nameLbl);

        QHBoxLayout* metaLayout = new QHBoxLayout;
        metaLayout->setSpacing(8);
        auto addMeta = [&](const QString& text, const QString& objName) {
            if (text.isEmpty()) return;
            QLabel* lbl = new QLabel(text);
            lbl->setObjectName(objName);
            metaLayout->addWidget(lbl);
        };
        addMeta(artist, "localMusicArtist");
        addMeta(album,  "localMusicAlbum");
        addMeta(year,   "localMusicYear");
        addMeta(genre,  "localMusicGenre");
        metaLayout->addStretch();
        infoLayout->addLayout(metaLayout);
        rowLayout->addLayout(infoLayout, 1);

        QLabel* durLbl = new QLabel(durationStr);
        durLbl->setObjectName("localMusicDuration");
        durLbl->setFixedWidth(42);
        durLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        rowLayout->addWidget(durLbl);

        QLabel* fmtLbl = new QLabel(format);
        fmtLbl->setObjectName("localMusicFormat");
        fmtLbl->setFixedWidth(40);
        fmtLbl->setAlignment(Qt::AlignCenter);
        rowLayout->addWidget(fmtLbl);

        // ★ 行内播放按钮（覆盖播放控制）
        QPushButton* playBtn = new QPushButton(QString::fromUtf8("▶"));
        playBtn->setObjectName("localMusicPlayBtn");
        playBtn->setFixedSize(32, 32);
        playBtn->setCursor(Qt::PointingHandCursor);
        playBtn->setToolTip(QString::fromUtf8("播放"));
        connect(playBtn, &QPushButton::clicked, this, [this, song]() { emit playRequested(song); });
        rowLayout->addWidget(playBtn);

        QListWidgetItem* item = new QListWidgetItem(m_list);
        item->setSizeHint(QSize(0, 64));
        item->setData(Qt::UserRole, QJsonDocument(song).toJson(QJsonDocument::Compact));
        m_list->setItemWidget(item, row);
    }
}

void LocalMusicWidget::startScan()
{
    QString dir = QFileDialog::getExistingDirectory(this,
        QString::fromUtf8("选择音乐文件夹"),
        m_scanner->directories().isEmpty() ? QDir::homePath() : m_scanner->directories().first());

    if (dir.isEmpty()) return;

    m_scanner->addDirectory(dir);
    m_progressBar->setVisible(true);
    m_scanBtn->setEnabled(false);
    m_scanBtn->setText(QString::fromUtf8("扫描中…"));
    m_scanner->startScan();
}

void LocalMusicWidget::onScanProgress(int found, int indexed, const QString& currentFile)
{
    m_countLabel->setText(QString::fromUtf8("发现 %1 首，新增 %2 首").arg(found).arg(indexed));
    if (!currentFile.isEmpty()) {
        m_currentFileLabel->setText(QString::fromUtf8("正在扫描: %1").arg(QFileInfo(currentFile).fileName()));
        m_currentFileLabel->setVisible(true);
    }
}

void LocalMusicWidget::onScanFinished(int found, int indexed)
{
    m_progressBar->setVisible(false);
    m_currentFileLabel->setVisible(false);
    m_scanBtn->setEnabled(true);
    m_scanBtn->setText(QString::fromUtf8("扫描目录"));

    if (found == 0 && indexed == 0) {
        QMessageBox::information(this,
            QString::fromUtf8("扫描完成"),
            QString::fromUtf8("未发现音频文件。\n支持的格式：mp3 / flac / wav / ape / m4a / aac / ogg / wma"));
        return;
    }

    m_countLabel->setText(QString::fromUtf8("共 %1 首（新增 %2 首）").arg(m_scanner->localMusicCount()).arg(indexed));
    loadLocalMusic();
}
