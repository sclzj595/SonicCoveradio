#include "HomeWidget.h"
#include "ui/widgets/SCGlassWidget.h"
#include "ui/widgets/SCSearchBar.h"
#include <QScrollBar>
#include "ui/widgets/SCVinylWidget.h"
#include "ui/widgets/SCSectionTitle.h"
#include "core/network/NetworkService.h"
#include "core/network/NetworkTypes.h"
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "utils/Logger.hpp"
#include "utils/IconHelper.h"
#include "utils/UIPerfMonitor.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <algorithm>
#include <QScrollArea>
#include <QTimer>
#include <QJsonObject>
#include <QJsonArray>
#include <QUrl>
#include <QShowEvent>
#include <QPaintEvent>
#include <QWheelEvent>
#include <QElapsedTimer>
#include <QApplication>
#include <QClipboard>

HomeWidget::HomeWidget(NetworkService* net, ThemeManager* themeManager,
                       ImageLoader* imageLoader, QWidget* parent)
    : SCGlassWidget(parent)
    , m_net(net)
    , m_themeManager(themeManager)
    , m_imageLoader(imageLoader)
    , m_loading(true)
{
    m_perf = std::make_unique<UIPerfMonitor>();
    setupUi();
    connect(m_net, &NetworkService::responseReceived, this, &HomeWidget::onNetResponse, Qt::QueuedConnection);
    LOG_DEBUG("[HomeWidget]" << "ctor done, setupUi complete (Card Pool initialized)");
    // ★ 不在此处调用 loadData()：构造时尚无 Token，API 必然返回 401，
    // 网络请求的发起统一由外部（MainWindow::showSearchPage → refresh()）在登录后触发
}

void HomeWidget::setupUi()
{
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setObjectName("homeScroll");
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_content = new SCGlassWidget;
    m_content->setObjectName("homeContent");
    m_content->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    m_content->setMaximumWidth(1200);
    m_scroll->setWidget(m_content);
    m_scroll->setAlignment(Qt::AlignHCenter | Qt::AlignTop);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(m_scroll);

    m_root = new QVBoxLayout(m_content);
    m_root->setContentsMargins(24, 8, 24, 8);
    m_root->setSpacing(10);

    setupHeroSection();
    setupQuickCards();
    setupContentSections();

    // ★ v3: 懒加载节流 + debounce 双保险
    //   滚动时 150ms 防抖 + scheduleLoadVisibleImages 事件循环合并
    m_lazyLoadTimer = new QTimer(this);
    m_lazyLoadTimer->setSingleShot(true);
    m_lazyLoadTimer->setInterval(150);
    connect(m_lazyLoadTimer, &QTimer::timeout, this, &HomeWidget::scheduleLoadVisibleImages);
    connect(m_scroll->verticalScrollBar(), &QScrollBar::valueChanged,
            this, [this]() { m_lazyLoadTimer->start(); });

    showLoading();
}

void HomeWidget::setupHeroSection()
{
    auto* hero = new QHBoxLayout;
    hero->setSpacing(16);

    auto* heroText = new QVBoxLayout;
    heroText->setSpacing(6);

    m_greeting = new QLabel;
    m_greeting->setObjectName("heroGreeting");
    m_greeting->setWordWrap(false);
    m_greeting->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
    heroText->addWidget(m_greeting);

    auto* brand = new QLabel("SonicCoveradio");
    brand->setObjectName("heroBrand");
    brand->setWordWrap(false);
    brand->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
    heroText->addWidget(brand);

    auto* sub = new QLabel(QString::fromUtf8("沉浸式音乐体验 · 你的私人流媒体电台"));
    sub->setObjectName("heroSubtitle");
    sub->setWordWrap(false);
    sub->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Fixed);
    heroText->addWidget(sub);

    auto* searchBar = new SCSearchBar;
    searchBar->setPlaceholder(QString::fromUtf8("搜索歌曲、歌手、专辑..."));
    searchBar->setMinimumWidth(380);
    connect(searchBar, &SCSearchBar::searchRequested, this, [this](const QString& kw) {
        if (!kw.isEmpty()) { emit searchRequested(kw); emit navigateTo(2); }
    });
    heroText->addWidget(searchBar);

    hero->addLayout(heroText, 1);

    auto* vinyl = new SCVinylWidget(m_themeManager);
    vinyl->setFixedSize(120, 120);
    hero->addWidget(vinyl, 0, Qt::AlignRight | Qt::AlignTop);

    m_root->addLayout(hero);
}

void HomeWidget::setupQuickCards()
{
    // ★ Card Pool：构造时一次性创建 4 张 SCQuickCard
    auto* quickGrid = new QGridLayout;
    quickGrid->setSpacing(10);

    const struct { QString iconSvg; QString label; QString title; QString sub; int page; } entries[] = {
        {":/icons/playlist.svg", QString::fromUtf8("我的歌单"), QString::fromUtf8("歌单库"),   QString::fromUtf8("管理你的音乐收藏"),  3},
        {":/icons/heart.svg",    QString::fromUtf8("我喜欢的"), QString::fromUtf8("红心歌曲"), QString::fromUtf8("你点赞过的所有歌曲"), 6},
        {":/icons/history.svg",  QString::fromUtf8("播放历史"), QString::fromUtf8("最近播放"), QString::fromUtf8("回顾你的听歌轨迹"), 5},
        {":/icons/search.svg",   QString::fromUtf8("发现音乐"), QString::fromUtf8("搜索歌曲"), QString::fromUtf8("探索新的音乐世界"), 2}
    };

    for (int i = 0; i < kQuickPoolSize; ++i) {
        auto* card = new SCQuickCard(m_themeManager, this);
        card->installEventFilter(this);
        card->setEntry(entries[i].iconSvg, entries[i].label,
                       entries[i].title, entries[i].sub, entries[i].page);
        m_quickCards.append(card);
        quickGrid->addWidget(card, 0, i);
    }

    m_root->addLayout(quickGrid);
}

void HomeWidget::setupContentSections()
{
    // 双栏：最近播放 + 推荐歌单
    auto* gridContainer = new QHBoxLayout;
    gridContainer->setSpacing(16);

    // ===== 左栏：最近播放 =====
    auto* recentPanel = new QFrame;
    recentPanel->setObjectName("homeSection");
    recentPanel->setMinimumWidth(300);
    auto* recentLayout = new QVBoxLayout(recentPanel);
    recentLayout->setContentsMargins(10, 8, 10, 10);
    recentLayout->setSpacing(6);
    auto* recentTitle = new SCSectionTitle(QString::fromUtf8("最近播放"), true);
    connect(recentTitle, &SCSectionTitle::moreClicked, this, [this]() { emit navigateTo(5); });
    recentLayout->addWidget(recentTitle);
    m_recentList = new QVBoxLayout;
    m_recentList->setSpacing(3);
    m_recentList->setContentsMargins(0, 0, 0, 0);
    recentLayout->addLayout(m_recentList, 1);
    gridContainer->addWidget(recentPanel, 1);

    // ★ 初始化最近播放 Card Pool（kRecentPoolSize 张 SCSongCard，Song 模式）
    for (int i = 0; i < kRecentPoolSize; ++i) {
        auto* card = new SCSongCard(m_imageLoader, m_themeManager,
                                     SCSongCard::Mode::Song, this);
        card->setProperty("poolType", "recent");
        card->installEventFilter(this);
        card->setVisible(false);
        connectSongCardSignals(card);
        m_recentCards.append(card);
        m_recentList->addWidget(card);
    }

    // ===== 右栏：推荐歌单 =====
    auto* playlistPanel = new QFrame;
    playlistPanel->setObjectName("homeSection");
    playlistPanel->setMinimumWidth(360);
    auto* playlistLayout = new QVBoxLayout(playlistPanel);
    playlistLayout->setContentsMargins(12, 12, 12, 12);
    playlistLayout->setSpacing(8);
    auto* playlistTitle = new SCSectionTitle(QString::fromUtf8("推荐歌单"), true);
    connect(playlistTitle, &SCSectionTitle::moreClicked, this, [this]() { emit navigateTo(3); });
    playlistLayout->addWidget(playlistTitle);
    m_playlistGrid = new QGridLayout;
    m_playlistGrid->setSpacing(16);
    m_playlistGrid->setContentsMargins(0, 0, 0, 0);
    playlistLayout->addLayout(m_playlistGrid);
    gridContainer->addWidget(playlistPanel, 2);
    m_root->addLayout(gridContainer);

    // ★ 初始化推荐歌单 Card Pool（kPlaylistPoolSize 张 SCPlaylistCard，2 列布局）
    for (int i = 0; i < kPlaylistPoolSize; ++i) {
        auto* card = new SCPlaylistCard(m_imageLoader, m_themeManager, this);
        card->setProperty("poolType", "playlist");
        card->installEventFilter(this);
        card->setVisible(false);
        connectPlaylistCardSignals(card);
        m_playlistCards.append(card);
        int col = i % 2;
        int row = i / 2;
        m_playlistGrid->addWidget(card, row, col);
    }

    // 每日推荐 / 新歌速递 / 排行榜 — 同一模板×3
    auto addSongSection = [this](const QString& title, QVBoxLayout*& listOut,
                                  QList<SCSongCard*>& pool, int poolSize,
                                  SCSongCard::Mode mode, const QString& poolType) {
        auto* panel = new QFrame;
        panel->setObjectName("homeSection");
        auto* lay = new QVBoxLayout(panel);
        lay->setContentsMargins(12, 12, 12, 12);
        lay->setSpacing(8);
        auto* sectionTitle = new SCSectionTitle(title, false);
        lay->addWidget(sectionTitle);
        listOut = new QVBoxLayout;
        listOut->setSpacing(8);
        lay->addLayout(listOut);
        m_root->addWidget(panel);

        // ★ 创建 Card Pool
        for (int i = 0; i < poolSize; ++i) {
            auto* card = new SCSongCard(m_imageLoader, m_themeManager, mode, this);
            card->setProperty("poolType", poolType);
            card->installEventFilter(this);
            card->setVisible(false);
            connectSongCardSignals(card);
            pool.append(card);
            listOut->addWidget(card);
        }
    };
    addSongSection(QString::fromUtf8("每日推荐"), m_dailySongList,
                   m_dailyCards, kDailyPoolSize, SCSongCard::Mode::Song, "daily");
    addSongSection(QString::fromUtf8("新歌速递"), m_newSongList,
                   m_newSongCards, kNewSongPoolSize, SCSongCard::Mode::Song, "newSong");
    addSongSection(QString::fromUtf8("排行榜"),   m_rankingList,
                   m_rankingCards, kRankingPoolSize, SCSongCard::Mode::Ranking, "ranking");
}

bool HomeWidget::eventFilter(QObject* obj, QEvent* ev)
{
    if (ev->type() == QEvent::MouseButtonRelease) {
        if (auto* w = qobject_cast<QWidget*>(obj)) {
            // ★ 快捷入口：通过 property("pageIndex") 触发导航
            if (w->property("isQuickCard").toBool()) {
                int pageIdx = w->property("pageIndex").toInt();
                emit navigateTo(pageIdx);
                return true;
            }

            // ★ 通过 poolType 区分卡片类型，再用 indexOf 找索引
            QString poolType = w->property("poolType").toString();

            // ★ 修复多弹窗 Bug：playlist 卡片不再由 eventFilter 处理
            //   SCPlaylistCard::mousePressEvent 会 emit viewDetailRequested（单击进详情）
            //   HomeWidget::connectPlaylistCardSignals 已连接该信号 → emit playlistClicked
            //   原 eventFilter 的 playlistContentPlayRequested（播放）语义不符合"单击进详情"
            //   如需"单击播放"，应通过右键菜单或双击事件，而非单击
            //   这里 return false 让事件继续传递给 SCPlaylistCard

            if (poolType == "ranking") {
                if (auto* card = qobject_cast<SCSongCard*>(w)) {
                    // ★ 排行榜点击进入歌单详情
                    int id = card->song()["id"].toInt();
                    emit playlistClicked(id);
                    return true;
                }
            }
            if (poolType == "daily") {
                if (auto* card = qobject_cast<SCSongCard*>(w)) {
                    int idx = m_dailyCards.indexOf(card);
                    emit playPlaylistRequested(m_dailySongsFull, idx >= 0 ? idx : 0);
                    return true;
                }
            }
            if (poolType == "newSong") {
                if (auto* card = qobject_cast<SCSongCard*>(w)) {
                    int idx = m_newSongCards.indexOf(card);
                    emit playPlaylistRequested(m_newSongsFull, idx >= 0 ? idx : 0);
                    return true;
                }
            }
            if (poolType == "recent") {
                if (auto* card = qobject_cast<SCSongCard*>(w)) {
                    int idx = m_recentCards.indexOf(card);
                    // ★ 网易云式：从完整列表的该位置开始播放整单
                    emit playPlaylistRequested(m_recentSongsFull, idx >= 0 ? idx : 0);
                    return true;
                }
            }
        }
    }
    return SCGlassWidget::eventFilter(obj, ev);
}

void HomeWidget::loadData()
{
    if (m_recentReqId != 0 || m_playlistReqId != 0 || m_recommendReqId != 0) {
        LOG_DEBUG("[HomeWidget::loadData]" << "requests already in flight, skipping duplicate");
        return;
    }

    m_localPlaylists = QJsonArray();
    m_neteasePlaylists = QJsonArray();

    m_recentReqId = m_net->send(NetRequest::makeGet(0, "/history/recent?limit=6", "home-recent"));
    m_playlistReqId = m_net->send(NetRequest::makeGet(0, "/playlist", "home-playlists"));
    m_recommendReqId = m_net->send(NetRequest::makeGet(0, "/recommend/home", "home-feed"));

    LOG_INFO("[HomeWidget::loadData]" << "started 3 requests: recent=" << m_recentReqId
             << " playlist=" << m_playlistReqId << " recommend=" << m_recommendReqId);
}

void HomeWidget::onNetResponse(quint64 requestId, const NetResponse& resp)
{
    if (requestId == m_recentReqId) {
        m_recentReqId = 0;
        LOG_DEBUG("[HomeWidget::onNetResponse]" << "recent data arrived, isOk=" << resp.isHttpOk()
                  << " items=" << resp.arrayData().size());
        if (resp.isHttpOk()) {
            refreshRecent(resp.arrayData());
        }
        checkLoadingDone();
        return;
    }

    if (requestId == m_playlistReqId) {
        m_playlistReqId = 0;
        LOG_DEBUG("[HomeWidget::onNetResponse]" << "local playlist data arrived, items=" << resp.arrayData().size());
        if (resp.isHttpOk()) {
            QJsonArray list = resp.arrayData();
            for (int i = 0; i < list.size(); ++i) {
                QJsonObject obj = list[i].toObject();
                if (!obj.contains("source")) obj["source"] = "local";
                list[i] = obj;
            }
            m_localPlaylists = list;
        }
        tryMergePlaylists();
        return;
    }

    if (requestId == m_recommendReqId) {
        m_recommendReqId = 0;
        LOG_DEBUG("[HomeWidget::onNetResponse]" << "feed data arrived, isOk=" << resp.isHttpOk());
        if (resp.isHttpOk()) {
            QJsonArray sections = resp.jsonData["sections"].toArray();
            for (int i = 0; i < sections.size(); ++i) {
                QJsonObject sec = sections[i].toObject();
                QString type = sec["type"].toString();

                if (type == "dailySongs") {
                    refreshDailySongs(sec["songs"].toArray());
                } else if (type == "recommendPlaylists") {
                    QJsonArray pls = sec["playlists"].toArray();
                    for (int j = 0; j < pls.size(); ++j) {
                        QJsonObject obj = pls[j].toObject();
                        if (!obj.contains("source")) obj["source"] = "netease";
                        pls[j] = obj;
                    }
                    m_neteasePlaylists = pls;
                } else if (type == "newSongs") {
                    refreshNewSongs(sec["songs"].toArray());
                } else if (type == "rankings") {
                    refreshRankings(sec["rankings"].toArray());
                }
            }
        }
        tryMergePlaylists();
        return;
    }
}

void HomeWidget::tryMergePlaylists()
{
    if (m_playlistReqId != 0 || m_recommendReqId != 0)
        return; // 还有请求未返回

    // 合并：本地歌单在前，网易云歌单在后
    QJsonArray merged = m_localPlaylists;
    for (const auto& v : m_neteasePlaylists)
        merged.append(v);

    refreshPlaylists(merged);
    checkLoadingDone();
}

void HomeWidget::refreshPlaylists(const QJsonArray& playlists)
{
    QElapsedTimer t; t.start();

    // ★ Card Pool 复用：仅更新数据，不 delete/new
    int count = std::min<int>(kPlaylistPoolSize, static_cast<int>(playlists.size()));
    for (int i = 0; i < kPlaylistPoolSize; ++i) {
        if (i < count) {
            m_playlistCards[i]->setPlaylist(playlists[i].toObject(),
                                             playlists[i].toObject()["source"].toString());
        } else {
            m_playlistCards[i]->clear();
        }
    }

    // ★ 空状态提示
    if (m_playlistEmptyHint) m_playlistEmptyHint->setVisible(count == 0);
    if (count == 0 && !m_playlistEmptyHint) {
        m_playlistEmptyHint = new QLabel(QString::fromUtf8("暂无歌单"));
        m_playlistEmptyHint->setObjectName("emptyHint");
        m_playlistGrid->addWidget(m_playlistEmptyHint, 0, 0);
    }

    LOG_DEBUG("[HomeWidget::refreshPlaylists]" << "updated" << count
              << "playlist cards (reused, no new/delete), cost=" << t.elapsed() << "ms");
}

void HomeWidget::refreshRecent(const QJsonArray& songs)
{
    QElapsedTimer t; t.start();

    // ★ 保存完整列表用于网易云式整单播放
    m_recentSongsFull = songs;

    // ★ Card Pool 复用
    int count = std::min<int>(kRecentPoolSize, static_cast<int>(songs.size()));
    for (int i = 0; i < kRecentPoolSize; ++i) {
        if (i < count) {
            m_recentCards[i]->setSong(songs[i].toObject());
        } else {
            m_recentCards[i]->clear();
        }
    }

    // ★ 空状态提示
    if (m_recentEmptyHint) m_recentEmptyHint->setVisible(count == 0);
    if (count == 0 && !m_recentEmptyHint) {
        m_recentEmptyHint = new QLabel(QString::fromUtf8("暂无播放记录"));
        m_recentEmptyHint->setObjectName("emptyHint");
        m_recentList->addWidget(m_recentEmptyHint);
    }

    LOG_DEBUG("[HomeWidget::refreshRecent]" << "updated" << count
              << "recent cards (reused, no new/delete), cost=" << t.elapsed() << "ms");
}

void HomeWidget::refreshSongRow(QList<SCSongCard*>& pool, QVBoxLayout* listLayout,
                                QJsonArray& storage, const QJsonArray& songs,
                                const QString& emptyMsg)
{
    QElapsedTimer t; t.start();

    storage = songs;
    int poolSize = pool.size();
    int count = std::min<int>(poolSize, static_cast<int>(songs.size()));

    for (int i = 0; i < poolSize; ++i) {
        if (i < count) {
            pool[i]->setSong(songs[i].toObject());
        } else {
            pool[i]->clear();
        }
    }

    // ★ 空状态提示（按 layout 区分）
    QLabel** hintPtr = nullptr;
    if (listLayout == m_dailySongList) hintPtr = &m_dailyEmptyHint;
    else if (listLayout == m_newSongList) hintPtr = &m_newSongEmptyHint;
    else if (listLayout == m_rankingList) hintPtr = &m_rankingEmptyHint;
    else if (listLayout == m_recentList) hintPtr = &m_recentEmptyHint;

    if (hintPtr) {
        if (*hintPtr) (*hintPtr)->setVisible(count == 0);
        if (count == 0 && !*hintPtr) {
            *hintPtr = new QLabel(emptyMsg);
            (*hintPtr)->setObjectName("emptyHint");
            listLayout->addWidget(*hintPtr);
        }
    }

    LOG_DEBUG("[HomeWidget::refreshSongRow]" << "updated" << count
              << "cards (reused, no new/delete), cost=" << t.elapsed() << "ms");
}

void HomeWidget::refreshDailySongs(const QJsonArray& songs)
{
    refreshSongRow(m_dailyCards, m_dailySongList, m_dailySongsFull, songs,
                   QString::fromUtf8("登录网易云后可获取每日推荐"));
}

void HomeWidget::refreshNewSongs(const QJsonArray& songs)
{
    refreshSongRow(m_newSongCards, m_newSongList, m_newSongsFull, songs,
                   QString::fromUtf8("暂无新歌"));
}

void HomeWidget::refreshRankings(const QJsonArray& rankings)
{
    QElapsedTimer t; t.start();

    int count = std::min<int>(kRankingPoolSize, static_cast<int>(rankings.size()));
    for (int i = 0; i < kRankingPoolSize; ++i) {
        if (i < count) {
            m_rankingCards[i]->setRanking(rankings[i].toObject(), i + 1);
        } else {
            m_rankingCards[i]->clear();
        }
    }

    // ★ 空状态提示
    if (m_rankingEmptyHint) m_rankingEmptyHint->setVisible(count == 0);
    if (count == 0 && !m_rankingEmptyHint) {
        m_rankingEmptyHint = new QLabel(QString::fromUtf8("暂无排行榜"));
        m_rankingEmptyHint->setObjectName("emptyHint");
        m_rankingList->addWidget(m_rankingEmptyHint);
    }

    LOG_DEBUG("[HomeWidget::refreshRankings]" << "updated" << count
              << "ranking cards (reused, no new/delete), cost=" << t.elapsed() << "ms");
}

void HomeWidget::showLoading()
{
    m_loading = true;

    // ★ Skeleton Pool：直接复用已有池子，调用 setSkeleton()
    for (int i = 0; i < kRecentPoolSize; ++i)        m_recentCards[i]->setSkeleton();
    for (int i = 0; i < kPlaylistPoolSize; ++i)      m_playlistCards[i]->setSkeleton();
    for (int i = 0; i < kDailyPoolSize; ++i)         m_dailyCards[i]->setSkeleton();
    for (int i = 0; i < kNewSongPoolSize; ++i)       m_newSongCards[i]->setSkeleton();
    for (int i = 0; i < kRankingPoolSize; ++i)       m_rankingCards[i]->setSkeleton();

    // 隐藏空状态提示
    if (m_recentEmptyHint)   m_recentEmptyHint->setVisible(false);
    if (m_playlistEmptyHint) m_playlistEmptyHint->setVisible(false);
    if (m_dailyEmptyHint)    m_dailyEmptyHint->setVisible(false);
    if (m_newSongEmptyHint)  m_newSongEmptyHint->setVisible(false);
    if (m_rankingEmptyHint)  m_rankingEmptyHint->setVisible(false);
}

void HomeWidget::checkLoadingDone()
{
    if (m_recentReqId == 0 && m_playlistReqId == 0 && m_recommendReqId == 0) {
        m_loading = false;
        LOG_INFO("[HomeWidget::checkLoadingDone]" << "all 3 data sources loaded, emitting dataReady()");
        emit dataReady();
        // ★ v3: 用 debounce 版，合并多次触发
        scheduleLoadVisibleImages();
    }
}

/// ★ v3: debounce 版 loadVisibleImages
///   利用 Qt 事件循环合并：多次调用只投递一次 QueuedConnection
///   在当前事件循环结束时统一执行，避免滚动时高频触发
void HomeWidget::scheduleLoadVisibleImages()
{
    if (m_loadVisiblePending) return;
    m_loadVisiblePending = true;
    QMetaObject::invokeMethod(this, [this]() {
        m_loadVisiblePending = false;
        loadVisibleImages();
    }, Qt::QueuedConnection);
}

// ====== ★ UI性能诊断 ======
void HomeWidget::showEvent(QShowEvent* e)
{
    SCGlassWidget::showEvent(e);
    if (m_scroll) {
        m_scroll->horizontalScrollBar()->setValue(0);
    }
    if (m_firstShow) {
        m_firstShow = false;
        LOG_DEBUG("[HomeWidget::showEvent]" << "first show, triggering loadData");
        loadData();
    } else {
        LOG_DEBUG("[HomeWidget::showEvent]" << "not first show, skipping loadData");
    }
}

void HomeWidget::paintEvent(QPaintEvent* e)
{
    if (m_perf) m_perf->startFrame();
    SCGlassWidget::paintEvent(e);
    if (m_perf) m_perf->endFrame();
}

bool HomeWidget::event(QEvent* e)
{
    if (m_perf) m_perf->countLayoutPolish(e->type());
    return SCGlassWidget::event(e);
}

bool HomeWidget::isCardVisible(QWidget* card) const
{
    if (!card || !card->isVisible() || !m_scroll || !m_content)
        return false;

    // ★ 用 mapTo 而非手算 translate，避免多层嵌套坐标转换错误
    //   card 在 m_content 中，m_content 在 scroll viewport 中
    const QRect viewportRect = m_scroll->viewport()->rect();
    const QPoint cardTopLeft = card->mapTo(m_scroll->viewport(), QPoint(0, 0));
    const QRect cardRect(cardTopLeft, card->size());

    // margin=80：viewport 上下方 80px 内的卡片也算可见（预加载下一屏）
    constexpr int kPreloadMargin = 80;
    QRect expanded = viewportRect.adjusted(0, -kPreloadMargin, 0, kPreloadMargin);
    return expanded.intersects(cardRect);
}

void HomeWidget::loadVisibleImages()
{
    // ★ 用单个 QElapsedTimer 记录耗时，定位性能
    QElapsedTimer t; t.start();

    int loadedCount = 0;
    auto loadCards = [this, &loadedCount](const QVector<SCSongCard*>& cards) {
        for (auto* card : cards) {
            if (card && card->isVisible() && isCardVisible(card)) {
                card->loadCoverIfNeeded();
                ++loadedCount;
            }
        }
    };

    auto loadPlaylistCards = [this, &loadedCount](const QVector<SCPlaylistCard*>& cards) {
        for (auto* card : cards) {
            if (card && card->isVisible() && isCardVisible(card)) {
                card->loadCoverIfNeeded();
                ++loadedCount;
            }
        }
    };

    loadCards(m_recentCards);
    loadCards(m_dailyCards);
    loadCards(m_newSongCards);
    loadCards(m_rankingCards);
    loadPlaylistCards(m_playlistCards);

    if (loadedCount > 0) {
        LOG_DEBUG("[HomeWidget::loadVisibleImages]" << "triggered" << loadedCount
                  << "card loads, cost=" << t.elapsed() << "ms");
    }
}

void HomeWidget::connectSongCardSignals(SCSongCard* card)
{
    connect(card, &SCSongCard::playRequested, this, [this](const QJsonObject& song) {
        emit playRequested(song);
    });
    connect(card, &SCSongCard::playNextRequested, this, [this](const QJsonObject& song) {
        // 插入到播放列表下一首
        QJsonArray arr;
        arr.append(song);
        emit playPlaylistRequested(arr, 0);
    });
    connect(card, &SCSongCard::likeRequested, this, [this](const QJsonObject& song) {
        emit likeRequested(song);
    });
    connect(card, &SCSongCard::addToPlaylistRequested, this, [this](const QJsonObject& song) {
        emit addToPlaylistRequested(song);
    });
    connect(card, &SCSongCard::viewAlbumRequested, this, [this](const QJsonObject& song) {
        emit viewAlbumRequested(song);
    });
    connect(card, &SCSongCard::copySongNameRequested, this, [](const QString& name) {
        QApplication::clipboard()->setText(name);
    });
}

void HomeWidget::connectPlaylistCardSignals(SCPlaylistCard* card)
{
    connect(card, &SCPlaylistCard::playRequested, this, [this](int playlistId) {
        emit playlistContentPlayRequested(playlistId);
    });
    connect(card, &SCPlaylistCard::viewDetailRequested, this, [this](int playlistId) {
        emit playlistClicked(playlistId);
    });
}

void HomeWidget::setGreeting(const QString& nickname)
{
    // ★ P0-12 修复：使用本地时间而非 UTC 时间
    //   原代码 currentDateTimeUtc() 对中国用户（UTC+8）偏移 8 小时，
    //   凌晨 4 点 UTC 实际是中午 12 点 CST，greeting 文案错乱
    QDateTime now = QDateTime::currentDateTime();
    int h = now.time().hour();
    QString greeting;
    if (h < 6) greeting = QString::fromUtf8("夜深了");
    else if (h < 12) greeting = QString::fromUtf8("早上好");
    else if (h < 18) greeting = QString::fromUtf8("下午好");
    else greeting = QString::fromUtf8("晚上好");

    m_greeting->setText(greeting + QString::fromUtf8("，") + nickname);
}

void HomeWidget::refresh()
{
    // ★ Card Pool 架构：不再 clearLayout + delete + new
    //   只需把所有池子切到 skeleton 状态，等待网络响应后 setSong/setPlaylist
    showLoading();
    loadData();
}

void HomeWidget::showEmptyHint(QVBoxLayout* listLayout, const QString& msg)
{
    // 兼容保留接口：将池子全部 clear() 并显示空提示
    auto hideAll = [listLayout]() {
        for (int i = 0; i < listLayout->count(); ++i) {
            QLayoutItem* item = listLayout->itemAt(i);
            if (item && item->widget()) item->widget()->setVisible(false);
        }
    };
    hideAll();

    QLabel** hintPtr = nullptr;
    if (listLayout == m_recentList)        hintPtr = &m_recentEmptyHint;
    else if (listLayout == m_dailySongList) hintPtr = &m_dailyEmptyHint;
    else if (listLayout == m_newSongList)   hintPtr = &m_newSongEmptyHint;
    else if (listLayout == m_rankingList)   hintPtr = &m_rankingEmptyHint;

    if (hintPtr) {
        if (!*hintPtr) {
            *hintPtr = new QLabel(msg);
            (*hintPtr)->setObjectName("emptyHint");
            listLayout->addWidget(*hintPtr);
        } else {
            (*hintPtr)->setText(msg);
            (*hintPtr)->setVisible(true);
        }
    }
}
