#pragma once

#include <QMenu>
#include <QJsonObject>
#include <QPointer>
#include <QVector>
#include <QString>

/**
 * @brief 歌曲右键菜单（可复用组件）
 *
 * 对齐对账文档 D-3-A（PlaylistDetailWidget 显式依赖注入）+ D-4-B（QSS 由 ThemeManager 全局注入）。
 *
 * 设计原则：
 *  - 单一职责：仅负责菜单的显示与动作触发，业务逻辑通过信号通知外部
 *  - 解耦：不持有 PlayerController/LikeService/PlaylistService，避免 God Object 倾向
 *  - 可复用：PlaylistDetailWidget / SearchWidget / HistoryWidget 均可使用（Phase 9 推广）
 *  - 状态外置：like 状态与可用歌单列表由外部传入快照，菜单不持有领域缓存
 *
 * D-4-B QSS 注入机制：
 *  - 菜单 objectName = "songContextMenu"
 *  - QSS 定义在 res/theme/theme-dark.qss 和 theme-light.qss 的 QMenu#songContextMenu 段
 *  - ThemeManager::setTheme() 切换主题时通过 qApp->setStyleSheet() 全局应用
 *  - ThemeManager::refreshTopWidgets() 递归 unpolish/polish 所有 widget，本菜单自动跟随
 *  - 本组件无需直接依赖 ThemeManager，降低耦合度
 *
 * Phase 分阶段接入（见对账文档 §7）：
 *  - Phase 2：播放 / 下一首播放 / 添加到队尾 / 复制歌曲名
 *  - Phase 3：收藏（按 isLiked 切换文案） / 添加到歌单（嵌套子菜单 + 新建歌单）
 *  - Phase 4：从歌单移除（仅在歌单详情上下文显示）
 *  - Phase 6：D-4-B QSS 注入完整实现（移除硬编码 QSS，依赖全局主题文件）
 *
 * 动画安全：本类无动画成员。
 */
class SongContextMenu : public QMenu
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SongContextMenu)

public:
    /// 可添加到的目标歌单信息（由外部从 PlaylistService 缓存转换而来）
    struct PlaylistInfo {
        qint64 id = 0;
        QString name;
    };

    explicit SongContextMenu(QWidget* parent = nullptr);

    /**
     * @brief 配置菜单项并弹出
     * @param song 当前歌曲 JSON（包含 musicId/name/artist 等字段）
     * @param inPlaylistContext 是否在歌单详情上下文中（true 显示"从歌单移除"）
     * @param pos 全局弹出位置
     * @param liked 当前收藏状态（由外部从 LikeService::isLiked 同步读取，决定"收藏"/"取消收藏"文案）
     * @param playlists 可添加到的歌单快照（由外部从 PlaylistService 缓存转换而来）
     *
     * @note 同步阻塞 exec，符合 QMenu 标准用法；菜单关闭后自动 reset 内部状态
     */
    void execForSong(const QJsonObject& song, bool inPlaylistContext, const QPoint& pos,
                     bool liked, const QVector<PlaylistInfo>& playlists);

signals:
    /// 播放当前曲（双击等价行为）
    void playRequested(const QJsonObject& song);

    /// 下一首播放（外部应调用 PlayerController::insertNext）
    void insertNextRequested(const QJsonObject& song);

    /// 添加到队尾（外部应调用 PlayerController::appendToQueue）
    void appendToQueueRequested(const QJsonObject& song);

    /// 收藏/取消收藏（外部读取 LikeService::isLiked 决定目标态，再调 toggleLike）
    /// @note 本信号语义为"请求切换"，外部负责实际状态反转与调用 Service
    void likeRequested(const QJsonObject& song);

    /// 添加到指定歌单（子菜单中选择了具体歌单时触发）
    void addToSpecificPlaylistRequested(const QJsonObject& song, qint64 playlistId);

    /// 新建歌单并添加当前曲（子菜单"新建歌单..."触发，外部负责弹 QInputDialog + 调 createAndAddToPlaylist）
    void createPlaylistRequested(const QJsonObject& song);

    /// 从歌单移除（Phase 4 调 PlaylistService::removeFromPlaylist）
    void removeFromPlaylistRequested(const QJsonObject& song);

private:
    /// 清空所有动作并重建（避免上次弹出的残留）
    void rebuildActions(const QJsonObject& song, bool inPlaylistContext,
                        bool liked, const QVector<PlaylistInfo>& playlists);
};
