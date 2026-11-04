#pragma once

#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QJsonObject>
#include <QJsonArray>

class NetworkService;
class LocalCache;
class ImageLoader;
struct NetResponse;

/**
 * @brief 播放历史页面组件
 *
 * 负责展示用户的播放历史列表，支持从本地缓存和网络加载历史数据。
 * 当本地缓存的播放历史更新时，会自动刷新列表。
 *
 * @note 数据来源：LocalCache（优先）→ NetworkService（同步）
 * @note 双击列表项触发 playRequested 信号，传递完整的歌曲 JSON 对象
 */
class HistoryWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(HistoryWidget)

public:
    /**
     * @brief 构造播放历史页面
     * @param net 网络服务（用于同步远程历史）
     * @param localCache 本地缓存（用于读取和监听历史更新）
     * @param imageLoader 图片加载器（用于加载歌曲封面）
     * @param parent 父窗口
     */
    explicit HistoryWidget(NetworkService* net, LocalCache* localCache,
                           ImageLoader* imageLoader, QWidget* parent = nullptr);

    /**
     * @brief 加载播放历史
     *
     * 先从本地缓存读取历史，然后异步请求网络同步最新数据。
     */
    void loadHistory();

signals:
    /**
     * @brief 请求播放指定歌曲
     * @param song 歌曲 JSON 对象（包含 cover、name、artist、musicId 等字段）
     */
    void playRequested(const QJsonObject& song);

private slots:
    /**
     * @brief 本地缓存历史更新回调
     *
     * 当 PlayerController 保存新的播放历史时触发，自动刷新列表。
     */
    void onHistoryUpdated();

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /**
     * @brief 网络响应回调
     * @param reqId 请求 ID
     * @param resp 网络响应数据
     */
    void onNetResponse(quint64 reqId, const NetResponse& resp);

    NetworkService* m_net = nullptr;       ///< 网络服务
    LocalCache* m_localCache = nullptr;    ///< 本地缓存
    ImageLoader* m_imageLoader = nullptr;  ///< 图片加载器
    QLabel* m_title = nullptr;             ///< 页面标题
    QListWidget* m_list = nullptr;         ///< 历史列表
    QJsonArray m_data;                     ///< 历史数据缓存

    quint64 m_historyReqId = 0;            ///< 网络请求 ID
};
