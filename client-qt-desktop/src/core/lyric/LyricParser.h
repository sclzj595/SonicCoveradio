#pragma once

#include <QString>
#include <QList>
#include <algorithm>

/**
 * @brief 歌词行数据结构
 */
struct LyricLine
{
    double time;        ///< 时间戳（秒）
    QString text;       ///< 歌词文本
    QString translation; ///< 翻译文本（可选）
};

/**
 * @brief 歌词解析器（工具类 / 策略模式基类）
 *
 * 职责：
 *  - 解析标准 LRC 格式歌词文本 → QList<LyricLine>
 *  - 提供二分查找：根据当前播放时间定位歌词行索引
 *
 * 设计意图：
 *  将 LRC 解析逻辑从 LyricOverlay / FullScreenLyricWidget 中抽取为
 *  独立工具类，消除两处完全相同的 parseLrc / findCurrentIndex 代码，
 *  符合 DRY 原则。后续如需支持 KRC / QRC 等格式，
 *  可基于此基类扩展为策略模式。
 */
class LyricParser
{
public:
    /// 解析 LRC 格式文本，返回按时间排序的歌词行列表
    static QList<LyricLine> parseLrc(const QString& lrcText);

    /// 解析双语歌词（原词 + 翻译），返回合并后的歌词行列表
    /// @param lrcText 原词歌词
    /// @param transText 翻译歌词（可选，为空则只解析原词）
    static QList<LyricLine> parseLrcWithTranslation(const QString& lrcText, const QString& transText = {});

    /// 二分查找：返回 time 秒对应的歌词行索引（-1 表示无匹配）
    static int findCurrentIndex(const QList<LyricLine>& lines, double seconds);
};
