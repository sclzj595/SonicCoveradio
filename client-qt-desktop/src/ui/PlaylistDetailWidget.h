/**
 * @file PlaylistDetailWidget.h
 * @brief 歌单详情页
 *
 * Phase 3 接入：
 *  - 收藏切换（LikeService::toggleLike）+ Toast 反馈（likeChanged/operationFailed）
 *  - 添加到歌单（PlaylistService::addToPlaylist）+ 新建歌单（createAndAddToPlaylist）
 *  - 歌单列表缓存（playlistsLoaded 信号 → m_playlistsCache，避免每次右键重新请求）
 *
 * 设计原则：
 *  - 菜单为纯 View 层，所有领域状态由本类读取/转换后传入菜单
 *  - LikeService 缓存（isLiked）作为同步读取源，避免菜单弹出时阻塞
 *  - 歌单列表采用"懒加载 + 缓存"：首次右键时若缓存为空触发 loadPlaylists，下次右键使用缓存
 *  - 滚动懒加载：使用 100ms debounce 定时器，滚动停止后只加载可见区域封面
 *
 * 设计模式：
 *  - MVC Pattern：QListView（View）+ PlaylistModel（Model）+ PlaylistDelegate（Delegate）
 *  - Observer Pattern：监听多个 Service 的信号
 *  - Lazy Initialization：SongContextMenu 首次右键时创建
 */

#pragma once

#include <QWidget>
#include <QJsonArray>
#include <QJsonObject>
#include <QListView>
#include <QPushButton>
#include <QLabel>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <QSet>

class NetworkService;
class ImageLoader;
class PlaylistModel;
class PlaylistDelegate;
class PlayerController;
class PlaylistService;
class LikeService;
class SongContextMenu;
class ThemeManager;
struct NetResponse;

/**
 * @class PlaylistDetailWidget
 * @brief 歌单详情页
 *
 * 展示歌单详情和歌曲列表，提供以下功能：
 * - 歌单信息展示（标题、描述）
 * - 歌曲列表（带封面、名称、艺术家、时长）
 * - 双击播放歌曲（自动清除选中状态）
 * - 右键菜单（收藏、添加到歌单、从歌单移除）
 * - 歌单同步（从服务端获取最新歌曲列表）
 * - 滚动懒加载封面（100ms debounce）
 * - 拖拽排序（本地排序 + 服务端同步）
 */
class PlaylistDetailWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistDetailWidget)

public:
    /**
     * @brief 构造歌单详情页（D-3-A：显式依赖注入）
     * @param net 网络服务（用于歌单详情/同步轮询）
     * @param imageLoader 图片加载器（用于封面加载）
     * @param controller 播放控制器（提供 insertNext/appendToQueue）
     * @param playlistService 歌单服务（Phase 4 用于"添加/移除歌曲"）
     * @param likeService 收藏服务（Phase 3 用于收藏切换）
     * @param themeManager 主题管理器（D-4-B：SongContextMenu 的 QSS 注入）
     * @param parent 父窗口
     */
    explicit PlaylistDetailWidget(NetworkService* net, ImageLoader* imageLoader,
                                  PlayerController* controller,
                                  PlaylistService* playlistService,
                                  LikeService* likeService,
                                  ThemeManager* themeManager,
                                  QWidget* parent = nullptr);

    /** @brief 析构函数 */
    ~PlaylistDetailWidget() override;

    /**
     * @brief 加载歌单详情
     * @param playlistId 歌单 ID
     */
    void loadPlaylist(qint64 playlistId);

signals:
    /** @brief 返回按钮点击信号 */
    void backRequested();

    /**
     * @brief 播放单首歌曲请求
     * @param song 歌曲 JSON
     */
    void playRequested(const QJsonObject& song);

    /**
     * @brief 播放歌单请求
     * @param tracks 歌曲列表
     * @param startIndex 起始索引
     */
    void playPlaylistRequested(const QJsonArray& tracks, int startIndex);

protected:
    /**
     * @brief 隐藏事件处理（取消网络请求、清理资源）
     * @param event 隐藏事件
     */
    void hideEvent(QHideEvent* event) override;

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /**
     * @brief 网络响应处理
     * @param reqId 请求 ID
     * @param resp 网络响应
     */
    void onNetResponse(quint64 reqId, const NetResponse& resp);

    /**
     * @brief 列表双击处理（播放歌曲 + 清除选中状态）
     * @param index 模型索引
     */
    void onListDoubleClicked(const QModelIndex& index);

    /** @brief 拖拽排序处理 */
    void onDragReorder();

    /** @brief 执行同步操作 */
    void doResync();

    /**
     * @brief 轮询同步进度
     * @param attempt 重试次数
     */
    void pollSyncProgress(int attempt);

    /**
     * @brief 歌曲切换处理（更新播放状态高亮）
     * @param song 当前播放歌曲
     */
    void onSongChanged(const QJsonObject& song);

    /**
     * @brief 右键菜单请求槽（customContextMenuRequested 信号接收）
     * @param pos 鼠标位置
     */
    void onContextMenuRequested(const QPoint& pos);

    /**
     * @brief 延迟构建 SongContextMenu（首次右键时创建，避免启动开销）
     */
    void ensureContextMenu();

    /**
     * @brief 缓存 PlaylistService 加载的歌单列表（用于右键菜单"添加到歌单"子菜单）
     * @param playlists 歌单列表
     */
    void onPlaylistsLoaded(const QJsonArray& playlists);

    /**
     * @brief 收藏切换成功 → Toast 反馈（D-2-C 风格的统一反馈通道）
     * @param musicId 歌曲 ID
     * @param liked 是否已收藏
     */
    void onLikeChanged(qint64 musicId, bool liked);

    /**
     * @brief 收藏操作失败 → Toast 错误反馈
     * @param error 错误信息
     */
    void onLikeOperationFailed(const QString& error);

    /**
     * @brief 添加歌曲到歌单结果 → Toast 反馈
     * @param success 是否成功
     * @param playlistId 目标歌单 ID
     * @param musicId 歌曲 ID
     * @param error 错误信息
     */
    void onAddToPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error);

    /**
     * @brief 新建歌单并添加歌曲结果 → Toast 反馈
     * @param success 是否成功
     * @param playlistId 新歌单 ID
     * @param name 歌单名称
     * @param error 错误信息
     */
    void onCreateAndAddToPlaylistResult(bool success, qint64 playlistId, const QString& name, const QString& error);

    /**
     * @brief Phase 4：从歌单移除结果 → Toast 反馈 + 本地模型同步移除
     * @note 仅当 playlistId == m_currentPlaylistId 时同步本地模型（避免跨歌单误删）
     * @param success 是否成功
     * @param playlistId 歌单 ID
     * @param musicId 歌曲 ID
     * @param error 错误信息
     */
    void onRemoveFromPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error);

    /** @brief 滚动变化处理（重置 debounce 定时器） */
    void onScrollChanged();

    /** @brief 滚动停止处理（加载可见区域封面） */
    void onScrollSettled();

    NetworkService* m_net = nullptr;              ///< 网络服务
    ImageLoader* m_imageLoader = nullptr;         ///< 图片加载器
    PlayerController* m_controller = nullptr;     ///< 播放控制器
    PlaylistService* m_playlistService = nullptr; ///< 歌单服务（Phase 4 用于添加/移除歌曲）
    LikeService* m_likeService = nullptr;         ///< 收藏服务（Phase 3 用于收藏切换）
    ThemeManager* m_themeManager = nullptr;       ///< 主题管理器（SongContextMenu QSS 注入）

    QPushButton* m_backBtn = nullptr;     ///< 返回按钮
    QPushButton* m_playAllBtn = nullptr;  ///< 全部播放按钮
    QPushButton* m_syncBtn = nullptr;     ///< 同步按钮
    QPushButton* m_refreshBtn = nullptr;  ///< 刷新按钮

    QLabel* m_title = nullptr;         ///< 歌单标题
    QLabel* m_desc = nullptr;          ///< 歌单描述
    QLabel* m_syncLabel = nullptr;     ///< 同步状态标签

    QListView* m_list = nullptr;               ///< 歌曲列表视图
    PlaylistModel* m_model = nullptr;          ///< 歌曲数据模型
    PlaylistDelegate* m_delegate = nullptr;    ///< 列表项委托

    QPointer<SongContextMenu> m_contextMenu;   ///< 右键菜单（QPointer 防悬空）

    QJsonArray m_playlistsCache;      ///< 歌单列表缓存（用于右键菜单"添加到歌单"子菜单）
    bool m_playlistsLoading = false;  ///< 标记是否已发出 loadPlaylists 请求

    QJsonObject m_playlistData;       ///< 歌单详情数据

    qint64 m_currentPlaylistId = 0;   ///< 当前歌单 ID

    quint64 m_detailReqId = 0;        ///< 歌单详情请求 ID
    quint64 m_syncReqId = 0;          ///< 同步请求 ID
    quint64 m_reorderReqId = 0;       ///< 排序请求 ID
    quint64 m_syncPollReqId = 0;      ///< 同步轮询请求 ID

    int m_syncPollRetry = 0;          ///< 同步轮询重试次数
    bool m_reorderPending = false;    ///< 排序是否待处理

    QString m_lastPlayedTrackId;      ///< 上一首播放的 trackId（用于局部 repaint）

    QTimer* m_scrollDebounceTimer = nullptr;  ///< 滚动防抖定时器
    QSet<int> m_pendingCoverIndices;          ///< 待加载封面的索引集合
    static constexpr int kScrollDebounceMs = 100;  ///< 滚动防抖间隔（毫秒）
};