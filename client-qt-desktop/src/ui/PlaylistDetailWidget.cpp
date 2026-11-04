#include "PlaylistDetailWidget.h"
#include "PlaylistModel.h"
#include "PlaylistDelegate.h"
#include "core/network/NetworkService.h"
#include "core/image/ImageLoader.h"
#include "core/theme/ThemeManager.h"
#include "application/PlayerController.h"
#include "service/playlist/PlaylistService.h"
#include "service/like/LikeService.h"
#include "ui/menu/SongContextMenu.h"
#include "widgets/SCGlassWidget.h"
#include "widgets/SCToastWidget.h"
#include "utils/Logger.hpp"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QScrollBar>
#include <QTimer>
#include <QHideEvent>
#include <QSet>
#include <QJsonObject>
#include <QJsonArray>
#include <QInputDialog>
#include <QLineEdit>
#include <QVector>

namespace {
/// 收集当前歌单所有封面 URL（用于按 URL 取消请求，避免误伤其他 widget）
QSet<QString> collectTrackCoverUrls(const QJsonArray& tracks) {
    QSet<QString> urls;
    for (const auto& v : tracks) {
        QJsonObject t = v.toObject();
        QString cover = t["cover"].toString();
        if (!cover.isEmpty()) urls.insert(cover);
    }
    return urls;
}

/// 把 PlaylistService 返回的 QJsonArray 转换为 SongContextMenu 所需的 PlaylistInfo 列表
/// 兼容后端字段命名：id / playlistId, name / playlistName
QVector<SongContextMenu::PlaylistInfo> toPlaylistInfos(const QJsonArray& arr) {
    QVector<SongContextMenu::PlaylistInfo> out;
    out.reserve(arr.size());
    for (const auto& v : arr) {
        QJsonObject obj = v.toObject();
        SongContextMenu::PlaylistInfo info;
        info.id = obj["id"].toVariant().toLongLong();
        if (info.id <= 0) info.id = obj["playlistId"].toVariant().toLongLong();
        info.name = obj["name"].toString();
        if (info.name.isEmpty()) info.name = obj["playlistName"].toString();
        if (info.id > 0 && !info.name.isEmpty()) {
            out.append(info);
        }
    }
    return out;
}
}

PlaylistDetailWidget::PlaylistDetailWidget(NetworkService* net, ImageLoader* imageLoader,
                                           PlayerController* controller,
                                           PlaylistService* playlistService,
                                           LikeService* likeService,
                                           ThemeManager* themeManager,
                                           QWidget* parent)
    : QWidget(parent)
    , m_net(net)
    , m_imageLoader(imageLoader)
    , m_controller(controller)
    , m_playlistService(playlistService)
    , m_likeService(likeService)
    , m_themeManager(themeManager)
{
    setObjectName("playlistDetail");
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    connect(m_net, &NetworkService::responseReceived, this, &PlaylistDetailWidget::onNetResponse, Qt::QueuedConnection);
    if (m_controller) {
        connect(m_controller, &PlayerController::songChanged, this, &PlaylistDetailWidget::onSongChanged, Qt::QueuedConnection);
    }

    // ===== Phase 3：连接 Service 信号 → Toast 反馈 / 缓存填充 =====
    // ★ 设计：所有 Service 信号在本 Widget 统一接收，避免在多个 Lambda 中重复 Toast 逻辑
    if (m_playlistService) {
        connect(m_playlistService, &PlaylistService::playlistsLoaded,
                this, &PlaylistDetailWidget::onPlaylistsLoaded, Qt::QueuedConnection);
        connect(m_playlistService, &PlaylistService::addToPlaylistResult,
                this, &PlaylistDetailWidget::onAddToPlaylistResult, Qt::QueuedConnection);
        connect(m_playlistService, &PlaylistService::createAndAddToPlaylistResult,
                this, &PlaylistDetailWidget::onCreateAndAddToPlaylistResult, Qt::QueuedConnection);
        // ★ Phase 4：从歌单移除结果反馈（Toast + 本地模型同步）
        connect(m_playlistService, &PlaylistService::removeFromPlaylistResult,
                this, &PlaylistDetailWidget::onRemoveFromPlaylistResult, Qt::QueuedConnection);
    }
    if (m_likeService) {
        connect(m_likeService, &LikeService::likeChanged,
                this, &PlaylistDetailWidget::onLikeChanged, Qt::QueuedConnection);
        connect(m_likeService, &LikeService::operationFailed,
                this, &PlaylistDetailWidget::onLikeOperationFailed, Qt::QueuedConnection);
    }

    m_scrollDebounceTimer = new QTimer(this);
    m_scrollDebounceTimer->setInterval(kScrollDebounceMs);
    m_scrollDebounceTimer->setSingleShot(true);
    connect(m_scrollDebounceTimer, &QTimer::timeout,
            this, &PlaylistDetailWidget::onScrollSettled);
}

PlaylistDetailWidget::~PlaylistDetailWidget()
{
    if (m_delegate) {
        m_delegate->clearCache();
    }
}

void PlaylistDetailWidget::setupUi()
{
    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 16, 24, 16);
    layout->setSpacing(12);

    QHBoxLayout* header = new QHBoxLayout();

    m_backBtn = new QPushButton("< 返回歌单");
    m_backBtn->setFlat(true);
    m_backBtn->setFocusPolicy(Qt::TabFocus);
    connect(m_backBtn, &QPushButton::clicked, this, &PlaylistDetailWidget::backRequested);
    header->addWidget(m_backBtn);

    header->addStretch();

    m_playAllBtn = new QPushButton(QString::fromUtf8("播放全部"));
    m_playAllBtn->setObjectName("primaryBtn");
    connect(m_playAllBtn, &QPushButton::clicked, this, [this]() {
        emit playPlaylistRequested(m_model->tracks(), 0);
    });
    header->addWidget(m_playAllBtn);

    m_syncBtn = new QPushButton(QString::fromUtf8("重新同步"));
    m_syncBtn->setObjectName("primaryBtn");
    connect(m_syncBtn, &QPushButton::clicked, this, &PlaylistDetailWidget::doResync);
    header->addWidget(m_syncBtn);

    m_refreshBtn = new QPushButton(QString::fromUtf8("刷新"));
    m_refreshBtn->setObjectName("primaryBtn");
    connect(m_refreshBtn, &QPushButton::clicked, this, [this]() {
        loadPlaylist(m_currentPlaylistId);
    });
    header->addWidget(m_refreshBtn);

    layout->addLayout(header);

    m_title = new QLabel;
    m_title->setObjectName("title");
    layout->addWidget(m_title);

    m_desc = new QLabel;
    m_desc->setObjectName("subtitle");
    m_desc->setWordWrap(true);
    layout->addWidget(m_desc);

    m_syncLabel = new QLabel;
    m_syncLabel->setObjectName("subtitle");
    m_syncLabel->setVisible(false);
    layout->addWidget(m_syncLabel);

    m_model = new PlaylistModel(this);
    m_delegate = new PlaylistDelegate(m_imageLoader, m_controller, m_themeManager, this);

    m_list = new QListView;
    m_list->setObjectName("trackList");
    m_list->setSpacing(0);
    m_list->setModel(m_model);
    m_list->setItemDelegate(m_delegate);
    m_list->setDragDropMode(QAbstractItemView::InternalMove);
    m_list->setDefaultDropAction(Qt::MoveAction);
    m_list->setDragEnabled(true);
    m_list->setAcceptDrops(true);
    m_list->setDropIndicatorShown(true);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->viewport()->setAutoFillBackground(false);

    // ★ Phase 2：启用右键菜单（customContextMenuRequested 信号 → onContextMenuRequested 槽）
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_list, &QWidget::customContextMenuRequested,
            this, &PlaylistDetailWidget::onContextMenuRequested);

    connect(m_list, &QListView::doubleClicked, this, &PlaylistDetailWidget::onListDoubleClicked);
    connect(m_list->model(), &QAbstractItemModel::rowsMoved, this, &PlaylistDetailWidget::onDragReorder);
    connect(m_delegate, &PlaylistDelegate::coverReady, this, [this](const QString&) {
        m_list->viewport()->update();
    });

    connect(m_list->verticalScrollBar(), &QScrollBar::valueChanged,
            this, &PlaylistDetailWidget::onScrollChanged);

    SCGlassWidget* listContainer = new SCGlassWidget;
    listContainer->setObjectName("trackListContainer");
    QVBoxLayout* containerLayout = new QVBoxLayout(listContainer);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->addWidget(m_list);

    layout->addWidget(listContainer, 1);
}

void PlaylistDetailWidget::onNetResponse(quint64 reqId, const NetResponse& resp)
{
    if (reqId == m_detailReqId) {
        m_detailReqId = 0;
        if (!resp.isHttpOk()) {
            m_title->setText(QString::fromUtf8("加载失败"));
            return;
        }

        QString name = resp.jsonData["name"].toString(QString::fromUtf8("歌单"));
        m_title->setText(name);

        int total = resp.jsonData["trackCount"].toInt(0);
        QString src = resp.jsonData["source"].toString("");
        m_desc->setText(QString::fromUtf8("共 %1 首").arg(total) +
                        (src.isEmpty() ? "" : QString::fromUtf8("  来源: %1").arg(src)));

        QJsonArray tracks = resp.jsonData["tracks"].toArray();
        m_playlistData = resp.jsonData;

        m_delegate->clearCache();
        m_model->setTracks(tracks);

        return;
    }

    if (reqId == m_syncReqId) {
        if (resp.isHttpOk()) {
            m_syncLabel->setText(QString::fromUtf8("同步已启动..."));
            pollSyncProgress(0);
        } else {
            m_syncLabel->setText(QString::fromUtf8("同步失败"));
            m_syncBtn->setEnabled(true);
        }
        return;
    }

    if (reqId == m_reorderReqId) {
        m_reorderReqId = 0;
        if (!resp.isHttpOk()) {
            LOG_WARN("[PlaylistDetail]" << "reorder failed, http=" << resp.httpStatusCode);
        }
        return;
    }

    if (reqId == m_syncPollReqId) {
        m_syncPollReqId = 0;
        if (!resp.isHttpOk() && m_syncPollRetry < 60) {
            m_syncPollRetry++;
            pollSyncProgress(m_syncPollRetry);
            return;
        }

        QString status = resp.jsonData["status"].toString();
        if (status == "success") {
            m_syncLabel->setText(QString::fromUtf8("同步完成"));
            m_syncBtn->setEnabled(true);
            loadPlaylist(m_currentPlaylistId);
        } else if (status == "failed") {
            m_syncLabel->setText(QString::fromUtf8("同步失败"));
            m_syncBtn->setEnabled(true);
        } else if (m_syncPollRetry < 60) {
            m_syncLabel->setText(QString::fromUtf8("同步中..."));
            m_syncPollRetry++;
            pollSyncProgress(m_syncPollRetry);
        } else {
            m_syncLabel->setText(QString::fromUtf8("同步超时"));
            m_syncBtn->setEnabled(true);
        }
        return;
    }
}

void PlaylistDetailWidget::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    // ★ 按 URL 取消（不再误伤其他 widget 的请求）
    if (m_imageLoader && m_model) {
        QSet<QString> urls = collectTrackCoverUrls(m_model->tracks());
        if (!urls.isEmpty()) {
            m_imageLoader->cancelRequests(urls);
        }
    }
    if (m_delegate) {
        m_delegate->clearCache();
    }
    // ★ Phase 3：失效歌单列表缓存，下次进入页面右键时重新加载
    //   避免长期持有过期歌单列表（用户可能在别处创建/删除/重命名歌单）
    m_playlistsCache = QJsonArray();
    m_playlistsLoading = false;
    LOG_INFO("[PlaylistDetail] hideEvent: canceled track-cover requests, invalidated playlists cache");
}

void PlaylistDetailWidget::loadPlaylist(qint64 playlistId)
{
    m_currentPlaylistId = playlistId;
    m_syncLabel->setVisible(false);
    NetRequest req = NetRequest::makeGet(0, QString("/playlist/%1").arg(playlistId), "playlist-detail");
    m_detailReqId = m_net->send(req);
}

void PlaylistDetailWidget::onListDoubleClicked(const QModelIndex& index)
{
    if (!index.isValid()) return;
    // ★ 清除选中状态，避免双击播放后整个卡片区域保持选中高亮
    //   QListView 默认选中模式为 SingleSelection，双击会选中该行，
    //   但播放后选中状态不会自动清除，导致所有行显示选中背景（因为 delegate 手动绘制选中状态）
    m_list->clearSelection();
    emit playPlaylistRequested(m_model->tracks(), index.row());
}

void PlaylistDetailWidget::doResync()
{
    m_syncBtn->setEnabled(false);
    m_syncLabel->setText(QString::fromUtf8("正在触发同步..."));
    m_syncLabel->setVisible(true);
    m_syncPollRetry = 0;
    NetRequest req = NetRequest::makePost(0, "/netease/sync/playlists", QJsonObject(), "sync");
    m_syncReqId = m_net->send(req);
}

void PlaylistDetailWidget::pollSyncProgress(int attempt)
{
    QTimer::singleShot(2000, this, [this]() {
        NetRequest req = NetRequest::makeGet(0, "/netease/sync/latest", "sync-poll");
        m_syncPollReqId = m_net->send(req);
    });
}

void PlaylistDetailWidget::onDragReorder()
{
    if (m_reorderPending) return;
    m_reorderPending = true;

    QTimer::singleShot(300, this, [this]() {
        m_reorderPending = false;

        QJsonArray trackIds;
        QJsonArray tracks = m_model->tracks();
        for (const auto& v : tracks) {
            trackIds.append(v.toObject()["musicId"].toVariant().toLongLong());
        }

        // ★ D-006 修复：拖拽排序后同步 m_playlistData 缓存，避免缓存过期。
        //   原代码仅更新 model 并 POST 后端，未更新 m_playlistData["tracks"]，
        //   导致后续 onRemoveFromPlaylistResult 读取的缓存顺序与 model 不一致。
        //   虽然当前按 musicId 查找（顺序无关），但保持缓存一致性是防御性编程。
        m_playlistData["tracks"] = tracks;

        QJsonObject body;
        body["trackIds"] = trackIds;

        NetRequest req = NetRequest::makePost(0,
            QString("/playlist/%1/tracks/reorder").arg(m_currentPlaylistId), body, "reorder");
        m_reorderReqId = m_net->send(req);
    });
}

void PlaylistDetailWidget::onSongChanged(const QJsonObject& song)
{
    Q_UNUSED(song);
    // ★ 局部 repaint：仅 update 当前行 + 旧行
    //   避免 200 行 viewport 全量重绘
    if (!m_model || !m_controller) {
        if (m_list) m_list->viewport()->update();
        return;
    }

    QJsonObject current = m_controller->currentSong();
    QString currentId = current["musicId"].toString();
    QString prevId = m_lastPlayedTrackId;
    m_lastPlayedTrackId = currentId;

    if (currentId.isEmpty() && prevId.isEmpty()) {
        m_list->viewport()->update();
        return;
    }

    // 找到新行 + 旧行，仅 update 这两行
    const QJsonArray tracks = m_model->tracks();
    for (int i = 0; i < tracks.size(); ++i) {
        QString id = tracks[i].toObject()["musicId"].toString();
        if (id == currentId || id == prevId) {
            QModelIndex idx = m_model->index(i, 0);
            if (idx.isValid()) {
                m_list->update(idx);
            }
        }
    }
}

// ============================================================
// Phase 2 + Phase 3：右键菜单集成
// ============================================================

void PlaylistDetailWidget::ensureContextMenu()
{
    if (m_contextMenu) return;

    // ★ Phase 6 (D-4-B)：SongContextMenu 不再需要 ThemeManager 参数
    //   QSS 通过全局主题文件中的 QMenu#songContextMenu 段注入
    m_contextMenu = new SongContextMenu(this);

    // ===== Phase 2：播放控制组（直接调 PlayerController） =====
    connect(m_contextMenu, &SongContextMenu::playRequested, this, [this](const QJsonObject& song) {
        // 复用双击行为：从当前曲位置开始播放整个歌单
        // ★ const 绑定避免 QJsonArray::operator[] 非_const 重载触发 COW detach（对齐 onSongChanged 中第 356 行的写法）
        const QJsonArray tracks = m_model ? m_model->tracks() : QJsonArray();
        int row = -1;
        for (int i = 0; i < tracks.size(); ++i) {
            if (tracks[i].toObject()["musicId"] == song["musicId"]) {
                row = i;
                break;
            }
        }
        emit playPlaylistRequested(tracks, row >= 0 ? row : 0);
    });

    connect(m_contextMenu, &SongContextMenu::insertNextRequested, this, [this](const QJsonObject& song) {
        if (m_controller) {
            m_controller->insertNext(song);
        }
    });

    connect(m_contextMenu, &SongContextMenu::appendToQueueRequested, this, [this](const QJsonObject& song) {
        if (m_controller) {
            m_controller->appendToQueue(song);
        }
    });

    // ===== Phase 3：收藏切换（LikeService::toggleLike） =====
    // ★ 设计：菜单显示文案已由 liked 状态决定（"收藏"/"取消收藏"），用户点击后：
    //   1. 读取当前 like 状态（isLiked 同步读缓存）
    //   2. 反转得到目标态 targetLiked
    //   3. 调 toggleLike(musicId, targetLiked)（内部乐观更新 + 失败回滚）
    //   4. Service 完成后通过 likeChanged/operationFailed 信号反馈 → onLikeChanged/onLikeOperationFailed
    connect(m_contextMenu, &SongContextMenu::likeRequested, this, [this](const QJsonObject& song) {
        if (!m_likeService) {
            LOG_WARN("[PlaylistDetail]" << "likeRequested but LikeService is null");
            SCToastWidget::warning(QString::fromUtf8("收藏服务未就绪"));
            return;
        }
        qint64 musicId = song["musicId"].toVariant().toLongLong();
        if (musicId <= 0) {
            LOG_WARN("[PlaylistDetail]" << "likeRequested but musicId invalid");
            return;
        }
        bool currentLiked = m_likeService->isLiked(musicId);
        bool targetLiked = !currentLiked;
        m_likeService->toggleLike(musicId, targetLiked);
        // ★ 同步预热 checkLike（若缓存未命中，后端会异步返回真实状态）
        //   这里不阻塞，依赖 toggleLike 内部的乐观更新
    });

    // ===== Phase 3：添加到指定歌单（子菜单选项触发） =====
    connect(m_contextMenu, &SongContextMenu::addToSpecificPlaylistRequested,
            this, [this](const QJsonObject& song, qint64 playlistId) {
        if (!m_playlistService) {
            SCToastWidget::warning(QString::fromUtf8("歌单服务未就绪"));
            return;
        }
        qint64 musicId = song["musicId"].toVariant().toLongLong();
        if (playlistId <= 0 || musicId <= 0) {
            LOG_WARN("[PlaylistDetail]" << "addToSpecificPlaylistRequested invalid ids:"
                     << " playlistId=" << playlistId << " musicId=" << musicId);
            return;
        }
        m_playlistService->addToPlaylist(playlistId, musicId);
    });

    // ===== Phase 3：新建歌单并添加当前曲 =====
    // ★ 设计：QInputDialog 在本 Widget 弹出（而非菜单内），避免菜单持有对话框引用
    //   输入校验：trim 后非空；最长 50 字符（后端字段约束）
    connect(m_contextMenu, &SongContextMenu::createPlaylistRequested, this, [this](const QJsonObject& song) {
        if (!m_playlistService) {
            SCToastWidget::warning(QString::fromUtf8("歌单服务未就绪"));
            return;
        }
        qint64 musicId = song["musicId"].toVariant().toLongLong();
        if (musicId <= 0) {
            LOG_WARN("[PlaylistDetail]" << "createPlaylistRequested but musicId invalid");
            return;
        }
        bool ok = false;
        QString name = QInputDialog::getText(
            this,
            QString::fromUtf8("新建歌单"),
            QString::fromUtf8("歌单名称:"),
            QLineEdit::Normal,
            QString(),
            &ok);
        if (!ok) return;  // 用户取消
        name = name.trimmed();
        if (name.isEmpty()) {
            SCToastWidget::warning(QString::fromUtf8("歌单名称不能为空"));
            return;
        }
        if (name.size() > 50) {
            SCToastWidget::warning(QString::fromUtf8("歌单名称过长（最多 50 字符）"));
            return;
        }
        m_playlistService->createAndAddToPlaylist(name, musicId);
    });

    // ===== Phase 4：从歌单移除（调用 PlaylistService::removeFromPlaylist） =====
    // ★ 设计：仅发出请求，UI 同步移除在 onRemoveFromPlaylistResult 中执行（后端确认成功后）
    //   避免"乐观删除 + 失败回滚"的视觉抖动 —— 从歌单移除是低频操作，可接受短暂等待
    connect(m_contextMenu, &SongContextMenu::removeFromPlaylistRequested, this, [this](const QJsonObject& song) {
        if (!m_playlistService) {
            SCToastWidget::warning(QString::fromUtf8("歌单服务未就绪"));
            return;
        }
        if (m_currentPlaylistId <= 0) {
            LOG_WARN("[PlaylistDetail]" << "removeFromPlaylistRequested but m_currentPlaylistId invalid");
            SCToastWidget::warning(QString::fromUtf8("当前不在歌单上下文"));
            return;
        }
        qint64 musicId = song["musicId"].toVariant().toLongLong();
        if (musicId <= 0) {
            LOG_WARN("[PlaylistDetail]" << "removeFromPlaylistRequested but musicId invalid");
            return;
        }
        m_playlistService->removeFromPlaylist(m_currentPlaylistId, musicId);
    });
}

void PlaylistDetailWidget::onContextMenuRequested(const QPoint& pos)
{
    if (!m_list || !m_model) return;

    // pos 是相对于 m_list viewport 的坐标；空位置（表头/分隔符间隙）不弹菜单
    QModelIndex index = m_list->indexAt(pos);
    if (!index.isValid()) return;

    QJsonObject song = m_model->trackAt(index.row());
    if (song.isEmpty()) return;

    ensureContextMenu();
    if (!m_contextMenu) return;

    // ★ Phase 3：从 LikeService 同步读取缓存，决定菜单文案
    //   若缓存未命中（首次），isLiked 返回 false，菜单显示"收藏"
    //   同时异步触发 checkLike 预热缓存（下次右键时为真实状态）
    qint64 musicId = song["musicId"].toVariant().toLongLong();
    bool liked = false;
    if (m_likeService && musicId > 0) {
        liked = m_likeService->isLiked(musicId);
        // 异步预热（命中缓存时内部直接返回，不产生网络请求）
        m_likeService->checkLike(musicId);
    }

    // ★ Phase 3：歌单列表懒加载
    //   缓存为空时触发 loadPlaylists（本次菜单显示"加载中..."，下次右键使用缓存）
    if (m_playlistService && m_playlistsCache.isEmpty() && !m_playlistsLoading) {
        m_playlistsLoading = true;
        m_playlistService->loadPlaylists();
    }
    QVector<SongContextMenu::PlaylistInfo> playlistInfos = toPlaylistInfos(m_playlistsCache);

    // 歌单详情上下文：显示"从当前歌单移除"
    m_contextMenu->execForSong(song, /*inPlaylistContext=*/true,
                               m_list->viewport()->mapToGlobal(pos),
                               liked, playlistInfos);
}

// ============================================================
// Phase 3：Service 信号反馈槽
// ============================================================

void PlaylistDetailWidget::onPlaylistsLoaded(const QJsonArray& playlists)
{
    m_playlistsCache = playlists;
    m_playlistsLoading = false;
    LOG_INFO("[PlaylistDetail]" << "playlists cached, count=" << playlists.size());
}

void PlaylistDetailWidget::onLikeChanged(qint64 musicId, bool liked)
{
    Q_UNUSED(musicId);
    // ★ 统一 Toast 反馈（对齐 SCToastWidget::success 的语义：成功类反馈）
    SCToastWidget::success(liked ? QString::fromUtf8("已收藏") : QString::fromUtf8("已取消收藏"));
}

void PlaylistDetailWidget::onLikeOperationFailed(const QString& error)
{
    // ★ Toast severity 与 onAddToPlaylistResult/onCreateAndAddToPlaylistResult 保持一致：
    //   均为"可恢复的操作失败"（Service 已回滚乐观更新），用 warning 而非 error
    SCToastWidget::warning(error.isEmpty() ? QString::fromUtf8("收藏操作失败") : error);
}

void PlaylistDetailWidget::onAddToPlaylistResult(bool success, qint64 playlistId,
                                                 qint64 musicId, const QString& error)
{
    Q_UNUSED(playlistId);
    Q_UNUSED(musicId);
    if (success) {
        SCToastWidget::success(QString::fromUtf8("已添加到歌单"));
    } else {
        SCToastWidget::warning(error.isEmpty() ? QString::fromUtf8("添加到歌单失败") : error);
    }
}

void PlaylistDetailWidget::onCreateAndAddToPlaylistResult(bool success, qint64 playlistId,
                                                          const QString& name, const QString& error)
{
    Q_UNUSED(playlistId);
    Q_UNUSED(name);
    if (success) {
        SCToastWidget::success(QString::fromUtf8("已新建歌单并添加"));
        // ★ 创建成功后刷新缓存（新歌单可被下次"添加到歌单"使用）
        if (m_playlistService) {
            m_playlistsLoading = true;
            m_playlistService->loadPlaylists();
        }
    } else {
        SCToastWidget::warning(error.isEmpty() ? QString::fromUtf8("新建歌单失败") : error);
    }
}

// ============================================================
// Phase 4：从歌单移除结果反馈
// ============================================================

void PlaylistDetailWidget::onRemoveFromPlaylistResult(bool success, qint64 playlistId,
                                                      qint64 musicId, const QString& error)
{
    if (!success) {
        SCToastWidget::warning(error.isEmpty() ? QString::fromUtf8("从歌单移除失败") : error);
        return;
    }

    SCToastWidget::success(QString::fromUtf8("已从歌单移除"));

    // ★ 仅当移除操作针对的是当前正在显示的歌单时，才同步本地模型
    //   避免别处发起的移除操作误删当前视图（Service 是全局单例，信号广播给所有监听者）
    if (playlistId != m_currentPlaylistId) {
        LOG_INFO("[PlaylistDetail]" << "removeFromPlaylistResult for other playlistId="
                 << playlistId << " (current=" << m_currentPlaylistId << "), skip local model sync");
        return;
    }

    // 同步本地模型：按 musicId 移除（遵循 QAIM 契约 beginRemoveRows/endRemoveRows）
    if (m_model && musicId > 0) {
        bool removed = m_model->removeByMusicId(musicId);
        if (removed) {
            LOG_INFO("[PlaylistDetail]" << "local model synced after remove, musicId=" << musicId);
            // ★ D-003 修复：使用 QJsonObject::value() 而非 operator[] 读取 tracks。
            //   非常量 operator[] 会触发 COW detach（m_playlistData 在非常量方法中），
            //   value() 是 const 方法，不触发 detach。
            //   后续的 m_playlistData["tracks"] = tracks 是合法写操作，detach 不可避免。
            QJsonArray tracks = m_playlistData.value("tracks").toArray();
            for (int i = 0; i < tracks.size(); ++i) {
                qint64 mid = tracks[i].toObject()["musicId"].toVariant().toLongLong();
                if (mid == musicId) {
                    tracks.removeAt(i);
                    m_playlistData["tracks"] = tracks;
                    break;
                }
            }
        } else {
            LOG_WARN("[PlaylistDetail]" << "removeByMusicId not found in model, musicId=" << musicId
                     << " (可能已被其他路径移除，或数据不一致)");
        }
    }
}

void PlaylistDetailWidget::onScrollChanged()
{
    m_scrollDebounceTimer->start();
}

void PlaylistDetailWidget::onScrollSettled()
{
    if (!m_list || !m_model) return;

    QRect viewRect = m_list->viewport()->rect();
    QModelIndex topIndex = m_list->indexAt(viewRect.topLeft());
    QModelIndex bottomIndex = m_list->indexAt(viewRect.bottomRight());

    if (!topIndex.isValid()) return;

    int firstVisible = topIndex.row();
    int lastVisible = bottomIndex.isValid() ? bottomIndex.row() : firstVisible;

    for (int i = firstVisible; i <= lastVisible; ++i) {
        QModelIndex index = m_model->index(i, 0);
        if (!index.isValid()) continue;

        QString coverUrl = index.data(Qt::UserRole + 3).toString();
        if (!coverUrl.isEmpty()) {
            QMetaObject::invokeMethod(m_delegate, "onCoverLoadRequested",
                                      Qt::QueuedConnection,
                                      Q_ARG(QModelIndex, index));
        }
    }
}
