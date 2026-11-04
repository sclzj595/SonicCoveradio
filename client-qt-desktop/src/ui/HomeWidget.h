#pragma once

#include <QWidget>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>
#include <QList>
#include <QTimer>
#include <memory>

#include "widgets/SCGlassWidget.h"
#include "widgets/cards/SCSongCard.h"
#include "widgets/cards/SCPlaylistCard.h"
#include "widgets/cards/SCQuickCard.h"

class NetworkService;
class ThemeManager;
class ImageLoader;
struct NetResponse;
class UIPerfMonitor;

/**
 * @brief 首页组件
 *
 * 展示推荐内容，包括：每日推荐、新歌推荐、歌单推荐、播放历史。
 * 采用卡片池模式复用组件，避免频繁创建和销毁。
 *
 * @note 数据来源：NetworkService /api/recommend/home 接口
 * @note 使用卡片池优化性能：SCSongCard、SCPlaylistCard、SCQuickCard
 */
class HomeWidget : public SCGlassWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HomeWidget)

public:
    /**
     * @brief 构造首页
     * @param net 网络服务（用于获取推荐数据）
     * @param themeManager 主题管理器（用于主题切换）
     * @param imageLoader 图片加载器（用于加载封面）
     * @param parent 父窗口
     */
    explicit HomeWidget(NetworkService* net, ThemeManager* themeManager,
                        ImageLoader* imageLoader, QWidget* parent = nullptr);

    /**
     * @brief 刷新首页数据
     *
     * 重新请求网络获取最新推荐数据，并刷新所有卡片。
     */
    void refresh();

    /**
     * @brief 设置欢迎语
     * @param nickname 用户昵称
     */
    void setGreeting(const QString& nickname);

signals:
    /**
     * @brief 请求播放指定歌曲
     * @param song 歌曲 JSON 对象
     */
    void playRequested(const QJsonObject& song);

    /**
     * @brief 请求整单播放歌单
     * @param playlistId 歌单 ID
     */
    void playlistContentPlayRequested(int playlistId);

    /**
     * @brief 请求播放歌曲列表
     * @param tracks 歌曲列表
     * @param startIndex 起始播放索引
     */
    void playPlaylistRequested(const QJsonArray& tracks, int startIndex);

    /**
     * @brief 请求导航到指定页面
     * @param pageIndex 页面索引
     */
    void navigateTo(int pageIndex);

    /**
     * @brief 请求搜索
     * @param keyword 搜索关键词
     */
    void searchRequested(const QString& keyword);

    /**
     * @brief 歌单卡片点击
     * @param playlistId 歌单 ID
     */
    void playlistClicked(int playlistId);

    /**
     * @brief 数据加载完成（用于 StartupCoordinator 门控）
     */
    void dataReady();

    /**
     * @brief 请求收藏歌曲
     */
    void likeRequested(const QJsonObject& song);

    /**
     * @brief 请求添加歌曲到歌单
     */
    void addToPlaylistRequested(const QJsonObject& song);

    /**
     * @brief 请求查看专辑
     */
    void viewAlbumRequested(const QJsonObject& song);

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /** @brief 初始化 Hero 区域 */
    void setupHeroSection();

    /** @brief 初始化快捷入口卡片 */
    void setupQuickCards();

    /** @brief 初始化内容区域 */
    void setupContentSections();

    /**
     * @brief 网络响应回调
     * @param reqId 请求 ID
     * @param resp 网络响应数据
     */
    void onNetResponse(quint64 reqId, const NetResponse& resp);

    /**
     * @brief 加载数据
     */
    void loadData();

    /**
     * @brief 刷新最近播放
     * @param songs 歌曲列表
     */
    void refreshRecent(const QJsonArray& songs);

    /**
     * @brief 刷新推荐歌单
     * @param playlists 歌单列表
     */
    void refreshPlaylists(const QJsonArray& playlists);

    /**
     * @brief 刷新每日推荐歌曲
     * @param songs 歌曲列表
     */
    void refreshDailySongs(const QJsonArray& songs);

    /**
     * @brief 刷新新歌推荐
     * @param songs 歌曲列表
     */
    void refreshNewSongs(const QJsonArray& songs);

    /**
     * @brief 刷新排行榜
     * @param rankings 排行榜数据
     */
    void refreshRankings(const QJsonArray& rankings);

    /**
     * @brief 刷新歌曲行
     * @param pool 卡片池
     * @param listLayout 列表布局
     * @param storage 数据存储
     * @param songs 歌曲数据
     * @param emptyMsg 空状态消息
     */
    void refreshSongRow(QList<SCSongCard*>& pool, QVBoxLayout* listLayout,
                        QJsonArray& storage, const QJsonArray& songs,
                        const QString& emptyMsg);

    /**
     * @brief 合并本地和网易云歌单
     */
    void tryMergePlaylists();

    /** @brief 显示加载状态 */
    void showLoading();

    /** @brief 检查加载是否完成 */
    void checkLoadingDone();

    /** @brief 显示空状态提示 */
    void showEmptyHint(QVBoxLayout* listLayout, const QString& msg);

    /**
     * @brief 事件过滤器（处理卡片点击）
     * @param obj 事件对象
     * @param ev 事件
     * @return 是否处理
     */
    bool eventFilter(QObject* obj, QEvent* ev) override;

    /**
     * @brief 显示事件
     * @param e 事件
     */
    void showEvent(QShowEvent* e) override;

    /**
     * @brief 绘制事件
     * @param e 事件
     */
    void paintEvent(QPaintEvent* e) override;

    /**
     * @brief 事件处理
     * @param e 事件
     * @return 是否处理
     */
    bool event(QEvent* e) override;

    /**
     * @brief 检测并加载可见区域的图片（懒加载）
     */
    void loadVisibleImages();

    /// ★ v3: debounce 版 loadVisibleImages（合并短时间多次调用为一次执行）
    /// 滚动时频繁触发只会在事件循环空闲时执行一次
    void scheduleLoadVisibleImages();

    /**
     * @brief 检查卡片是否在可见区域内
     */
    bool isCardVisible(QWidget* card) const;

    /**
     * @brief 连接歌曲卡片的右键菜单信号
     */
    void connectSongCardSignals(SCSongCard* card);

    /**
     * @brief 连接歌单卡片的右键菜单信号
     */
    void connectPlaylistCardSignals(SCPlaylistCard* card);

private:
    /** @brief 卡片池大小常量 */
    static constexpr int kQuickPoolSize = 4;
    static constexpr int kRecentPoolSize = 6;
    static constexpr int kPlaylistPoolSize = 8;
    static constexpr int kDailyPoolSize = 6;
    static constexpr int kNewSongPoolSize = 6;
    static constexpr int kRankingPoolSize = 6;

    NetworkService* m_net = nullptr;         ///< 网络服务
    ThemeManager* m_themeManager = nullptr;  ///< 主题管理器
    ImageLoader* m_imageLoader = nullptr;    ///< 图片加载器

    QScrollArea* m_scroll = nullptr;         ///< 滚动区域
    QTimer* m_lazyLoadTimer = nullptr;       ///< 懒加载节流定时器
    SCGlassWidget* m_content = nullptr;      ///< 内容容器
    QVBoxLayout* m_root = nullptr;           ///< 根布局

    QLabel* m_greeting = nullptr;            ///< 欢迎语标签

    QVBoxLayout* m_recentList = nullptr;     ///< 最近播放列表布局
    QGridLayout* m_playlistGrid = nullptr;   ///< 歌单网格布局
    QVBoxLayout* m_dailySongList = nullptr;  ///< 每日推荐列表布局
    QVBoxLayout* m_newSongList = nullptr;    ///< 新歌推荐列表布局
    QVBoxLayout* m_rankingList = nullptr;    ///< 排行榜列表布局

    QLabel* m_recentEmptyHint = nullptr;     ///< 最近播放空状态提示
    QLabel* m_playlistEmptyHint = nullptr;   ///< 歌单空状态提示
    QLabel* m_dailyEmptyHint = nullptr;      ///< 每日推荐空状态提示
    QLabel* m_newSongEmptyHint = nullptr;    ///< 新歌推荐空状态提示
    QLabel* m_rankingEmptyHint = nullptr;    ///< 排行榜空状态提示

    QJsonArray m_dailySongsFull;             ///< 每日推荐完整列表
    QJsonArray m_newSongsFull;               ///< 新歌推荐完整列表
    QJsonArray m_recentSongsFull;            ///< 最近播放完整列表
    QJsonArray m_localPlaylists;             ///< 本地歌单
    QJsonArray m_neteasePlaylists;           ///< 网易云歌单

    QVector<SCSongCard*> m_dailyCards;       ///< 每日推荐卡片池
    QVector<SCSongCard*> m_newSongCards;     ///< 新歌推荐卡片池
    QVector<SCSongCard*> m_rankingCards;     ///< 排行榜卡片池
    QVector<SCSongCard*> m_recentCards;      ///< 最近播放卡片池
    QVector<SCPlaylistCard*> m_playlistCards; ///< 歌单卡片池
    QVector<SCQuickCard*> m_quickCards;      ///< 快捷入口卡片池

    quint64 m_recentReqId = 0;               ///< 最近播放请求 ID
    quint64 m_playlistReqId = 0;             ///< 歌单请求 ID
    quint64 m_recommendReqId = 0;            ///< 推荐请求 ID

    bool m_loading = false;                  ///< 是否正在加载
    bool m_firstShow = true;                 ///< 是否首次显示

    /// ★ v3: loadVisibleImages debounce 标志
    /// 滚动事件高频触发时，只投递一次 QueuedConnection，合并执行
    bool m_loadVisiblePending = false;

    std::unique_ptr<UIPerfMonitor> m_perf;   ///< UI 性能监视器
};
