#include "SearchWidget.h"
#include "service/search/SearchService.h"
#include "ui/widgets/SCSearchBar.h"
#include "core/network/NetworkService.h"
#include "service/offline/LocalCache.h"
#include "domain/PlaybackModels.h"
#include "utils/Logger.hpp"
#include "utils/IconHelper.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QLabel>
#include <QPixmap>
#include <QPointer>
#include <QPropertyAnimation>
#include <QAbstractAnimation>
#include <QGraphicsOpacityEffect>
#include "core/image/ImageLoader.h"
#include <QScrollBar>
#include <algorithm>

// ====== 兼容构造：旧 MainWindow 传 NetworkService → 内部创建 SearchService ======
SearchWidget::SearchWidget(NetworkService* net, ImageLoader* imageLoader, QWidget* parent)
    : QWidget(parent)
    , m_imageLoader(imageLoader)
{
    m_service = new SearchService(net, nullptr, nullptr, this);
    setupUi();
    setupConnections();
    showHistoryPanel();
    showHotPanel();
    LOG_DEBUG("[SearchWidget]" << "ctor done");
}

SearchWidget::SearchWidget(SearchService* service, ImageLoader* imageLoader, QWidget* parent)
    : QWidget(parent)
    , m_service(service)
    , m_imageLoader(imageLoader)
{
    setupUi();
    setupConnections();
    showHistoryPanel();
    showHotPanel();
}

void SearchWidget::search(const QString& keyword)
{
    if (keyword.trimmed().isEmpty()) return;
    m_searchBar->setText(keyword.trimmed());
    doSearch();
}

void SearchWidget::setupUi()
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 20, 28, 20);
    layout->setSpacing(0);

    // ── 复用 SCSearchBar 组件（符合规范 §二 组件优先） ──
    m_searchBar = new SCSearchBar(this);
    m_searchBar->setPlaceholder(QString::fromUtf8("搜索歌曲、歌手..."));
    layout->addWidget(m_searchBar);

    layout->addSpacing(8);

    // ── 搜索历史面板 ──
    m_historyPanel = new QWidget;
    m_historyPanel->setVisible(false);
    m_historyPanel->setObjectName("historyPanel");
    QVBoxLayout* hl = new QVBoxLayout(m_historyPanel);
    hl->setContentsMargins(4, 4, 0, 4);
    hl->setSpacing(8);
    layout->addWidget(m_historyPanel);

    // ── 热搜榜（P2） ──
    m_hotPanel = new QWidget;
    m_hotPanel->setVisible(false);
    m_hotPanel->setObjectName("hotPanel");
    QVBoxLayout* hotLayout = new QVBoxLayout(m_hotPanel);
    hotLayout->setContentsMargins(4, 4, 0, 4);
    hotLayout->setSpacing(4);
    layout->addWidget(m_hotPanel);

    // ── 空状态占位（纯 objectName，由 QSS 管理样式） ──
    m_emptyState = new QWidget;
    m_emptyState->setVisible(false);
    QVBoxLayout* el = new QVBoxLayout(m_emptyState);
    el->setAlignment(Qt::AlignCenter);
    el->setSpacing(12);

    QLabel* icon = new QLabel;
    icon->setObjectName("emptyIcon");
    icon->setPixmap(IconHelper::musicNote().pixmap(48, 48));
    icon->setAlignment(Qt::AlignCenter);
    el->addWidget(icon);

    QLabel* title = new QLabel(QString::fromUtf8("没有找到相关歌曲"));
    title->setObjectName("emptyTitle");
    title->setAlignment(Qt::AlignCenter);
    el->addWidget(title);

    QLabel* hint = new QLabel(QString::fromUtf8("试试其他关键词"));
    hint->setObjectName("emptyHint");
    hint->setAlignment(Qt::AlignCenter);
    el->addWidget(hint);

    layout->addWidget(m_emptyState, 1);

    // ── 状态栏（objectName 由 QSS 管理） ──
    m_statusLabel = new QLabel;
    m_statusLabel->setObjectName("searchStatusLabel");
    m_statusLabel->setVisible(false);
    m_statusLabel->setContentsMargins(4, 6, 4, 4);
    layout->addWidget(m_statusLabel);

    // ── 搜索结果列表（复用 QSS #trackList 样式） ──
    m_list = new QListWidget;
    m_list->setObjectName("trackList");
    m_list->setSpacing(4);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->verticalScrollBar()->setSingleStep(20);
    layout->addWidget(m_list, 1);

    // 节流定时器
    m_debounceTimer = new QTimer(this);
    m_debounceTimer->setSingleShot(true);
    m_debounceTimer->setInterval(300);
}

void SearchWidget::setupConnections()
{
    // SCSearchBar 信号 → 搜索
    connect(m_searchBar, &SCSearchBar::searchRequested, this, [this](const QString& text) {
        if (!text.trimmed().isEmpty()) doSearch();
    });

    // 输入变化 → 节流搜索
    connect(m_searchBar, &SCSearchBar::textChanged, this, [this](const QString& text) {
        if (text.trimmed().isEmpty()) {
            showHistoryPanel();
            m_emptyState->setVisible(false);
            m_list->clear();
            m_list->setVisible(true);
            m_statusLabel->setVisible(false);
        } else {
            hideHistoryPanel();
            m_pendingKeyword = text.trimmed();
            m_debounceTimer->start();
        }
    });

    // 节流触发
    connect(m_debounceTimer, &QTimer::timeout, this, [this]() {
        if (!m_pendingKeyword.isEmpty()) doSearch();
    });

    // SearchService 信号 → UI 更新
    connect(m_service, &SearchService::localResultsReady, this,
        [this](const QJsonArray& results, const QString& source) {
            m_hasLocalResults = true;
            m_waitingForRemote = true;   // ★ P0: 标记等待远程结果
            m_list->setEnabled(false);   // ★ P0: 禁用列表防止双击陈旧本地数据
            populateList(results);
            updateStatusBar(source, results.size());
        });

    connect(m_service, &SearchService::remoteResultsReady, this,
        [this](const QJsonArray& results, const QString& source) {
            // ★ P0: 远程结果到达 → 启用列表 + 覆盖本地数据
            m_waitingForRemote = false;
            m_list->setEnabled(true);
            populateList(results);
            updateStatusBar(source, results.size());
        });

    connect(m_service, &SearchService::searchStatusChanged, this,
        [this](const QString& status) {
            if (status == "done" && m_hasLocalResults && !m_waitingForRemote) {
                m_list->setEnabled(true);  // 兜底：远程完成
            }
        });

    connect(m_service, &SearchService::searchFailed, this,
        [this](const QString&) {
            // 远程失败 → 列表仍可交互（本地数据兜底）
            m_waitingForRemote = false;
            m_list->setEnabled(true);
        });

    // 热搜榜就绪
    connect(m_service, &SearchService::hotSearchReady, this,
        [this](const QJsonArray& items) { populateHotPanel(items); });

    // P1: 搜索历史就绪（GET /search/history 后端返回）
    connect(m_service, &SearchService::historyReady, this, &SearchWidget::onHistoryReady);

    // 双击播放：从当前行开始播放整个搜索列表（网易云式播放逻辑）
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        int row = m_list->row(item);
        if (row >= 0 && row < m_results.size()) {
            QJsonObject song = m_results[row].toObject();
            Song parsed = Song::fromJson(song);
            LOG_DEBUG("[SearchWidget::playRequested]"
                      << "row=" << row
                      << "| rawJson=" << QString(QJsonDocument(song).toJson(QJsonDocument::Compact)).left(200)
                      << "| song.name=" << parsed.name.left(20)
                      << "| song.artist=" << parsed.artist.left(20)
                      << "| song.musicId=" << parsed.musicId
                      << "| song.sourceId=" << parsed.sourceId
                      << "| song.isValid=" << parsed.isValid());
            emit playPlaylistRequested(m_results, row);
        }
    });
}

void SearchWidget::doSearch()
{
    QString kw = m_searchBar->text().trimmed();
    if (kw.isEmpty()) return;

    m_debounceTimer->stop();
    m_hasLocalResults = false;
    hideHistoryPanel();

    // 保存搜索历史
    m_service->saveHistory(kw);

    // 委托 Service 层处理全部搜索逻辑（Tier1+2+3）
    m_service->search(kw);
}

QWidget* SearchWidget::createTrackRow(const QJsonObject& song, int index)
{
    QWidget* row = new QWidget;
    QHBoxLayout* rl = new QHBoxLayout(row);
    rl->setContentsMargins(14, 8, 14, 8);
    rl->setSpacing(12);

    // 序号
    QLabel* num = new QLabel(QString::number(index + 1));
    num->setObjectName("trackNum");
    num->setFixedWidth(24);
    num->setAlignment(Qt::AlignCenter);
    rl->addWidget(num);

    // 封面
    QLabel* cover = new QLabel;
    cover->setObjectName("trackCover");
    cover->setFixedSize(48, 48);
    cover->setAlignment(Qt::AlignCenter);
    cover->setStyleSheet("QLabel#trackCover { border-radius: 8px; background: qlineargradient(x1:0 y1:0, x2:1 y2:1, stop:0 rgba(255,107,53,0.15), stop:1 rgba(168,85,247,0.15)); }");
    cover->setAttribute(Qt::WA_TranslucentBackground);

    QString coverUrl = song["cover"].toString();
    cover->setProperty("coverUrl", coverUrl);
    if (!coverUrl.isEmpty() && m_imageLoader) {
        QPointer<QLabel> coverPtr(cover);
        m_imageLoader->loadCover(coverUrl, [coverPtr, coverUrl](const QPixmap& pix) {
            if (!coverPtr) return;
            if (coverPtr->property("coverUrl").toString() != coverUrl) return;
            if (!pix.isNull()) {
                coverPtr->setPixmap(pix.scaled(48, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                auto* opacityEff = new QGraphicsOpacityEffect(coverPtr.data());
                opacityEff->setOpacity(0.3);
                coverPtr->setGraphicsEffect(opacityEff);
                QPropertyAnimation* anim = new QPropertyAnimation(opacityEff, "opacity");
                anim->setDuration(300);
                anim->setStartValue(0.3);
                anim->setEndValue(1.0);
                anim->start(QAbstractAnimation::DeleteWhenStopped);
            }
        }, 48);
    } else {
        cover->setText(QString::fromUtf8("\xE2\x99\xAB"));
        cover->setStyleSheet("color: rgba(255,255,255,0.25); font-size: 20px; border-radius: 8px;");
    }
    rl->addWidget(cover);

    // 歌曲信息
    QVBoxLayout* info = new QVBoxLayout;
    info->setSpacing(4);
    QLabel* name = new QLabel(song["name"].toString(QString::fromUtf8("未知")));
    name->setObjectName("trackName");
    info->addWidget(name);

    QHBoxLayout* subRow = new QHBoxLayout;
    subRow->setSpacing(6);
    QLabel* artist = new QLabel(song["artist"].toString(""));
    artist->setObjectName("trackArtist");
    subRow->addWidget(artist);

    subRow->addStretch();
    info->addLayout(subRow);
    rl->addLayout(info, 1);

    // 时长
    int dur = song["duration"].toInt();
    QLabel* durLbl = new QLabel(
        dur > 0 ? QString("%1:%2").arg(dur / 60000, 1).arg((dur / 1000) % 60, 2, 10, QChar('0')) : "");
    durLbl->setObjectName("trackDuration");
    durLbl->setFixedWidth(42);
    durLbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    rl->addWidget(durLbl);

    return row;
}

void SearchWidget::populateList(const QJsonArray& results)
{
    // ★ 过滤无效条目
    QJsonArray filtered;
    for (const auto& v : results) {
        QJsonObject song = v.toObject();
        if (Song::fromJson(song).isPlayable())
            filtered.append(song);
    }
    m_results = filtered;
    m_list->clear();
    m_emptyState->setVisible(false);
    m_list->setVisible(true);
    m_statusLabel->setVisible(true);

    if (m_results.isEmpty()) {
        m_list->setVisible(false);
        m_statusLabel->setVisible(false);
        m_emptyState->setVisible(true);
        return;
    }

    // ★ 委托 createTrackRow 构建每一行
    for (int i = 0; i < m_results.size(); ++i) {
        QWidget* row = createTrackRow(m_results[i].toObject(), i);
        QListWidgetItem* item = new QListWidgetItem(m_list);
        item->setSizeHint(QSize(0, 68));
        m_list->setItemWidget(item, row);
    }
}

void SearchWidget::showHotPanel()
{
    QLayoutItem* child;
    while ((child = m_hotPanel->layout()->takeAt(0)) != nullptr) {
        delete child->widget(); delete child;
    }

    QLabel* titleLbl = new QLabel(QString::fromUtf8("热门搜索"));
    titleLbl->setObjectName("searchHistoryTitle");
    m_hotPanel->layout()->addWidget(titleLbl);

    QLabel* loading = new QLabel(QString::fromUtf8("加载中..."));
    loading->setObjectName("hotSearchLoading");
    m_hotPanel->layout()->addWidget(loading);

    m_hotPanel->setVisible(true);

    // 异步拉取热搜
    m_service->fetchHotSearch();
}

void SearchWidget::populateHotPanel(const QJsonArray& items)
{
    if (items.isEmpty()) { m_hotPanel->setVisible(false); return; }

    QLayoutItem* child;
    while ((child = m_hotPanel->layout()->takeAt(0)) != nullptr) {
        delete child->widget(); delete child;
    }

    QLabel* titleLbl = new QLabel(QString::fromUtf8("热门搜索"));
    titleLbl->setObjectName("searchHistoryTitle");
    m_hotPanel->layout()->addWidget(titleLbl);

    QWidget* chipRow = new QWidget;
    QHBoxLayout* chipLayout = new QHBoxLayout(chipRow);
    chipLayout->setContentsMargins(0, 0, 0, 0);
    chipLayout->setSpacing(8);

    for (int i = 0; i < (std::min)(items.size(), (qsizetype)10); ++i) {
        QJsonObject item = items[i].toObject();
        QString kw = item["keyword"].toString();
        if (kw.isEmpty()) continue;

        QString label = QString("%1. %2").arg(i + 1).arg(kw);
        QPushButton* chip = new QPushButton(label);
        chip->setObjectName(i < 3 ? "hotChipTop" : "hotChip");
        chip->setCursor(Qt::PointingHandCursor);
        connect(chip, &QPushButton::clicked, this, [this, kw]() {
            m_searchBar->setText(kw);
            doSearch();
            hideHistoryPanel();
            m_hotPanel->setVisible(false);
        });
        chipLayout->addWidget(chip);
    }
    chipLayout->addStretch();
    m_hotPanel->layout()->addWidget(chipRow);
    m_hotPanel->setVisible(true);
}

void SearchWidget::showHistoryPanel()
{
    // P1: 改为异步 GET /search/history，结果在 onHistoryReady 中渲染
    m_service->fetchHistory(8);
}

void SearchWidget::hideHistoryPanel()
{
    m_historyPanel->setVisible(false);
}

void SearchWidget::onHistoryReady(const QStringList& history)
{
    if (history.isEmpty()) {
        m_historyPanel->setVisible(false);
        return;
    }

    QLayoutItem* child;
    while ((child = m_historyPanel->layout()->takeAt(0)) != nullptr) {
        delete child->widget(); delete child;
    }

    // 标题行
    QHBoxLayout* titleRow = new QHBoxLayout();
    QLabel* titleLbl = new QLabel(QString::fromUtf8("搜索历史"));
    titleLbl->setObjectName("searchHistoryTitle");
    titleRow->addWidget(titleLbl);
    titleRow->addStretch();

    QPushButton* clearBtn = new QPushButton(QString::fromUtf8("清空"));
    clearBtn->setObjectName("historyClearBtn");
    clearBtn->setFlat(true);
    clearBtn->setCursor(Qt::PointingHandCursor);
    connect(clearBtn, &QPushButton::clicked, this, &SearchWidget::onHistoryCleared);
    titleRow->addWidget(clearBtn);

    m_historyPanel->layout()->addItem(titleRow);

    // Chip 列表
    QWidget* chipContainer = new QWidget;
    QHBoxLayout* chipLayout = new QHBoxLayout(chipContainer);
    chipLayout->setContentsMargins(0, 0, 0, 0);
    chipLayout->setSpacing(8);

    for (const QString& kw : history) {
        QPushButton* chip = new QPushButton(kw);
        chip->setObjectName("historyChip");
        chip->setCursor(Qt::PointingHandCursor);
        connect(chip, &QPushButton::clicked, this, [this, kw]() {
            m_searchBar->setText(kw);
            doSearch();
            hideHistoryPanel();
        });
        chipLayout->addWidget(chip);
    }
    chipLayout->addStretch();
    m_historyPanel->layout()->addWidget(chipContainer);

    m_historyPanel->setVisible(true);
}

void SearchWidget::onHistoryCleared()
{
    // P1: 改为 DELETE /search/history，后端跨端同步
    m_service->clearHistory();
    m_historyPanel->setVisible(false);
}

void SearchWidget::updateStatusBar(const QString& source, int count)
{
    m_statusLabel->setVisible(true);
    QString label = formatSourceLabel(source);
    m_statusLabel->setText(QString::fromUtf8("%1  · 找到 %2 首歌曲").arg(label).arg(count));
}

QString SearchWidget::formatSourceLabel(const QString& source) const
{
    if (source == "boost") return QString::fromUtf8("本地索引");
    if (source == "cache") return QString::fromUtf8("本地缓存");
    if (source == "netease") return QString::fromUtf8("网易云音乐");
    return QString::fromUtf8("搜索");
}
