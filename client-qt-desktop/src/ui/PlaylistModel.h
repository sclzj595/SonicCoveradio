/**
 * @file PlaylistModel.h
 * @brief 歌单数据模型，继承 QAbstractListModel
 *
 * 职责：
 *   - 管理歌曲列表数据（QJsonArray）
 *   - 提供数据访问接口（name、artist、cover、duration、musicId）
 *   - 支持行移动（拖拽排序）
 *   - 支持按 musicId 移除曲目
 *
 * 设计模式：
 *   - MVC Pattern：作为 Model 层，与 PlaylistDelegate（View）配合
 *   - Observer Pattern：通过 tracksChanged 信号通知数据变化
 */

#pragma once

#include <QAbstractListModel>
#include <QJsonArray>
#include <QJsonObject>

/**
 * @class PlaylistModel
 * @brief 歌单数据模型
 *
 * 继承 QAbstractListModel，实现歌单歌曲列表的数据管理：
 * - 支持多种数据角色（名称、艺术家、封面、时长、ID）
 * - 支持行移动（拖拽排序）
 * - 支持按 musicId 精确查找和移除
 * - 数据变更时发射 tracksChanged 信号
 */
class PlaylistModel : public QAbstractListModel
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaylistModel)

public:
    /**
     * @brief 数据角色枚举
     *
     * 定义自定义数据角色，用于 QListView/PlaylistDelegate 获取数据：
     * - NameRole: 歌曲名称
     * - ArtistRole: 艺术家名称
     * - CoverRole: 封面 URL
     * - DurationRole: 时长（毫秒）
     * - MusicIdRole: 歌曲 ID（数值类型）
     * - TrackIndexRole: 行索引
     */
    enum TrackRoles : int {
        NameRole = Qt::UserRole + 1,  ///< 歌曲名称
        ArtistRole,                    ///< 艺术家名称
        CoverRole,                     ///< 封面 URL
        DurationRole,                  ///< 时长（毫秒）
        MusicIdRole,                   ///< 歌曲 ID（数值类型）
        TrackIndexRole                 ///< 行索引
    };

    /** @brief 构造函数 */
    explicit PlaylistModel(QObject* parent = nullptr);

    /**
     * @brief 获取行数
     * @param parent 父索引（始终无效）
     * @return 歌曲数量
     */
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;

    /**
     * @brief 获取指定索引和角色的数据
     * @param index 模型索引
     * @param role 数据角色
     * @return 数据值（QVariant）
     */
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

    /**
     * @brief 获取角色名称映射（用于 QML）
     * @return 角色 ID 到名称的映射
     */
    QHash<int, QByteArray> roleNames() const override;

    /**
     * @brief 移动行（拖拽排序）
     * @param sourceParent 源父索引
     * @param sourceRow 源行索引
     * @param count 移动数量
     * @param destinationParent 目标父索引
     * @param destinationChild 目标位置
     * @return true 表示成功
     */
    bool moveRows(const QModelIndex& sourceParent, int sourceRow, int count,
                  const QModelIndex& destinationParent, int destinationChild) override;

    /**
     * @brief 设置歌曲列表
     * @param tracks 歌曲 JSON 数组
     */
    void setTracks(const QJsonArray& tracks);

    /** @brief 清空歌曲列表 */
    void clear();

    /** @brief 获取歌曲列表 */
    QJsonArray tracks() const;

    /**
     * @brief 获取指定索引的歌曲
     * @param index 行索引
     * @return 歌曲 JSON 对象
     */
    QJsonObject trackAt(int index) const;

    /**
     * @brief 按 musicId 移除首条匹配曲目（右键"从歌单移除"成功后本地同步）
     * @param musicId 曲目 ID
     * @return true 表示找到并移除；false 表示未找到（不应触发 beginRemoveRows）
     *
     * @note 遵循 QAIM 契约：仅在真正存在匹配项时调用 beginRemoveRows/endRemoveRows，
     *       避免空操作导致 rowsRemoved 信号误触发。
     *       musicId 在 JSON 中可能是字符串或数值，统一用 toVariant().toLongLong() 比较。
     */
    bool removeByMusicId(qint64 musicId);

signals:
    /** @brief 歌曲列表变化信号 */
    void tracksChanged();

private:
    QJsonArray m_tracks;  ///< 歌曲列表数据
};