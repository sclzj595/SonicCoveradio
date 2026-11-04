#pragma once

#include <QIcon>
#include <QSize>

/**
 * @brief 全局图标映射表（Emoji → SVG，集中管理，消除硬编码 emoji）
 *
 * P0: 替代所有 C++ 代码中的 Unicode emoji 字符（←♥▶⏸🔥🎵🔗🏆✖🌜♪♫），
 *     使用 Qt SVG 图标资源保证跨平台一致性。
 *
 * 使用方式：
 *   btn->setIcon(IconHelper::play());
 *   btn->setIcon(IconHelper::heart(false));  // unfilled
 *   btn->setIcon(IconHelper::heart(true));   // filled
 */
namespace IconHelper {

constexpr int kDefaultSize = 24;

inline QIcon close()          { return QIcon(":/icons/close.svg"); }
inline QIcon minimize()       { return QIcon(":/icons/minimize.svg"); }
inline QIcon heart(bool filled = false) { return QIcon(filled ? ":/icons/heart-filled.svg" : ":/icons/heart.svg"); }
inline QIcon play()           { return QIcon(":/icons/play.svg"); }
inline QIcon pause()          { return QIcon(":/icons/pause.svg"); }
inline QIcon prev()           { return QIcon(":/icons/prev.svg"); }
inline QIcon next()           { return QIcon(":/icons/next.svg"); }
inline QIcon repeat()         { return QIcon(":/icons/repeat.svg"); }
inline QIcon repeatOne()      { return QIcon(":/icons/repeat-1.svg"); }
inline QIcon shuffle()        { return QIcon(":/icons/shuffle.svg"); }
inline QIcon music()          { return QIcon(":/icons/music.svg"); }
inline QIcon musicNote()      { return QIcon(":/icons/music-note.svg"); }
inline QIcon fire()           { return QIcon(":/icons/fire.svg"); }
inline QIcon link()           { return QIcon(":/icons/link.svg"); }
inline QIcon trophy()         { return QIcon(":/icons/trophy.svg"); }
inline QIcon arrowLeft()      { return QIcon(":/icons/arrow-left.svg"); }
inline QIcon chevronDown()    { return QIcon(":/icons/chevron-down.svg"); }
inline QIcon theme()          { return QIcon(":/icons/theme.svg"); }
inline QIcon playlist()       { return QIcon(":/icons/playlist.svg"); }
inline QIcon lyric()          { return QIcon(":/icons/lyric.svg"); }
inline QIcon volume()         { return QIcon(":/icons/volume.svg"); }
inline QIcon search()         { return QIcon(":/icons/search.svg"); }
inline QIcon history()        { return QIcon(":/icons/history.svg"); }
inline QIcon speed()          { return QIcon(":/icons/speed.svg"); }

} // namespace IconHelper
