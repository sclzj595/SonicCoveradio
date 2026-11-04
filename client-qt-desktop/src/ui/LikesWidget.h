#pragma once

#include <QWidget>
#include <QListWidget>
#include <QLabel>
#include <QJsonObject>
#include <QJsonArray>

class ImageLoader;
class LikeService;

/**
 * @brief 喜欢/收藏歌曲页面组件
 *
 * D-6-A 重构（Phase 3）：不再直接调用 NetworkService，改为通过 LikeService Facade 取数。
 *  - loadLikes() → LikeService::loadLikes()
 *  - 监听 LikeService::likesLoaded 信号异步填充列表
 *  - 监听 LikeService::likeChanged 信号实时移除取消收藏的曲目（liked=false）
 *
 * 设计原则对齐：
 *  - "RedisSearch、MinIO、第三方接口必须通过 Facade 封装，禁止散落在业务 Service 中"
 *  - "一个 Service 不允许承载多领域逻辑" —— 收藏领域统一由 LikeService 承载
 *
 * 信号流：
 *   LikeService::likesLoaded(QJsonArray) → onLikesLoaded → buildTrackRows 填充 UI
 *   LikeService::likeChanged(musicId, false) → onLikeChanged → 从 m_data 与 m_list 移除
 *
 * @note 取消收藏时自动移除列表项；新收藏的曲目不自动追加（信息不全且非当前页关注点），
 *       用户可点击"刷新"或重新进入页面加载最新列表
 */
class LikesWidget : public QWidget
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LikesWidget)

public:
    /**
     * @brief 构造喜欢页面（D-6-A：LikeService 依赖注入）
     * @param imageLoader 图片加载器（用于加载歌曲封面）
     * @param likeService 收藏服务 Facade（取代直接 NetworkService 调用）
     * @param parent 父窗口
     */
    explicit LikesWidget(ImageLoader* imageLoader, LikeService* likeService, QWidget* parent = nullptr);

    /**
     * @brief 加载收藏列表
     *
     * 委托给 LikeService::loadLikes()，结果通过 likesLoaded 信号异步返回。
     */
    void loadLikes();

signals:
    /**
     * @brief 请求播放指定歌曲
     * @param song 歌曲 JSON 对象（包含 cover、name、artist、musicId 等字段）
     */
    void playRequested(const QJsonObject& song);

private:
    /** @brief 初始化 UI 布局 */
    void setupUi();

    /** @brief 收藏列表加载完成回调（替换原 onNetResponse） */
    void onLikesLoaded(const QJsonArray& songs);

    /** @brief 收藏状态变化回调（liked=false 时移除列表项） */
    void onLikeChanged(qint64 musicId, bool liked);

    ImageLoader* m_imageLoader = nullptr;  ///< 图片加载器
    LikeService* m_likeService = nullptr;  ///< 收藏服务 Facade

    QLabel* m_title = nullptr;             ///< 标题标签
    QListWidget* m_list = nullptr;         ///< 收藏列表
    QJsonArray m_data;                     ///< 收藏数据缓存
};
