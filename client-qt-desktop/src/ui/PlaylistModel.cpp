#include "PlaylistModel.h"

PlaylistModel::PlaylistModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

int PlaylistModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) return 0;
    return m_tracks.size();
}

QVariant PlaylistModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size())
        return QVariant();

    const QJsonObject& song = m_tracks[index.row()].toObject();

    switch (role) {
    case NameRole:
        return song["name"].toString();
    case ArtistRole:
        return song["artist"].toString();
    case CoverRole:
        return song["cover"].toString();
    case DurationRole:
        return song["duration"].toInt();
    case MusicIdRole:
        return song["musicId"].toVariant().toLongLong();
    case TrackIndexRole:
        return index.row();
    }
    return QVariant();
}

QHash<int, QByteArray> PlaylistModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[NameRole] = "name";
    roles[ArtistRole] = "artist";
    roles[CoverRole] = "cover";
    roles[DurationRole] = "duration";
    roles[MusicIdRole] = "musicId";
    roles[TrackIndexRole] = "trackIndex";
    return roles;
}

bool PlaylistModel::moveRows(const QModelIndex& sourceParent, int sourceRow, int count,
                             const QModelIndex& destinationParent, int destinationChild)
{
    Q_UNUSED(sourceParent);
    Q_UNUSED(destinationParent);

    if (count != 1 || sourceRow < 0 || sourceRow >= m_tracks.size())
        return false;

    int destRow = destinationChild;
    if (destRow < 0) destRow = 0;
    if (destRow > m_tracks.size()) destRow = m_tracks.size();

    if (sourceRow == destRow || sourceRow == destRow - 1)
        return false;

    beginMoveRows(QModelIndex(), sourceRow, sourceRow, QModelIndex(), destRow);

    QJsonValue item = m_tracks.takeAt(sourceRow);
    if (sourceRow < destRow) {
        m_tracks.insert(destRow - 1, item);
    } else {
        m_tracks.insert(destRow, item);
    }

    endMoveRows();
    return true;
}

void PlaylistModel::setTracks(const QJsonArray& tracks)
{
    beginResetModel();
    m_tracks = tracks;
    endResetModel();
    emit tracksChanged();
}

void PlaylistModel::clear()
{
    beginResetModel();
    m_tracks = QJsonArray();
    endResetModel();
}

QJsonArray PlaylistModel::tracks() const
{
    return m_tracks;
}

QJsonObject PlaylistModel::trackAt(int index) const
{
    if (index < 0 || index >= m_tracks.size())
        return QJsonObject();
    return m_tracks[index].toObject();
}

bool PlaylistModel::removeByMusicId(qint64 musicId)
{
    if (musicId <= 0) return false;

    // ★ D-005 修复：使用 const 引用（而非拷贝）避免 COW 深拷贝。
    //   原代码 `const QJsonArray tracks = m_tracks;` 创建浅拷贝（refcount 1→2），
    //   当 m_tracks.removeAt(i) 执行时 refcount=2 触发 detach 深拷贝 —— 与注释相反。
    //   改为 const 引用：refcount 保持 1，removeAt 原地修改无 detach；
    //   循环内在匹配后立即 return，不再读 tracks，无悬空引用风险。
    //   const 引用确保 operator[] 走 const 重载（无 detach）。
    const QJsonArray& tracks = m_tracks;
    for (int i = 0; i < tracks.size(); ++i) {
        qint64 mid = tracks[i].toObject()["musicId"].toVariant().toLongLong();
        if (mid == musicId) {
            beginRemoveRows(QModelIndex(), i, i);
            m_tracks.removeAt(i);
            endRemoveRows();
            emit tracksChanged();
            return true;
        }
    }
    return false;
}
