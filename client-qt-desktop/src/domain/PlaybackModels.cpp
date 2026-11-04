#include "domain/PlaybackModels.h"

// ====== Song ======
Song Song::fromJson(const QJsonObject& obj) {
    Song s;
    // ★ 统一兼容所有后端接口的ID字段：musicId → id → songId → resourceId
    s.musicId        = obj["musicId"].toVariant().toLongLong();
    if (s.musicId == 0) s.musicId = obj["id"].toVariant().toLongLong();
    if (s.musicId == 0) s.musicId = obj["songId"].toVariant().toLongLong();
    if (s.musicId == 0) s.musicId = obj["resourceId"].toVariant().toLongLong();
    s.sourceId       = obj["sourceId"].toString();
    if (s.sourceId.isEmpty()) s.sourceId = obj["source_id"].toString();  // 兼容蛇形命名
    // ★ sourceId 可能是整数类型（如 netease 的 sourceId 经常是 number），toString() 在 Qt6 会正确转换
    if (s.sourceId.isEmpty()) s.sourceId = obj["sourceId"].toVariant().toString();
    if (s.sourceId.isEmpty()) s.sourceId = obj["source_id"].toVariant().toString();
    // 后端 Response：SearchResultVO 用 "source" 字段；兼容旧字段 "sourcePlatform"
    s.sourcePlatform = obj["source"].toString(
                           obj["sourcePlatform"].toString());
    // ★ 自动推断平台：有 sourceId 但无 source 字段 → 按 sourceId 格式推断
    if (s.sourcePlatform.isEmpty()) {
        if (!s.sourceId.isEmpty()) {
            // 纯数字 sourceId → netease；其他 → local（保守默认）
            bool isNumeric = true;
            for (const QChar& ch : s.sourceId) {
                if (!ch.isDigit()) { isNumeric = false; break; }
            }
            s.sourcePlatform = isNumeric ? QStringLiteral("netease") : QStringLiteral("local");
        } else {
            s.sourcePlatform = QStringLiteral("local");
        }
    }

    // ★ 补上缺失的字段解析：toJson 写了这些字段，fromJson 必须对称读取
    s.name        = obj["name"].toString(obj["title"].toString());
    s.artist      = obj["artist"].toString();
    s.album       = obj["album"].toString();
    s.coverUrl    = obj["cover"].toString(obj["coverUrl"].toString());
    s.durationMs  = obj["duration"].toVariant().toLongLong();

    // ★ 远程歌曲 musicId=0 修复：有 sourceId 但无 musicId → 用 sourceId 作为唯一主键
    //   避免 Session 中 musicId=0 导致历史记录/歌词/缓存等下游功能异常
    if (s.musicId == 0 && !s.sourceId.isEmpty()) {
        bool ok = false;
        qint64 sid = s.sourceId.toLongLong(&ok);
        if (ok && sid > 0) s.musicId = sid;
    }

    // ★ 反向修复：sourcePlatform=netease 但缺 sourceId → 用 musicId 兜底
    //   典型场景：/recommend/home 返回 source="netease" 但无 sourceId 字段
    if (s.sourcePlatform == QStringLiteral("netease") && s.sourceId.isEmpty() && s.musicId > 0) {
        s.sourceId = QString::number(s.musicId);
    }

    return s;
}

QJsonObject Song::toJson() const {
    QJsonObject obj;
    obj["musicId"]         = musicId;
    obj["name"]            = name;
    obj["artist"]          = artist;
    obj["album"]           = album;
    obj["cover"]           = coverUrl;
    obj["duration"]        = durationMs;
    obj["sourceId"]        = sourceId;
    obj["sourcePlatform"]  = sourcePlatform;
    return obj;
}

// ====== PlaybackError ======
QString PlaybackError::userFriendlyMessage() const {
    switch (code) {
        case PlaybackErrorCode::None:
            return {};
        case PlaybackErrorCode::Timeout:
            return QStringLiteral("请求超时");
        case PlaybackErrorCode::NetworkError:
            return QStringLiteral("网络异常");
        case PlaybackErrorCode::Gateway502:
            return QStringLiteral("网关异常");
        case PlaybackErrorCode::JsonParseError:
            return QStringLiteral("数据解析失败");
        case PlaybackErrorCode::UrlEmpty:
            return QStringLiteral("播放地址为空");
        case PlaybackErrorCode::TrialOnly:
            return QStringLiteral("仅试听片段");
        case PlaybackErrorCode::RegionBlocked:
            return QStringLiteral("地区限制");
        case PlaybackErrorCode::DigitalAlbumRequired:
            return QStringLiteral("数字专辑");
        case PlaybackErrorCode::NoLicense:
            return QStringLiteral("无版权或受限");
        case PlaybackErrorCode::SourceUnavailable:
            return QStringLiteral("音源不可用");
        case PlaybackErrorCode::MediaLoadFailed:
            return QStringLiteral("媒体加载失败");
        case PlaybackErrorCode::MediaError:
            return QStringLiteral("播放出错");
        case PlaybackErrorCode::PlatformApiError:
            return description.isEmpty() ? QStringLiteral("音源接口返回错误") : description;
        case PlaybackErrorCode::Unknown:
        default:
            return description.isEmpty() ? QStringLiteral("未知错误") : description;
    }
}
