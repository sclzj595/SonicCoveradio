#pragma once

#include <QWidget>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>
#include <QListWidget>
#include <QTimer>
#include <QLabel>

class SearchService;
class ImageLoader;
struct NetResponse;
class SCSearchBar;
class NetworkService;

/**
 * @brief 搜索页面组件
 *
 * 支持关键词搜索，展示搜索结果列表。
 * 搜索结果包含：歌曲、歌单等类型。
 *
 * @note 数据来源：SearchService（本地缓存 + 网络搜索）
 */
class SearchWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SearchWidget)

public:
    /**
     * @brief 构造搜索页面（兼容旧接口）
     * @param net 网络服务
     * @param imageLoader 图片加载器（用于加载封面）
     * @param parent 父窗口
     */
    explicit SearchWidget(NetworkService* net, ImageLoader* imageLoader, QWidget* parent = nullptr);

    /**
     * @brief 构造搜索页面
     * @param service 搜索服务（用于执行搜索）
     * @param imageLoader 图片加载器（用于加载封面）
     * @param parent 父窗口
     */
    explicit SearchWidget(SearchService* service, ImageLoader* imageLoader, QWidget* parent = nullptr);

    /**
     * @brief 执行搜索
     * @param keyword 搜索关键词
     */
    void search(const QString& keyword);

signals:
    /**
     * @brief 请求播放指定歌曲
     * @param song 歌曲 JSON 对象
     */
    void playRequested(const QJsonObject& song);

    /**
     * @brief 请求播放搜索结果列表
     * @param tracks 歌曲列表
     * @param startIndex 起始播放索引
     */
    void playPlaylistRequested(const QJsonArray& tracks, int startIndex);

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /** @brief 设置信号连接 */
    void setupConnections();

    /** @brief 执行搜索 */
    void doSearch();

    /**
     * @brief 创建曲目行组件
     * @param song 歌曲 JSON 对象
     * @param index 行索引
     * @return 曲目行 Widget
     */
    QWidget* createTrackRow(const QJsonObject& song, int index);

    /** @brief 填充搜索结果列表 */
    void populateList(const QJsonArray& results);

    /** @brief 显示热搜面板 */
    void showHotPanel();

    /** @brief 填充热搜面板 */
    void populateHotPanel(const QJsonArray& items);

    /** @brief 显示历史面板 */
    void showHistoryPanel();

    /**
     * @brief 隐藏历史面板
     */
    void hideHistoryPanel();

    /** @brief 搜索历史就绪回调 */
    void onHistoryReady(const QStringList& history);

    /** @brief 搜索历史清空回调 */
    void onHistoryCleared();

    /** @brief 更新状态栏 */
    void updateStatusBar(const QString& source, int count);

    /** @brief 格式化来源标签 */
    QString formatSourceLabel(const QString& source) const;

    SearchService* m_service = nullptr;    ///< 搜索服务
    ImageLoader* m_imageLoader = nullptr;  ///< 图片加载器
    SCSearchBar* m_searchBar = nullptr;    ///< 搜索栏

    QWidget* m_historyPanel = nullptr;     ///< 搜索历史面板
    QWidget* m_hotPanel = nullptr;         ///< 热搜面板
    QWidget* m_emptyState = nullptr;       ///< 空状态面板
    QLabel* m_statusLabel = nullptr;       ///< 状态栏标签
    QListWidget* m_list = nullptr;         ///< 搜索结果列表

    QJsonArray m_results;                  ///< 搜索结果
    bool m_hasLocalResults = false;        ///< 是否有本地搜索结果
    bool m_waitingForRemote = false;       ///< 是否等待远程结果
    QString m_pendingKeyword;              ///< 待处理关键词

    QTimer* m_debounceTimer = nullptr;     ///< 防抖计时器
};
